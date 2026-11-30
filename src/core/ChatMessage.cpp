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

#include "ChatMessage.h"
#include "ChatMessagePayload.h"
#include "Log.h"

#include <QMimeDatabase>

#include <limits>

namespace
{

/** newerWire()'s header: its format byte, the first unknown bit and the quint32 flag word. */
constexpr qsizetype c_newerWireHeaderBytes = 6;

/**
 * The attachment's MIME type as the sender gave it, or -- a 5.x sender gives
 * none -- as its file name's extension says; empty for a voice note or no
 * file. The one reading hasPhotoOrVideo() and isVideo() share.
 */
[[nodiscard]] QString effectiveMimeType( const ChatMessageAttachment& attachment )
{
  if( attachment.fileName.isEmpty() || attachment.isVoiceMessage )
    return QString();
  if( !attachment.mimeType.isEmpty() )
    return attachment.mimeType;
  return QMimeDatabase().mimeTypeForFile( attachment.fileName, QMimeDatabase::MatchExtension ).name();
}

} // anonymous namespace

bool ChatMessage::setReaction( VNumber reactor_id, const QString& emoji, const QDateTime& timestamp )
{
  if( reactor_id == ID_INVALID || emoji.isEmpty() )
    return false;

  auto it = m_reactions.find( reactor_id );
  if( it != m_reactions.end() )
  {
    if( it.value().timestamp.isValid() && timestamp.isValid() && it.value().timestamp > timestamp )
      return false; // an older write -- the stored reaction is the later intent, see this method's own doc comment

    if( it.value().emoji == emoji && it.value().timestamp == timestamp )
      return false;

    it.value().emoji = emoji;
    it.value().timestamp = timestamp;
    it.value().pendingRecipientIds.clear(); // a replace restarts the sender-side bookkeeping from scratch
    return true;
  }

  ChatMessageReaction reaction;
  reaction.reactorId = reactor_id;
  reaction.emoji = emoji;
  reaction.timestamp = timestamp;
  m_reactions.insert( reactor_id, reaction );
  return true;
}

bool ChatMessage::removeReaction( VNumber reactor_id, const QDateTime& timestamp )
{
  auto it = m_reactions.find( reactor_id );
  if( it == m_reactions.end() )
    return false;

  if( it.value().timestamp.isValid() && timestamp.isValid() && it.value().timestamp > timestamp )
    return false; // same last-write-wins rule as setReaction()

  m_reactions.erase( it );
  return true;
}

bool ChatMessage::setReactionPendingRecipients( VNumber reactor_id, const VNumberSet& pending_recipient_ids )
{
  auto it = m_reactions.find( reactor_id );
  if( it == m_reactions.end() )
    return false;

  it.value().pendingRecipientIds = pending_recipient_ids;
  return true;
}

ChatMessageReaction ChatMessage::reaction( VNumber reactor_id ) const
{
  return m_reactions.value( reactor_id );
}

void ChatMessage::copyReactionStateFrom( const ChatMessage& other )
{
  m_reactions = other.m_reactions;
  m_pendingReactionRemovalRecipientIds = other.m_pendingReactionRemovalRecipientIds;
}

bool ChatMessage::hasPhotoOrVideo() const
{
  const QString mime_type = effectiveMimeType( m_attachment );
  return mime_type.startsWith( QLatin1String( "image/" ) ) || mime_type.startsWith( QLatin1String( "video/" ) );
}

bool ChatMessage::isVideo() const
{
  return effectiveMimeType( m_attachment ).startsWith( QLatin1String( "video/" ) );
}

