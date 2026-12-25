//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////

#include "ChatListModel.h"
#include "ShownPresence.h"
#include "ShownRowValues.h"
#include "AvatarImagePreparer.h"
#include "ChatMessagePreview.h"
#include "CoreClient.h"
#include "CoreStatePreviewSource.h"

#include "ChatMessage.h"
#include "GroupAspectSigning.h"
#include "GroupTrailingAspect.h"
#include "Log.h"
#include "LogText.h"
#include "NameCollator.h"
#include "TextRules.h"
#include "UserListModel.h"

#include <algorithm>

namespace
{

/** @brief The first line of text that is not blank -- a draft opening on an empty line still previews its words. */
[[nodiscard]] QString firstWrittenLine( const QString& text )
{
  const QStringList lines = text.split( QLatin1Char( '\n' ) );
  for( const QString& line : lines )
  {
    if( !line.trimmed().isEmpty() )
      return line;
  }
  return QString();
}

} // anonymous namespace

ChatListModel::ChatListModel( CoreClient& client, QObject* parent )
 : QAbstractListModel( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "ChatListModel" ) );

  rebuild();
  mp_shownRows = new ShownRowValues( *this, ChatIdRole, roleNames().keys() );
  m_anyWaiting = anyWaiting();
  m_hadDefaultChat = hasDefaultChat();

  // **Only on a change, unlike the unread counts' signal**: the side bar's room follows it, and what the room decides changes those counts.
  const auto tell_default_chat = [ this ]()
  {
    if( m_hadDefaultChat == hasDefaultChat() )
      return;
    m_hadDefaultChat = !m_hadDefaultChat;
    emit hasDefaultChatChanged();
  };
  connect( this, &QAbstractItemModel::modelReset, this, tell_default_chat );
  connect( this, &QAbstractItemModel::rowsInserted, this, tell_default_chat );
  connect( this, &QAbstractItemModel::rowsRemoved, this, tell_default_chat );
  connect( &m_client, &CoreClient::userConnected, this, [ this ]() { catchUp( Repaint::EveryRow ); } );
  connect( &m_client, &CoreClient::userDisconnected, this, [ this ]() { catchUp( Repaint::EveryRow ); } );
  connect( &m_client, &CoreClient::userUpdated, this, [ this ]() { catchUp( Repaint::EveryRow ); } );
  connect( &m_client, &CoreClient::groupUpdated, this, [ this ]() { catchUp( Repaint::EveryRow ); } );
  // A 5.x contact known while offline: no userConnected() follows, and the row caches the flag.
  connect( &m_client, &CoreClient::legacyPeersChanged, this, &ChatListModel::rebuild );
  connect( &m_client, &CoreClient::unreadCountChanged, this, &ChatListModel::onUnreadCountChanged );
  connect( &m_client, &CoreClient::unreadMentionCountChanged, this, [ this ]( VNumber chat_id, int ) { onUnreadMentionCountChanged( chat_id ); } );
  connect( &m_client, &CoreClient::waitingMessagesChanged, this, [ this ]( VNumber chat_id )
  {
    const int row = rowForChatId( chat_id );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ), { WaitingCountRole } );
    if( m_anyWaiting != anyWaiting() )
    {
      m_anyWaiting = anyWaiting();
      emit anyWaitingChanged();
    }
  } );
  connect( &m_client, &CoreClient::chatMutedChanged, this, [ this ]( VNumber chat_id, bool )
  {
    const int row = rowForChatId( chat_id );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ), { IsMutedRole } );
  } );
  connect( &m_client, &CoreClient::chatArchivedChanged, this, [ this ]( VNumber chat_id, bool )
  {
    const int row = rowForChatId( chat_id );
    if( row < 0 )
      return; // no row yet: it reads Core's flag once it has one
    emit dataChanged( index( row ), index( row ), { IsArchivedRole, IsArchivedByHandRole, IsAsideRole } );
    emit archivedChatCountChanged();
    emit totalUnreadCountChanged(); // its unread count moves between the two badges
  } );
  connect( &m_client, &CoreClient::chatDraftChanged, this, &ChatListModel::onChatDraftChanged );
  connect( &m_client, &CoreClient::chatMessageAdded, this, &ChatListModel::onChatMessageAdded );
  connect( &m_client, &CoreClient::chatMessageReactionChanged, this, [ this ]( VNumber chat_id, const QUuid&, VNumber, VNumber, const QString&, bool, const QDateTime& )
  {
    onChatMessageReactionChanged( chat_id );
  } );
  // An edit or a deletion never makes a chat's activity newer: the
  // preview is re-derived from Core's caches the same way, in place.
  connect( &m_client, &CoreClient::chatMessageEdited, this, [ this ]( VNumber chat_id, const QUuid&, const QString&, const QList<ChatMention>&, bool, const QDateTime& )
  {
    onChatMessageReactionChanged( chat_id );
  } );
  connect( &m_client, &CoreClient::chatMessageDeleted, this, [ this ]( VNumber chat_id, const QUuid&, VNumber, const QDateTime&, const QDateTime& )
  {
    onChatMessageReactionChanged( chat_id );
  } );
  connect( &m_client, &CoreClient::chatMessageReceiptChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber, ChatMessage::ReceiptState, const QDateTime&, ChatMessageReceiptReason, const ChatMessageReceiptSummary& summary )
  {
    onChatMessageReceiptChanged( chat_id, message_uuid, summary );
  } );

  // The database's own startup seed
  // (customGroups()/lastMessages()/chatIdsWithMessages()/unreadCounts(),
  // all read fresh from the state inside rebuild()) almost always lands
  // *after* this constructor's own rebuild() call above already ran -- see
  // Core::savedDataLoaded()'s own doc comment.
  connect( &m_client, &CoreClient::savedDataLoaded, this, &ChatListModel::rebuild );
  connect( &m_client, &CoreClient::pictureApplied, this, [ this ]() { catchUp( Repaint::ChangedRoles ); } );
  // A chat deleted as a whole: its preview empties (Core forgot its last message).
  connect( &m_client, &CoreClient::chatCleared, this, &ChatListModel::rebuild );
  // Messages past their time: the last may be another, or the chat empty.
  connect( &m_client, &CoreClient::chatMessagesExpired, this, &ChatListModel::rebuild );
  // A contact's old identity linked to her new one: one chat where there were two.
  connect( &m_client, &CoreClient::chatMerged, this, &ChatListModel::rebuild );

  // A ring taken reads "In progress", then "Ended 4m,12s" in its chat's preview: the row follows its session, in place.
  const auto refresh_ring_chat = [ this ]( const QUuid& session_id )
  {
    const CoreState& state = m_client.state();
    const PluginSession session = state.plugins().session( session_id );
    const std::optional<PluginManifest> manifest = session.isValid() && session.chatId.isNull() ? state.plugins().findManifest( session.pluginId ) : std::nullopt;
    if( !manifest.has_value() || !manifest->mode( session.modeId ).rings )
      return;
    for( const QUuid& participant : session.participants )
    {
      const User other = state.users().findUserByUuid( participant );
      if( other.isValid() && other.id() != ID_LOCAL_USER )
        onChatMessageReactionChanged( other.id() );
    }
  };
  connect( &m_client, &CoreClient::sessionStarted, this, [ refresh_ring_chat ]( const PluginSession& session ) { refresh_ring_chat( session.sessionId ); } );
  connect( &m_client, &CoreClient::sessionEnded, this, [ refresh_ring_chat ]( const QUuid& session_id, PluginSessionControlPayload::Reason ) { refresh_ring_chat( session_id ); } );
}