void ChatMessage::markDeletedForEveryone( const QDateTime& deleted_at )
{
  m_wasPhotoOrVideo = m_wasPhotoOrVideo || hasPhotoOrVideo();
  m_deletedAt = deleted_at;
  m_editedAt = QDateTime();
  m_changeShownAt = QDateTime(); // the caller places the deletion's own
  m_text.clear();
  m_isAutoResponse = false;
  m_isImportant = false;
  m_attachment = ChatMessageAttachment();
  m_replyToMessageUuid = QUuid();
  m_replyToSenderId = ID_INVALID;
  m_replyToSenderUuid = QUuid();
  m_replyToTextExcerpt.clear();
  m_replyToAttachment = ChatMessageAttachment();
  m_isReplyToDeleted = false;
  m_forwardedFromSenderId = ID_INVALID;
  m_forwardedFromSenderName.clear();
  m_forwardedFromSenderUuid = QUuid();
  m_invitation = GroupInvitation();
  m_invitationAnswer = GroupInvitationAnswer();
  m_pluginInvitation = PluginInvitation();
  m_pluginInvitationAnswer = PluginInvitationAnswer();
  m_pluginMissedAttempt = PluginMissedAttempt();
  m_poll = ChatPoll();
  m_textFormat = ChatTextFormat();
  m_newerWire.clear();
  m_mentions.clear();
  m_mentionsMe = false;
  m_reactions.clear();
  m_pendingReactionRemovalRecipientIds.clear();
}

void ChatMessage::markReplyToDeleted()
{
  m_isReplyToDeleted = true;
  m_replyToTextExcerpt.clear();
  m_replyToAttachment = ChatMessageAttachment();
}

bool ChatMessage::addRecipient( VNumber recipientId )
{
  if( recipientId == ID_INVALID || m_receipts.contains( recipientId ) )
    return false;

  RecipientInfo info;
  info.recipientId = recipientId;
  info.state = ReceiptState::Pending;
  m_receipts.insert( recipientId, info );
  return true;
}

bool ChatMessage::removeRecipient( VNumber recipientId )
{
  return m_receipts.remove( recipientId );
}

int ChatMessage::addRecipients( const VNumberSet& recipients )
{
  int addedCount = 0;
  for( VNumber id : recipients )
  {
    if( addRecipient( id ) )
      ++addedCount;
  }
  return addedCount;
}

void ChatMessage::restoreRecipientInfo( const RecipientInfo& info )
{
  if( info.recipientId == ID_INVALID )
    return;

  m_receipts.insert( info.recipientId, info );
}

void ChatMessage::updateRecipientState( VNumber recipientId, ReceiptState state, const QDateTime& dt )
{
  auto it = m_receipts.find( recipientId );
  if( it == m_receipts.end() )
    return;

  const auto confirmation_level = []( ReceiptState receipt_state ) noexcept
  {
    return receipt_state == ReceiptState::Read ? 2 : ( receipt_state == ReceiptState::Delivered ? 1 : 0 );
  };
  if( confirmation_level( state ) < confirmation_level( it->state ) )
    return;

  it->state = state;
  if( state == ReceiptState::Delivered )
  {
    if( it->deliveryTimestamp.isNull() )
      it->deliveryTimestamp = dt;
  }
  else if( state == ReceiptState::Read )
  {
    if( it->readTimestamp.isNull() )
      it->readTimestamp = dt;
    if( it->deliveryTimestamp.isNull() )
      it->deliveryTimestamp = dt;
  }
}

ReceiptState ChatMessage::recipientState( VNumber recipientId ) const
{
  auto it = m_receipts.constFind( recipientId );
  if( it != m_receipts.constEnd() )
    return it->state;

  return ReceiptState::Pending;
}

VNumberSet ChatMessage::recipients() const
{
  VNumberSet set;
  for( auto it = m_receipts.cbegin(); it != m_receipts.cend(); ++it )
    set.add( it.key() );

  return set;
}

VNumberSet ChatMessage::pendingRecipients() const
{
  VNumberSet pendingSet;
  for( auto it = m_receipts.cbegin(); it != m_receipts.cend(); ++it )
  {
    if( it.value().state == ReceiptState::Pending || it.value().state == ReceiptState::Failed )
      pendingSet.add( it.key() );
  }

  return pendingSet;
}

bool ChatMessage::allRecipientsDelivered() const
{
  for( const auto& info : m_receipts )
  {
    if( info.state != ReceiptState::Delivered && info.state != ReceiptState::Read )
      return false;
  }

  return true;
}