int ChatListModel::rowCount( const QModelIndex& parent ) const
{
  if( parent.isValid() )
    return 0;

  return m_rows.size();
}

QVariant ChatListModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_rows.size() )
    return QVariant();

  const Row& row = m_rows.at( index.row() );

  switch( role )
  {
  case ChatIdRole:        return QVariant::fromValue( row.chatId );
  case TitleRole:          return row.title;
  case ColorHexRole:       return row.colorHex;
  case AvatarVersionRole:  return row.avatarVersion;
  case UnreadCountRole:    return row.unreadCount;
  case LastMessageTextRole:      return row.lastMessageText;
  case LastMessageTimestampRole: return row.lastMessageTimestamp;
  case IsDefaultChatRole:        return row.chatId == ID_DEFAULT_CHAT;
  case IsGroupRole:              return row.isGroup;
  case LastMessageIsOwnRole:     return row.lastMessageIsOwn;
  case LastMessageReceiptStateRole: return row.lastMessageReceiptState;
  case LastMessageHasAttachmentRole: return row.lastMessageHasAttachment;
  case LastMessageIsVoiceMessageRole: return row.lastMessageIsVoiceMessage;
  case LastActivityIsReactionRole:   return row.lastActivityIsReaction;
  case IsLegacyRole:                 return row.isLegacy;
  case PresenceRole:                 return row.presence;
  case IsOnlineRole:                 return row.isOnline;
  case IsMutedRole:                  return m_client.state().chats().isChatMuted( row.chatId );
  case HasDraftRole:                 return !m_client.state().chats().chatDraft( row.chatId ).isEmpty();
  case DraftTextRole:                return firstWrittenLine( m_client.state().chats().chatDraft( row.chatId ).text );
  case LegacyVersionRole:            return row.legacyVersion;
  case UnreadMentionCountRole:       return m_client.state().chats().unreadMentionCounts().value( row.chatId, 0 );
  case WaitingCountRole:             return m_client.state().chats().waitingMessageCount( row.chatId );
  case IsArchivedRole:               return isChatArchived( row.chatId );
  case IsAsideRole:                  return isChatArchived( row.chatId ) || ( m_defaultChatAside && row.chatId == ID_DEFAULT_CHAT );
  case IsArchivedByHandRole:         return m_client.state().chats().isChatArchivedByHand( row.chatId );
  default:                 return QVariant();
  }
}

QHash<int, QByteArray> ChatListModel::roleNames() const
{
  return {
    { ChatIdRole, "chatId" },
    { TitleRole, "title" },
    { ColorHexRole, "colorHex" },
    { AvatarVersionRole, "avatarVersion" },
    { UnreadCountRole, "unreadCount" },
    { UnreadMentionCountRole, "unreadMentionCount" },
    { LastMessageTextRole, "lastMessageText" },
    { LastMessageTimestampRole, "lastMessageTimestamp" },
    { IsDefaultChatRole, "isDefaultChat" },
    { IsGroupRole, "isGroup" },
    { LastMessageIsOwnRole, "lastMessageIsOwn" },
    { LastMessageReceiptStateRole, "lastMessageReceiptState" },
    { LastMessageHasAttachmentRole, "lastMessageHasAttachment" },
    { LastMessageIsVoiceMessageRole, "lastMessageIsVoiceMessage" },
    { LastActivityIsReactionRole, "lastActivityIsReaction" },
    { IsLegacyRole, "isLegacy" },
    { PresenceRole, "presence" },
    { IsOnlineRole, "isOnline" },
    { IsMutedRole, "isMuted" },
    { IsArchivedRole, "isArchived" },
    { IsArchivedByHandRole, "isArchivedByHand" },
    { IsAsideRole, "isAside" },
    { WaitingCountRole, "waitingCount" },
    { HasDraftRole, "hasDraft" },
    { DraftTextRole, "draftText" },
    { LegacyVersionRole, "legacyVersion" },
  };
}

void ChatListModel::createGroup( const QString& name, const QString& color, const QString& add_mode, int remove_after_days )
{
  bool known_mode = false;
  const GroupRules::AddMode mode = GroupRules::addModeFromName( add_mode, &known_mode );
  if( !known_mode )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "creates no group: unknown add mode" << add_mode;
    emit groupCreated( ID_INVALID );
    return;
  }
  m_client.createCustomGroup( name, color, GroupRules{ mode, remove_after_days }, this, [ this ]( VNumber group_id ) { emit groupCreated( group_id ); } );
}

void ChatListModel::inviteToGroup( VNumber group_id, VNumber user_id, const QString& text )
{
  m_client.inviteOrAddToGroup( group_id, user_id, text, this, [ this, group_id, user_id ]( GroupRefusal refusal )
  {
    if( refusal == GroupRefusal::None )
    {
      emit groupInvitationAnswered( group_id, user_id, QString() );
      return;
    }
    const QString invitee_name = UserListModel::displayNameOf( m_client.state().users().findUser( user_id ) ); // as the row names it
    QString refusal_text;
    switch( refusal )
    {
    case GroupRefusal::NotAnAdmin:
      refusal_text = tr( "You are no longer an admin of this group: ask one of its admins to invite %1." ).arg( invitee_name );
      break;
    case GroupRefusal::TextTooLong:
      refusal_text = tr( "The message is too long: at most %1 characters." ).arg( TextRules::c_maxChatTextLength );
      break;
    default:
      refusal_text = tr( "Could not invite %1." ).arg( invitee_name );
      break;
    }
    emit groupInvitationAnswered( group_id, user_id, refusal_text );
  } );
}

void ChatListModel::withdrawGroupInvitation( VNumber group_id, const QString& invitation_id )
{
  m_client.withdrawGroupInvitation( group_id, QUuid::fromString( invitation_id ) );
}

void ChatListModel::addUserToGroup( VNumber group_id, VNumber user_id )
{
  m_client.addUserToGroup( group_id, user_id );
}

void ChatListModel::updateGroupIdentity( VNumber group_id, const QString& name, const QString& color_hex )
{
  m_client.updateGroupIdentity( group_id, name, color_hex );
}

void ChatListModel::updateGroupAvatar( VNumber group_id, const QByteArray& png_bytes )
{
  if( png_bytes.isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no avatar image to set for group id" << group_id;
    return;
  }
  m_client.updateGroupAvatar( group_id, png_bytes );
}

void ChatListModel::leaveGroup( VNumber group_id )
{
  m_client.leaveGroup( group_id );
}

void ChatListModel::removeUserFromGroup( VNumber group_id, VNumber user_id )
{
  m_client.removeUserFromGroup( group_id, user_id );
}

void ChatListModel::setGroupAdmin( VNumber group_id, VNumber user_id, bool is_admin )
{
  m_client.setGroupAdmin( group_id, user_id, is_admin );
}

void ChatListModel::claimGroupAdmin( VNumber group_id )
{
  m_client.claimGroupAdmin( group_id );
}

void ChatListModel::requestGroupMembersOutOfSight( VNumber group_id )
{
  m_client.askGroupMembersOutOfSightOfEachOther( group_id, this, [ this, group_id ]( const QList<std::pair<VNumber, VNumber>>& pairs )
  {
    // In groupAsMap()'s order of members: each pair, then the list.
    const QCollator collator = NameCollator::create();
    QList<std::pair<VNumber, VNumber>> ordered;
    ordered.reserve( pairs.size() );
    for( const auto& [ one_id, other_id ] : pairs )
      ordered.append( memberPrecedes( other_id, one_id, collator ) ? std::pair{ other_id, one_id } : std::pair{ one_id, other_id } );
    std::ranges::sort( ordered, [ this, &collator ]( const auto& one, const auto& other )
    {
      if( one.first != other.first )
        return memberPrecedes( one.first, other.first, collator );
      return memberPrecedes( one.second, other.second, collator );
    } );
    QVariantList values;
    for( const auto& [ one_id, other_id ] : std::as_const( ordered ) )
      values.append( QVariant( QVariantList{ QVariant::fromValue( one_id ), QVariant::fromValue( other_id ) } ) );
    emit groupMembersOutOfSightAnswered( group_id, values );
  } );
}

void ChatListModel::requestGroupSightBlockers( VNumber group_id )
{
  m_client.askGroupSightBlockers( group_id, this, [ this, group_id ]( const QHash<VNumber, VNumber>& blockers )
  {
    // Refused by ourselves: it shares none of our circles at all, an empty name.
    QVariantMap names;
    for( auto it = blockers.cbegin(); it != blockers.cend(); ++it )
      names.insert( QString::number( it.key() ), it.value() == ID_LOCAL_USER ? QString() : UserListModel::displayNameOf( m_client.state().users().findUser( it.value() ) ) );
    emit groupSightBlockersAnswered( group_id, names );
  } );
}

bool ChatListModel::memberPrecedes( VNumber one_id, VNumber other_id, const QCollator& collator ) const
{
  if( one_id == other_id )
    return false;
  if( one_id == ID_LOCAL_USER || other_id == ID_LOCAL_USER )
    return one_id == ID_LOCAL_USER;
  const User one = m_client.state().users().findUser( one_id );
  const User other = m_client.state().users().findUser( other_id );
  const bool one_named = TextRules::isOwnName( one.profile().displayName(), one.privateUuid() );
  if( one_named != TextRules::isOwnName( other.profile().displayName(), other.privateUuid() ) )
    return one_named; // "Bee-123456" after every named member
  const int by_name = collator.compare( one.profile().displayName(), other.profile().displayName() );
  if( by_name != 0 )
    return by_name < 0;
  if( one.privateUuid() != other.privateUuid() )
    return one.privateUuid() < other.privateUuid();
  return one_id < other_id;
}