bool ChatMessage::allRecipientsRead() const
{
  for( const auto& info : m_receipts )
  {
    if( info.state != ReceiptState::Read )
      return false;
  }

  return true;
}

RecipientInfo ChatMessage::recipientInfo( VNumber recipientId ) const
{
  return m_receipts.value( recipientId, RecipientInfo{} );
}

ReceiptState ChatMessage::overallState() const
{
  if( m_receipts.isEmpty() )
    return ReceiptState::Pending;

  bool allRead = true;
  bool allDelivered = true;
  bool allSent = true;
  bool allFailed = true;

  // A Failed recipient is left out of the aggregate: the others say how
  // far the message got, and it is Failed only when nobody got it.
  for( const auto& info : m_receipts )
  {
    if( info.state == ReceiptState::Failed )
      continue;
    allFailed = false;

    if( info.state != ReceiptState::Read )
      allRead = false;

    if( info.state != ReceiptState::Delivered && info.state != ReceiptState::Read )
      allDelivered = false;

    if( info.state != ReceiptState::Sent && info.state != ReceiptState::Delivered && info.state != ReceiptState::Read )
      allSent = false;
  }

  if( allFailed ) return ReceiptState::Failed;
  if( allRead ) return ReceiptState::Read;
  if( allDelivered ) return ReceiptState::Delivered;
  if( allSent ) return ReceiptState::Sent;

  return ReceiptState::Pending;
}

int ChatMessage::readCount() const
{
  int count = 0;
  for( const auto& info : m_receipts )
  {
    if( info.state == ReceiptState::Read )
      ++count;
  }
  return count;
}