QVariantMap ChatListModel::groupAsMap( VNumber group_id ) const
{
  const Group group = m_client.state().users().findGroup( group_id );
  if( !group.isValid() || group.groupType() == Group::PrivateGroup )
    return {};

  // You first, then by display name -- who has none of their own last --, the uuid between equal names: a set
  // has no order of its own, and the same group must read the same on
  // every device.
  const QCollator collator = NameCollator::create();
  const auto in_order = [ this, &collator ]( const VNumberSet& ids )
  {
    QList<VNumber> ordered = ids.toList();
    std::ranges::sort( ordered, [ this, &collator ]( VNumber one_id, VNumber other_id ) { return memberPrecedes( one_id, other_id, collator ); } );
    QVariantList values;
    for( VNumber id : std::as_const( ordered ) )
      values.append( QVariant::fromValue( id ) );
    return values;
  };
  const QVariantList member_ids = in_order( group.usersId() );
  // Out of the group, the local user is not shown among its administrators,
  // whatever our copy's set still says (Group::isAdministeredHere()).
  VNumberSet shown_admins = group.adminsId();
  if( !group.hasUser( ID_LOCAL_USER ) )
    shown_admins.remove( ID_LOCAL_USER );
  const QVariantList admin_ids = in_order( shown_admins );

  const QDateTime& avatar_last_modified = group.avatarLastModified();

  // The invitations still waiting for an answer: GroupDetailScreen's
  // pending card, the composer's "waiting for someone to accept".
  // Oldest first, then by name, then by uuid: two sent in the same
  // millisecond keep one order on every run.
  QList<std::pair<GroupInvitationRecord, User>> pending;
  for( const GroupInvitationRecord& record : group.pendingInvitations() )
  {
    if( record.isPending() )
      pending.append( { record, m_client.state().users().findUserByUuid( record.inviteeUuid ) } );
  }
  std::ranges::sort( pending, [ &collator ]( const auto& one, const auto& other )
  {
    if( one.first.sentAt != other.first.sentAt )
      return one.first.sentAt < other.first.sentAt;
    const int by_name = collator.compare( one.second.profile().displayName(), other.second.profile().displayName() );
    if( by_name != 0 )
      return by_name < 0;
    return one.first.inviteeUuid < other.first.inviteeUuid;
  } );
  QVariantList pending_invitations;
  for( const auto& [ record, invitee ] : std::as_const( pending ) )
  {
    pending_invitations.append( QVariantMap{
      { QStringLiteral( "invitationId" ), record.invitationId.toString( QUuid::WithoutBraces ) },
      { QStringLiteral( "inviteeId" ), QVariant::fromValue( invitee.isValid() ? invitee.id() : ID_INVALID ) },
      { QStringLiteral( "inviteeName" ), invitee.profile().displayName() },
    } );
  }

  // Who set the rules last, by their signature: a member's card names
  // whose contacts are invited, and an admin who is not them reads that a
  // save makes the rules theirs. Only a signer still an admin applies the
  // add rule.
  const GroupTrailingAspect rules_aspect = group.trailingAspect( static_cast<quint8>( GroupAspectSigning::TrailingAspect::Rules ) );
  User rules_signer;
  if( rules_aspect.signature.isSigned() )
    rules_signer = rules_aspect.signature.signerUuid == m_client.state().users().localUser().privateUuid() ? m_client.state().users().localUser()
                                                                                                       : m_client.state().users().findUserByUuid( rules_aspect.signature.signerUuid );

  return {
    { QStringLiteral( "pendingInvitations" ), pending_invitations },
    { QStringLiteral( "joinedByInvitationAt" ), group.joinedByInvitationAt().isValid() ? group.joinedByInvitationAt().toMSecsSinceEpoch() : qint64( 0 ) },
    { QStringLiteral( "groupId" ), QVariant::fromValue( group.id() ) },
    { QStringLiteral( "name" ), group.name() },
    { QStringLiteral( "colorHex" ), group.color() },
    { QStringLiteral( "avatarVersion" ), avatar_last_modified.isValid() ? avatar_last_modified.toMSecsSinceEpoch() : qint64( 0 ) },
    { QStringLiteral( "memberIds" ), member_ids },
    { QStringLiteral( "adminIds" ), admin_ids },
    { QStringLiteral( "isDefault" ), group.groupType() == Group::DefaultGroup },
    { QStringLiteral( "isLocalUserAdmin" ), group.isAdministeredHere() },
    { QStringLiteral( "isLocalUserMember" ), group.hasUser( ID_LOCAL_USER ) },
    { QStringLiteral( "rulesAddMode" ), GroupRules::addModeName( group.rules().addMode ) },
    { QStringLiteral( "rulesRemoveAfterDays" ), group.rules().removeAfterDays },
    { QStringLiteral( "rulesSetById" ), QVariant::fromValue( rules_signer.isValid() ? rules_signer.id() : ID_INVALID ) },
    { QStringLiteral( "rulesSetByName" ), rules_signer.profile().displayName() },
    { QStringLiteral( "rulesSetByAdmin" ), rules_signer.isValid() && group.isAdmin( rules_signer.id() ) },
  };
}

void ChatListModel::setGroupRules( VNumber group_id, const QString& add_mode, int remove_after_days )
{
  bool known_mode = false;
  const GroupRules::AddMode mode = GroupRules::addModeFromName( add_mode, &known_mode );
  if( !known_mode )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "sets no rules of group id" << group_id << "-- unknown add mode" << add_mode;
    return;
  }
  m_client.setGroupRules( group_id, GroupRules{ mode, remove_after_days } );
}

QVariantMap ChatListModel::chatAsMap( VNumber chat_id ) const
{
  const int row = rowForChatId( chat_id );
  if( row < 0 )
    return {};

  const Row& found_row = m_rows.at( row );
  return {
    { QStringLiteral( "chatId" ), QVariant::fromValue( found_row.chatId ) },
    { QStringLiteral( "title" ), found_row.title },
    { QStringLiteral( "colorHex" ), found_row.colorHex },
    { QStringLiteral( "avatarVersion" ), found_row.avatarVersion },
  };
}

QString ChatListModel::lastMessagePreviewText( const ChatMessage& message, bool is_group ) const
{
  if( !message.isValid() )
    return QString();

  QString body = message.text();
  if( body.isEmpty() || message.isInvitation() || message.isInvitationAnswer() || message.isPoll() || message.isCode() || message.isDefaultChatPreview() )
    body = ChatMessagePreview::standInText( message, CoreStatePreviewSource( m_client.state() ) );
  if( body.isEmpty() )
    return QString();

  if( is_group && message.senderId() != ID_LOCAL_USER )
  {
    const QString sender_name = ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), message );
    if( !sender_name.isEmpty() )
      return tr( "%1: %2", "sender name, then their message preview" ).arg( sender_name, body );
  }
  return body;
}

ChatListModel::Row ChatListModel::makeRow( VNumber chat_id, const QString& title, const QString& color_hex, qint64 avatar_version, int unread_count, const ChatMessage& last_message, const ChatLastReaction& last_reaction, bool is_group ) const
{
  Row row;
  row.chatId = chat_id;
  row.title = title;
  row.colorHex = color_hex;
  row.avatarVersion = avatar_version;
  row.unreadCount = unread_count;
  row.isGroup = is_group;
  applyLastActivity( row, last_message, last_reaction );
  return row;
}

void ChatListModel::applyLastMessage( Row& row, const ChatMessage& last_message ) const
{
  row.lastMessageText = lastMessagePreviewText( last_message, row.isGroup );
  row.lastMessageTimestamp = last_message.timestamp();
  row.lastMessageIsOwn = last_message.isValid() && last_message.senderId() == ID_LOCAL_USER;
  row.lastMessageReceiptState = static_cast<int>( last_message.overallState() );
  row.lastMessageHasAttachment = last_message.hasAttachment();
  row.lastMessageIsVoiceMessage = last_message.hasAttachment() && last_message.attachment().isVoiceMessage;
  row.lastActivityIsReaction = false;
}

void ChatListModel::applyLastActivity( Row& row, const ChatMessage& last_message, const ChatLastReaction& last_reaction ) const
{
  const bool reaction_is_newer = last_reaction.isValid() && last_reaction.timestamp.isValid()
    && ( !last_message.isValid() || !last_message.timestamp().isValid() || last_reaction.timestamp > last_message.timestamp() );
  if( !reaction_is_newer )
  {
    applyLastMessage( row, last_message );
    return;
  }

  row.lastMessageText = reactionPreviewText( last_reaction, row.isGroup );
  row.lastMessageTimestamp = last_reaction.timestamp;
  row.lastMessageIsOwn = false;
  row.lastMessageReceiptState = 0;
  row.lastMessageHasAttachment = false;
  row.lastMessageIsVoiceMessage = false;
  row.lastActivityIsReaction = true;
}

QString ChatListModel::reactionPreviewText( const ChatLastReaction& last_reaction, bool is_group ) const
{
  if( last_reaction.reactorId == ID_LOCAL_USER )
    return tr( "You reacted with %1" ).arg( last_reaction.emoji );

  if( is_group )
  {
    const QString reactor_name = m_client.state().users().findUser( last_reaction.reactorId ).profile().displayName();
    if( !reactor_name.isEmpty() )
      return tr( "%1 reacted with %2", "reactor name, then their emoji" ).arg( reactor_name, last_reaction.emoji );
  }
  return tr( "Reacted with %1" ).arg( last_reaction.emoji );
}

void ChatListModel::rebuild()
{
  beginResetModel();
  m_rows = rowsFromState();
  endResetModel();

  emit totalUnreadCountChanged();
  emit archivedChatCountChanged();
}