QJsonObject ChatMessage::toJsonObject() const
{
  QJsonObject json;
  json["text"] = m_text;
  json["isAutoResponse"] = m_isAutoResponse;

  if( hasAttachment() )
  {
    QJsonObject attachment_obj;
    attachment_obj["fileName"] = m_attachment.fileName;
    attachment_obj["fileSize"] = static_cast<double>( m_attachment.fileSize );
    attachment_obj["contentHash"] = QString::fromLatin1( m_attachment.contentHash.toBase64() );
    attachment_obj["mimeType"] = m_attachment.mimeType;
    attachment_obj["isVoiceMessage"] = m_attachment.isVoiceMessage;
    attachment_obj["durationMs"] = m_attachment.durationMs;
    if( !m_attachment.waveform.isEmpty() )
      attachment_obj["waveform"] = QString::fromLatin1( m_attachment.waveform.toBase64() );
    if( m_attachment.reducedForBluetooth )
      attachment_obj["reducedForBluetooth"] = true;
    json["attachment"] = attachment_obj;
  }

  if( isReply() )
  {
    QJsonObject reply_to_obj;
    reply_to_obj["messageUuid"] = m_replyToMessageUuid.toString( QUuid::WithoutBraces );
    reply_to_obj["senderId"] = static_cast<VNumberToJson>( m_replyToSenderId );
    if( !m_replyToSenderUuid.isNull() )
      reply_to_obj["senderUuid"] = m_replyToSenderUuid.toString( QUuid::WithoutBraces );
    reply_to_obj["textExcerpt"] = m_replyToTextExcerpt;
    if( m_isReplyToDeleted )
      reply_to_obj["deleted"] = true;
    if( !m_replyToAttachment.fileName.isEmpty() )
    {
      QJsonObject quoted_attachment_obj;
      quoted_attachment_obj["fileName"] = m_replyToAttachment.fileName;
      quoted_attachment_obj["isVoiceMessage"] = m_replyToAttachment.isVoiceMessage;
      quoted_attachment_obj["durationMs"] = m_replyToAttachment.durationMs;
      reply_to_obj["attachment"] = quoted_attachment_obj;
    }
    json["replyTo"] = reply_to_obj;
  }

  if( isForwarded() )
  {
    QJsonObject forwarded_from_obj;
    forwarded_from_obj["senderId"] = static_cast<VNumberToJson>( m_forwardedFromSenderId );
    forwarded_from_obj["senderName"] = m_forwardedFromSenderName;
    if( !m_forwardedFromSenderUuid.isNull() )
      forwarded_from_obj["senderUuid"] = m_forwardedFromSenderUuid.toString( QUuid::WithoutBraces );
    json["forwardedFrom"] = forwarded_from_obj;
  }

  if( isInvitation() )
  {
    QJsonObject invitation_obj;
    invitation_obj["groupUuid"] = m_invitation.groupUuid.toString( QUuid::WithoutBraces );
    invitation_obj["groupName"] = m_invitation.groupName;
    invitation_obj["groupColor"] = m_invitation.groupColor;
    if( !m_invitation.avatarPng.isEmpty() )
      invitation_obj["avatarPng"] = QString::fromLatin1( m_invitation.avatarPng.toBase64() );
    invitation_obj["memberCount"] = static_cast<qint64>( m_invitation.memberCount );
    invitation_obj["invitationId"] = m_invitation.invitationId.toString( QUuid::WithoutBraces );
    invitation_obj["expiresAt"] = m_invitation.expiresAt.isValid() ? m_invitation.expiresAt.toMSecsSinceEpoch() : qint64( 0 );
    json["invitation"] = invitation_obj;
  }

  if( isInvitationAnswer() )
    json["invitationAnswer"] = m_invitationAnswer.toJsonObject();

  if( isPluginInvitation() )
    json["pluginInvitation"] = m_pluginInvitation.toJsonObject();

  if( isPluginInvitationAnswer() )
    json["pluginInvitationAnswer"] = m_pluginInvitationAnswer.toJsonObject();

  if( isPluginMissedAttempt() )
    json["pluginMissedAttempt"] = m_pluginMissedAttempt.toJsonObject();

  if( isPoll() )
    json["poll"] = m_poll.toJsonObject();

  if( isCode() )
  {
    json["textKind"] = ChatTextFormat::kindName( m_textFormat.kind );
    if( !m_textFormat.language.isEmpty() )
      json["language"] = m_textFormat.language;
  }
  if( !m_newerWire.isEmpty() )
    json["newerWire"] = QString::fromLatin1( m_newerWire.toBase64() );

  if( isDefaultChatPreview() )
    json["defaultChatPreview"] = m_defaultChatPreview.toJsonObject();
  if( m_sentToEveryone )
    json["sentToEveryone"] = true;
  if( m_wasPhotoOrVideo )
    json["wasPhotoOrVideo"] = true;
  if( m_compactId.has_value() )
    json["compactId"] = static_cast<qint64>( *m_compactId );
  if( m_overMesh )
    json["link"] = QStringLiteral( "mesh" );
  if( hasPublicSender() )
    json["publicSender"] = m_publicSender.toJsonObject();
  if( m_callForHelp )
    json["callForHelp"] = true;

  if( !m_mentions.isEmpty() )
  {
    QJsonArray mentions_array;
    for( const ChatMention& mention : m_mentions )
    {
      QJsonObject mention_obj;
      if( !mention.isEveryone() )
        mention_obj["user"] = mention.userUuid.toString( QUuid::WithoutBraces );
      mention_obj["start"] = static_cast<qint64>( mention.start );
      mention_obj["length"] = static_cast<qint64>( mention.length );
      mentions_array.append( mention_obj );
    }
    json["mentions"] = mentions_array;
  }

  return json;
}