QList<ChatListModel::Row> ChatListModel::rowsFromState() const
{
  // **Deliberately the state's counts alone**: Core drops a chat from them
  // when its count reaches 0, so an absent chat has none, and a row's own
  // older count kept over it would leave a stale badge after a hold.
  const QHash<VNumber, int>& unread_counts = m_client.state().chats().unreadCounts();

  QList<Row> rows;

  // Hidden entirely, not just read-only, while the local user has opted out
  // of the Default chat -- Core::sendChatMessage()/onChatMessageReceived()
  // already refuse to send/accept anything through it in that state, so a
  // visible-but-dead row would only be confusing.
  // userUpdated(ID_LOCAL_USER) (connected in this class's own constructor)
  // already triggers this rebuild the moment
  // AppController::updatePreferences() flips the toggle, so the row
  // appears/disappears live, no extra wiring needed.
  if( m_client.state().users().localUser().preferences().participatesInDefaultChat() )
  {
    const Group& default_group = m_client.state().users().defaultGroup();
    const ChatMessage& last_message = m_client.state().chats().lastMessages().value( default_group.id() );
    rows.append( makeRow( default_group.id(), default_group.name(), QString(),
                            default_group.avatarLastModified().isValid() ? default_group.avatarLastModified().toMSecsSinceEpoch() : 0,
                            unread_counts.value( default_group.id(), 0 ), last_message, m_client.state().chats().lastReactions().value( default_group.id() ), true ) );
  }

  // CustomGroups and private chats merge into one list, sorted by
  // recency below the pinned Default chat -- see this class's own
  // header comment.
  QList<Row> merged_rows;

  const QList<Group> custom_groups = m_client.state().users().customGroups();
  for( const Group& group : std::as_const( custom_groups ) )
  {
    const ChatMessage& last_message = m_client.state().chats().lastMessages().value( group.id() );
    merged_rows.append( makeRow( group.id(), group.name(), group.color(),
                                 group.avatarLastModified().isValid() ? group.avatarLastModified().toMSecsSinceEpoch() : 0,
                                 unread_counts.value( group.id(), 0 ), last_message, m_client.state().chats().lastReactions().value( group.id() ), true ) );
  }

  // A private 1:1 chat only ever gets a row once it actually has a
  // message or a draft -- unlike the Default chat/every CustomGroup above,
  // always shown regardless (this class's own header comment). Core's own
  // chatIdsWithMessages() is kept live incrementally (seeded once at
  // startup, then updated the moment either side's first message in a
  // chat is added -- see Core::sendChatMessage()/onChatMessageSaved()),
  // so no database query is needed here.
  const QList<User> remote_users = m_client.state().users().remoteUsers().toList();
  for( const User& user : std::as_const( remote_users ) )
  {
    if( hasPrivateRow( user.id() ) )
      merged_rows.append( makePrivateRow( user, unread_counts.value( user.id(), 0 ) ) );
  }

  const QCollator collator = NameCollator::create();
  std::sort( merged_rows.begin(), merged_rows.end(), [ &collator ]( const Row& a, const Row& b ) { return rowPrecedes( a, b, collator ); } );

  rows.append( merged_rows );
  return rows;
}

void ChatListModel::catchUp( Repaint repaint )
{
  const QList<Row> target = rowsFromState();
  QSet<VNumber> target_ids;
  for( const Row& row : target )
    target_ids.insert( row.chatId );

  // The rows the state no longer has, from the bottom.
  for( int row = static_cast<int>( m_rows.size() ) - 1; row >= 0; --row )
  {
    if( target_ids.contains( m_rows.at( row ).chatId ) )
      continue;
    beginRemoveRows( QModelIndex(), row, row );
    m_rows.removeAt( row );
    endRemoveRows();
  }

  // Then each place from the top: the row already there, one moved up from below, or a new one.
  for( int place = 0; place < static_cast<int>( target.size() ); ++place )
  {
    const VNumber chat_id = target.at( place ).chatId;
    if( place < m_rows.size() && m_rows.at( place ).chatId == chat_id )
    {
      m_rows[ place ] = target.at( place );
      signalRow( place, repaint );
      continue;
    }
    int found = -1;
    for( int other = place + 1; other < m_rows.size(); ++other )
    {
      if( m_rows.at( other ).chatId == chat_id )
      {
        found = other;
        break;
      }
    }
    if( found >= 0 )
    {
      beginMoveRows( QModelIndex(), found, found, QModelIndex(), place );
      m_rows.move( found, place );
      endMoveRows();
      m_rows[ place ] = target.at( place );
      signalRow( place, repaint );
    }
    else
    {
      beginInsertRows( QModelIndex(), place, place );
      m_rows.insert( place, target.at( place ) );
      endInsertRows();
    }
  }

  if( repaint == Repaint::ChangedRoles && !m_rows.isEmpty() )
    emit dataChanged( index( 0 ), index( static_cast<int>( m_rows.size() ) - 1 ), { StateCaughtUpRole } );
  emit totalUnreadCountChanged();
  emit archivedChatCountChanged();
}

void ChatListModel::signalRow( int row, Repaint repaint )
{
  if( repaint == Repaint::EveryRow )
    emit dataChanged( index( row ), index( row ) );
  else if( const QList<int> changed = mp_shownRows->changedRoles( row ); !changed.isEmpty() )
    emit dataChanged( index( row ), index( row ), changed );
}

bool ChatListModel::rowPrecedes( const Row& a, const Row& b, const QCollator& collator )
{
  // Explicit invalid-vs-valid handling rather than relying on QDateTime's
  // own comparison semantics for an invalid value (a chat with no
  // message yet) -- a valid timestamp always outranks an invalid one.
  const bool a_has_message = a.lastMessageTimestamp.isValid();
  const bool b_has_message = b.lastMessageTimestamp.isValid();
  if( a_has_message != b_has_message )
    return a_has_message;
  if( a_has_message && a.lastMessageTimestamp != b.lastMessageTimestamp )
    return a.lastMessageTimestamp > b.lastMessageTimestamp;
  const int by_name = collator.compare( a.title, b.title );
  return by_name != 0 ? by_name < 0 : a.chatId < b.chatId;
}

bool ChatListModel::isNewerActivity( const Row& a, const Row& b )
{
  if( !a.lastMessageTimestamp.isValid() )
    return false;
  return !b.lastMessageTimestamp.isValid() || a.lastMessageTimestamp > b.lastMessageTimestamp;
}

bool ChatListModel::hasPrivateRow( VNumber user_id ) const
{
  return m_client.state().chats().chatIdsWithMessages().contains( user_id ) || !m_client.state().chats().chatDraft( user_id ).isEmpty();
}

ChatListModel::Row ChatListModel::makePrivateRow( const User& user, int unread_count ) const
{
  Row row = makeRow( user.id(), user.profile().displayName(), user.profile().color(),
                     user.avatar().lastModified().isValid() ? user.avatar().lastModified().toMSecsSinceEpoch() : 0,
                     unread_count, m_client.state().chats().lastMessages().value( user.id() ), m_client.state().chats().lastReactions().value( user.id() ), false );
  // The bridge marks the peer right before the userConnected() that
  // rebuilds these rows, and a 5.x contact known while offline before
  // legacyPeersChanged(), which rebuilds them too, so the tag appears with
  // the row itself; always false in a build without the bridge.
  row.isLegacy = m_client.state().users().facts( user.id() ).legacy;
  row.legacyVersion = m_client.state().users().facts( user.id() ).legacyVersion;
  row.isOnline = user.status() == User::Online;
  row.presence = ShownPresence::keyOf( user, m_client.state().users().facts( user.id() ) );
  return row;
}

void ChatListModel::onChatDraftChanged( VNumber chat_id )
{
  const int row = rowForChatId( chat_id );
  const bool is_group = row >= 0 && m_rows.at( row ).isGroup; // a group's row is there regardless
  const User user = is_group || chat_id == ID_LOCAL_USER ? User() : m_client.state().users().findUser( chat_id );
  const bool wants_row = is_group || ( user.isValid() && hasPrivateRow( chat_id ) );

  if( row >= 0 && !wants_row )
  {
    // The draft of a private chat with no message, cleared: its row goes.
    beginRemoveRows( QModelIndex(), row, row );
    m_rows.removeAt( row );
    endRemoveRows();
    emit totalUnreadCountChanged();
    emit archivedChatCountChanged(); // the row may have been an archived one
    return;
  }

  if( row < 0 && wants_row )
  {
    // The first draft of a private chat with no message: its row comes
    // where rebuild() would put it, among the chats with no message, by
    // name -- inserted, not a reset, so the list under the composer does
    // not jump at the first keystroke.
    const Row new_row = makePrivateRow( user, m_client.state().chats().unreadCounts().value( chat_id, 0 ) );
    const QCollator collator = NameCollator::create();
    const auto position = std::upper_bound( m_rows.cbegin() + mergedSectionStart(), m_rows.cend(), new_row,
                                            [ &collator ]( const Row& a, const Row& b ) { return rowPrecedes( a, b, collator ); } );
    const int target_row = static_cast<int>( position - m_rows.cbegin() );
    beginInsertRows( QModelIndex(), target_row, target_row );
    m_rows.insert( target_row, new_row );
    endInsertRows();
    emit totalUnreadCountChanged();
    emit archivedChatCountChanged();
    return;
  }

  // A draft repaints its own row and never moves it: the order stays the
  // last message's time, so a typed word never reshuffles the list.
  if( row >= 0 )
    emit dataChanged( index( row ), index( row ), { HasDraftRole, DraftTextRole } );
}

void ChatListModel::onChatMessageAdded( const ChatMessage& message )
{
  // Only a brand-new private chat (one with no row yet) needs a full
  // rebuild -- see rebuild()'s own comment on why a private row is
  // conditional. The Default chat/every CustomGroup already have a row
  // unconditionally, and an existing private chat's row already reflects
  // its unread count via onUnreadCountChanged() -- rebuilding for every
  // single message would be wasteful. rebuild() itself reads the
  // published lastMessages(), already updated with this exact message
  // before chatMessageAdded() was emitted (see Core::sendChatMessage()/
  // onChatMessageSaved()), so the new row's own preview is already correct
  // without any further patching here.
  int row = rowForChatId( message.groupId() );
  if( row < 0 )
  {
    rebuild();
    return;
  }

  // Skipped for a message older than the row's own preview -- see this
  // method's own doc comment.
  if( m_rows.at( row ).lastMessageTimestamp.isValid() && message.timestamp() < m_rows.at( row ).lastMessageTimestamp )
    return;

  applyLastMessage( m_rows[ row ], message );
  moveToPlaceAndRepaint( row, message.groupId() );
}

void ChatListModel::onChatMessageReceiptChanged( VNumber chat_id, const QUuid& message_uuid, const ChatMessageReceiptSummary& summary )
{
  const int row = rowForChatId( chat_id );
  if( row < 0 || m_rows.at( row ).lastActivityIsReaction || m_client.state().chats().lastMessages().value( chat_id ).messageUuid() != message_uuid )
    return; // not the message the preview shows

  m_rows[ row ].lastMessageReceiptState = static_cast<int>( summary.overallState );
  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, { LastMessageReceiptStateRole } );
}

void ChatListModel::onChatMessageReactionChanged( VNumber chat_id )
{
  const int row = rowForChatId( chat_id );
  if( row < 0 )
    return; // a reacted-to message implies a chat with history, so a row normally exists; a still-unmaterialized one is picked up by the next rebuild()

  // Re-derived from the published caches rather than from message: Core has
  // already decided whether this reaction is the chat's newest one (or
  // whether a removal just cleared it), and lastReactions() may name a
  // different, newer message than the one this signal carries.
  const QDateTime previous_timestamp = m_rows.at( row ).lastMessageTimestamp;
  applyLastActivity( m_rows[ row ], m_client.state().chats().lastMessages().value( chat_id ), m_client.state().chats().lastReactions().value( chat_id ) );

  // A removal falling back to the last message can only make the row's
  // activity older, and an older activity never earns a move.
  if( m_rows.at( row ).lastMessageTimestamp.isValid() && previous_timestamp.isValid() && m_rows.at( row ).lastMessageTimestamp <= previous_timestamp )
  {
    const QModelIndex model_index = index( row );
    emit dataChanged( model_index, model_index, { LastMessageTextRole, LastMessageTimestampRole, LastMessageIsOwnRole, LastMessageReceiptStateRole, LastMessageHasAttachmentRole, LastActivityIsReactionRole, LastMessageIsVoiceMessageRole } );
    return;
  }

  moveToPlaceAndRepaint( row, chat_id );
}