void ChatMessage::fromJsonObject( const QJsonObject& json )
{
  m_text = json["text"].toString();
  m_isAutoResponse = json["isAutoResponse"].toBool();

  m_attachment = ChatMessageAttachment();
  if( json.contains( "attachment" ) )
  {
    const QJsonObject attachment_obj = json["attachment"].toObject();
    m_attachment.fileName = attachment_obj["fileName"].toString();
    m_attachment.fileSize = static_cast<FileSizeType>( attachment_obj["fileSize"].toDouble() );
    m_attachment.contentHash = QByteArray::fromBase64( attachment_obj["contentHash"].toString().toLatin1() );
    m_attachment.mimeType = attachment_obj["mimeType"].toString();
    m_attachment.isVoiceMessage = attachment_obj["isVoiceMessage"].toBool();
    m_attachment.durationMs = attachment_obj["durationMs"].toVariant().toLongLong();
    m_attachment.waveform = QByteArray::fromBase64( attachment_obj["waveform"].toString().toLatin1() ).left( ChatMessageAttachment::c_maxVoiceWaveformBars );
    m_attachment.reducedForBluetooth = attachment_obj["reducedForBluetooth"].toBool(); // absent in an older row: an ordinary file
  }

  m_replyToMessageUuid = QUuid();
  m_replyToSenderId = ID_INVALID;
  m_replyToSenderUuid = QUuid();
  m_replyToTextExcerpt.clear();
  m_replyToAttachment = ChatMessageAttachment();
  m_isReplyToDeleted = false;
  if( json.contains( "replyTo" ) )
  {
    const QJsonObject reply_to_obj = json["replyTo"].toObject();
    m_replyToMessageUuid = QUuid::fromString( reply_to_obj["messageUuid"].toString() );
    m_replyToSenderId = static_cast<VNumber>( reply_to_obj["senderId"].toVariant().toULongLong() );
    m_replyToSenderUuid = QUuid::fromString( reply_to_obj["senderUuid"].toString() ); // absent unless the sender was nobody known here
    m_replyToTextExcerpt = reply_to_obj["textExcerpt"].toString();
    m_isReplyToDeleted = reply_to_obj["deleted"].toBool();
    if( reply_to_obj.contains( "attachment" ) ) // absent in a row whose quoted message has no attachment
    {
      const QJsonObject quoted_attachment_obj = reply_to_obj["attachment"].toObject();
      m_replyToAttachment.fileName = quoted_attachment_obj["fileName"].toString();
      m_replyToAttachment.isVoiceMessage = quoted_attachment_obj["isVoiceMessage"].toBool();
      m_replyToAttachment.durationMs = quoted_attachment_obj["durationMs"].toVariant().toLongLong();
    }
  }

  m_forwardedFromSenderId = ID_INVALID;
  m_forwardedFromSenderName.clear();
  m_forwardedFromSenderUuid = QUuid();
  if( json.contains( "forwardedFrom" ) )
  {
    const QJsonObject forwarded_from_obj = json["forwardedFrom"].toObject();
    m_forwardedFromSenderId = static_cast<VNumber>( forwarded_from_obj["senderId"].toVariant().toULongLong() );
    m_forwardedFromSenderName = forwarded_from_obj["senderName"].toString();
    m_forwardedFromSenderUuid = QUuid::fromString( forwarded_from_obj["senderUuid"].toString() ); // absent unless the sender was nobody known here
  }

  m_invitation = GroupInvitation();
  if( json.contains( "invitation" ) ) // absent in a row that carries no invitation
  {
    const QJsonObject invitation_obj = json["invitation"].toObject();
    m_invitation.groupUuid = QUuid::fromString( invitation_obj["groupUuid"].toString() );
    m_invitation.groupName = invitation_obj["groupName"].toString();
    m_invitation.groupColor = invitation_obj["groupColor"].toString();
    m_invitation.avatarPng = QByteArray::fromBase64( invitation_obj["avatarPng"].toString().toLatin1() );
    m_invitation.memberCount = static_cast<quint32>( invitation_obj["memberCount"].toVariant().toLongLong() );
    m_invitation.invitationId = QUuid::fromString( invitation_obj["invitationId"].toString() );
    const qint64 expires_msecs = invitation_obj["expiresAt"].toVariant().toLongLong();
    m_invitation.expiresAt = expires_msecs == 0 ? QDateTime() : QDateTime::fromMSecsSinceEpoch( expires_msecs );
  }

  m_invitationAnswer = GroupInvitationAnswer(); // absent in a row that is no invitation answer
  if( json.contains( "invitationAnswer" ) )
    m_invitationAnswer = GroupInvitationAnswer::fromJsonObject( json["invitationAnswer"].toObject() );

  m_pluginInvitation = PluginInvitation(); // absent in a row that carries no plugin invitation
  if( json.contains( "pluginInvitation" ) )
    m_pluginInvitation = PluginInvitation::fromJsonObject( json["pluginInvitation"].toObject() );

  m_pluginInvitationAnswer = PluginInvitationAnswer();
  if( json.contains( "pluginInvitationAnswer" ) )
    m_pluginInvitationAnswer = PluginInvitationAnswer::fromJsonObject( json["pluginInvitationAnswer"].toObject() );

  m_pluginMissedAttempt = PluginMissedAttempt();
  if( json.contains( "pluginMissedAttempt" ) )
    m_pluginMissedAttempt = PluginMissedAttempt::fromJsonObject( json["pluginMissedAttempt"].toObject() );

  m_poll = ChatPoll(); // absent in a row that is no poll
  if( json.contains( "poll" ) )
    m_poll = ChatPoll::fromJsonObject( json["poll"].toObject() );

  // Absent for prose; a kind a later build wrote and this one does not know is read as prose.
  m_textFormat = ChatTextFormat();
  if( ChatTextFormat::kindFromName( json["textKind"].toString() ) == ChatTextFormat::Kind::Code )
    m_textFormat = ChatTextFormat::code( json["language"].toString() );

  // A newer sender's blocks, kept for a later build: a value that does not decode is dropped, the row kept.
  m_newerWire.clear();
  if( json.contains( "newerWire" ) )
  {
    const auto decoded = QByteArray::fromBase64Encoding( json["newerWire"].toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors );
    if( decoded && decoded.decoded.size() >= c_newerWireHeaderBytes && decoded.decoded.size() <= ChatMessagePayload::c_maxNewerWireBytes + c_newerWireHeaderBytes )
      m_newerWire = decoded.decoded;
    else
      qCWarning( lcDatabase ) << "ChatMessage: a stored newerWire that does not read, dropped -- message" << m_messageUuid.toString( QUuid::WithoutBraces );
  }

  m_defaultChatPreview = json.contains( "defaultChatPreview" ) ? DefaultChatPreview::fromJsonObject( json["defaultChatPreview"].toObject() ) : DefaultChatPreview();
  m_sentToEveryone = json["sentToEveryone"].toBool();
  m_wasPhotoOrVideo = json["wasPhotoOrVideo"].toBool();

  // Absent for every message but a private one sent from here; a value out of 32 bits is a damaged row's, read as none.
  m_compactId.reset();
  const qint64 compact_id = json["compactId"].toInteger( -1 );
  if( compact_id >= 0 && compact_id <= static_cast<qint64>( std::numeric_limits<quint32>::max() ) )
    m_compactId = static_cast<quint32>( compact_id );
  m_overMesh = json["link"].toString() == QLatin1String( "mesh" );
  m_publicSender = json.contains( "publicSender" ) ? ChatMessagePublicSender::fromJsonObject( json["publicSender"].toObject() ) : ChatMessagePublicSender();
  m_callForHelp = json["callForHelp"].toBool();

  // A user absent is "@all"; an entry whose range does not fit the text
  // is dropped, as from a peer.
  m_mentions.clear();
  const QJsonArray mentions_array = json["mentions"].toArray();
  for( const QJsonValue& value : mentions_array )
  {
    const QJsonObject mention_obj = value.toObject();
    ChatMention mention;
    mention.userUuid = QUuid::fromString( mention_obj["user"].toString() );
    mention.start = static_cast<quint32>( mention_obj["start"].toInteger( -1 ) );
    mention.length = static_cast<quint32>( mention_obj["length"].toInteger() );
    if( m_mentions.size() < ChatMention::c_maxMentions && mention.fitsText( m_text ) )
      m_mentions.append( mention );
  }
}