void ChatListModel::moveToPlaceAndRepaint( int row, VNumber chat_id )
{
  // Its place among the others, not the top: one publication can bring
  // several chats' activity, in any order, and each signal places its own
  // row against the rows as they stand, so the list ends sorted. The
  // Default chat, if shown, is never touched -- it's pinned at row 0
  // regardless of recency, and must be excluded here explicitly: a
  // message *to* the Default chat itself would otherwise be placed among
  // the others (QList::move()'s own "'to' is out-of-range" assert when
  // it is the only row at all, a real crash caught live).
  if( chat_id != ID_DEFAULT_CHAT )
  {
    // Above every row not strictly newer: a tie goes to the chat just told, as the top did.
    int place = mergedSectionStart(); // in the list without the row
    for( int other = mergedSectionStart(); other < m_rows.size(); ++other )
    {
      if( other == row )
        continue;
      if( !isNewerActivity( m_rows.at( other ), m_rows.at( row ) ) )
        break;
      ++place;
    }
    if( place != row )
    {
      beginMoveRows( QModelIndex(), row, row, QModelIndex(), place > row ? place + 1 : place );
      m_rows.move( row, place );
      endMoveRows();
      row = place;
    }
  }

  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, { LastMessageTextRole, LastMessageTimestampRole, LastMessageIsOwnRole, LastMessageReceiptStateRole, LastMessageHasAttachmentRole, LastActivityIsReactionRole, LastMessageIsVoiceMessageRole } );
}

bool ChatListModel::isChatArchived( VNumber chat_id ) const
{
  const CoreState& state = m_client.state();
  return state.chats().isChatArchived( chat_id, state.users() );
}

void ChatListModel::onUnreadCountChanged( VNumber chat_id, int unread_count )
{
  const int row = rowForChatId( chat_id );
  if( row < 0 )
    return; // a chat with no row yet (e.g. a not-yet-materialized private chat) -- rebuild() will pick up its current count once a row for it exists

  m_rows[ row ].unreadCount = unread_count;
  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, { UnreadCountRole } );

  emit totalUnreadCountChanged();
}

void ChatListModel::onUnreadMentionCountChanged( VNumber chat_id )
{
  const int row = rowForChatId( chat_id );
  if( row < 0 )
    return; // no row yet: it reads Core's count once it has one

  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, { UnreadMentionCountRole } );
}

int ChatListModel::rowForChatId( VNumber chat_id ) const
{
  for( int i = 0; i < m_rows.size(); ++i )
  {
    if( m_rows.at( i ).chatId == chat_id )
      return i;
  }
  return -1;
}

int ChatListModel::mergedSectionStart() const
{
  return ( !m_rows.isEmpty() && m_rows.at( 0 ).chatId == ID_DEFAULT_CHAT ) ? 1 : 0;
}

int ChatListModel::totalUnreadCount() const
{
  int total = 0;
  for( const Row& row : std::as_const( m_rows ) )
  {
    if( !isChatArchived( row.chatId ) )
      total += row.unreadCount;
  }
  return total;
}

int ChatListModel::listUnreadCount() const
{
  return totalUnreadCount() - ( m_defaultChatAside ? defaultChatUnreadCount() : 0 );
}

int ChatListModel::defaultChatUnreadCount() const
{
  return hasDefaultChat() ? m_rows.at( 0 ).unreadCount : 0;
}

bool ChatListModel::hasDefaultChat() const
{
  return mergedSectionStart() == 1;
}

bool ChatListModel::isDefaultChatAside() const noexcept
{
  return m_defaultChatAside;
}

void ChatListModel::setDefaultChatAside( bool aside )
{
  if( m_defaultChatAside == aside )
    return;

  m_defaultChatAside = aside;
  if( hasDefaultChat() )
    emit dataChanged( index( 0 ), index( 0 ), { IsAsideRole } );
  emit totalUnreadCountChanged();
}

QVariantMap ChatListModel::defaultChatAsMap() const
{
  return hasDefaultChat() ? chatAsMap( ID_DEFAULT_CHAT ) : QVariantMap();
}

int ChatListModel::unreadCountOutside( VNumber chat_id ) const
{
  const int row = rowForChatId( chat_id );
  if( row < 0 || isChatArchived( chat_id ) )
    return totalUnreadCount();
  return totalUnreadCount() - m_rows.at( row ).unreadCount;
}

VNumber ChatListModel::nextUnreadChatId( VNumber chat_id ) const
{
  QList<VNumber> waiting;
  QList<VNumber> muted_waiting;
  for( const Row& row : std::as_const( m_rows ) )
  {
    if( row.unreadCount > 0 && !isChatArchived( row.chatId ) && !( m_defaultChatAside && row.chatId == ID_DEFAULT_CHAT ) )
      ( m_client.state().chats().isChatMuted( row.chatId ) ? muted_waiting : waiting ).append( row.chatId );
  }
  waiting.append( muted_waiting );
  if( waiting.isEmpty() )
    return ID_INVALID;
  return waiting.at( ( waiting.indexOf( chat_id ) + 1 ) % waiting.size() ); // not among them: -1, the first
}

int ChatListModel::archivedUnreadCount() const
{
  int total = 0;
  for( const Row& row : std::as_const( m_rows ) )
  {
    if( isChatArchived( row.chatId ) )
      total += row.unreadCount;
  }
  return total;
}

bool ChatListModel::anyWaiting() const
{
  return !m_client.state().chats().chatsWithWaitingMessages().isEmpty();
}

int ChatListModel::archivedChatCount() const
{
  int count = 0;
  for( const Row& row : std::as_const( m_rows ) )
  {
    if( isChatArchived( row.chatId ) )
      ++count;
  }
  return count;
}
