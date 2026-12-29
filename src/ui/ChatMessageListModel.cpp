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

#include "ChatMessageListModel.h"
#include "RemoteFileName.h"
#include "EmojiCatalog.h"
#include "EmojiOnlyText.h"
#include "AttachmentThumbnailCache.h"
#include "AttachmentThumbnailMaker.h"
#include "ChatHistorySearch.h"
#include "ChatMentionScanner.h"
#include "ChatWebAddress.h"
#include "ChatMessagePreview.h"
#include "DurationText.h"

#include "ClockGuard.h"
#include "ColorPalette.h"
#include "CoreClient.h"
#include "CoreStateChatFactsSource.h"
#include "CoreStatePreviewSource.h"
#include "Log.h"
#include "LogText.h"
#include "MiniAppIconProvider.h"
#include "PickedFile.h"
#include "PluginInterface.h"
#include "PluginShownName.h"
#include "SafePictureReader.h"
#include "SavedFileIdentity.h"
#include "SmartWaitingLine.h"
#include "TextRules.h"
#include "UserListModel.h"
#include "VaultImageProvider.h"

#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QLocale>
#include <QtConcurrent>

#include <algorithm>
#include <limits>
#include <optional>
#include <utility>

namespace
{

/**
 * @brief The local calendar day an instant falls on, whatever time spec its QDateTime happens to carry.
 *
 * **Never `timestamp().date()` on its own**: the same message reaches
 * this model two ways over its life -- freshly placed, carrying a
 * local-time QDateTime (SmartChatMessagePlacement, ClockGuard::now()),
 * and read back from the database, where ChatMessage::fromJsonObject()
 * rebuilds it in UTC. QDate::date() answers in whatever spec it is
 * asked in, so a message sent at 00:30 in Italy moved to the previous
 * day the moment BeeBEEP was restarted, taking its day separator with
 * it. One helper, used by every reader of a message's day, rather than
 * a toLocalTime() each caller has to remember.
 */
[[nodiscard]] QDate localDayOf( const QDateTime& instant )
{
  return instant.toLocalTime().date();
}

/** The longest pause between two photos or videos of one album: more and the run ends (photos picked together leave within seconds of each other). */
constexpr qint64 c_albumMaxGapSecs = 30;

/** The roles whose change can move a row into or out of an album. */
const QList<int> c_albumMembershipRoles = {
  ChatMessageListModel::TimestampRole, ChatMessageListModel::SenderIdRole, ChatMessageListModel::HasAttachmentRole,
  ChatMessageListModel::AttachmentFileNameRole, ChatMessageListModel::AttachmentMimeTypeRole,
  ChatMessageListModel::AttachmentIsVoiceMessageRole, ChatMessageListModel::IsDeletedRole, ChatMessageListModel::SystemLineRole
};

/** The roles an album adds: what recomputeAlbums() re-emits, and what onOwnDataChanged() never reacts to. */
const QList<int> c_albumRoles = {
  ChatMessageListModel::AlbumIdRole, ChatMessageListModel::AlbumIndexRole, ChatMessageListModel::AlbumSizeRole,
  ChatMessageListModel::AlbumItemsRole, ChatMessageListModel::AlbumDeliveryStateRole, ChatMessageListModel::AlbumTimestampRole,
  ChatMessageListModel::AlbumHiddenRole, ChatMessageListModel::AlbumReducedForBluetoothRole
};

/** The first row's roles that follow its members: re-emitted when any member changes. */
const QList<int> c_albumHeadRoles = {
  ChatMessageListModel::AlbumItemsRole, ChatMessageListModel::AlbumDeliveryStateRole, ChatMessageListModel::AlbumTimestampRole,
  ChatMessageListModel::AlbumReducedForBluetoothRole
};

/** @brief How many of message's recipients have it, Delivered or Read -- the local user, a received message's own bookkeeping recipient, never counted. */
[[nodiscard]] int deliveredCountOf( const ChatMessage& message )
{
  int delivered = 0;
  for( VNumber recipient_id : message.recipients() )
  {
    if( recipient_id == ID_LOCAL_USER )
      continue;
    const ChatMessage::ReceiptState state = message.recipientState( recipient_id );
    if( state == ChatMessage::ReceiptState::Delivered || state == ChatMessage::ReceiptState::Read )
      ++delivered;
  }
  return delivered;
}

/** Rows per page, the first and every older one: a page shorter than this is the start of the conversation. */
constexpr int c_historyPageSize = 50;

/** The most rows a catch-up fills between the newest page and the rows shown: beyond it the rows shown are let go, so the GUI thread never takes thousands at once. */
constexpr int c_catchUpFillCapRows = 500;
/** An older page unanswered for this long is reported failed (the retry line); the database thread answers in milliseconds, this is a stall. */
constexpr int c_olderPageTimeoutMs = 10000;
/** The pause after the last change of the search text before it is searched: a word typed is one search, not one per key. */
constexpr int c_searchPauseMs = 250;

/** What an attachment thumbnail's URL starts with -- the provider Main.cpp registers as "attachment". */
const QString c_attachmentThumbnailUrlPrefix = QStringLiteral( "image://attachment/" );

} // anonymous namespace

ChatMessageListModel::ChatMessageListModel( CoreClient& client, QObject* parent )
 : QAbstractListModel( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "ChatMessageListModel" ) );

  connect( &m_client, &CoreClient::chatHistoryLoaded, this, &ChatMessageListModel::onChatHistoryLoaded );
  connect( &m_client, &CoreClient::chatHistoryFileTransfersLoaded, this, &ChatMessageListModel::onChatHistoryFileTransfersLoaded );
  connect( &m_client, &CoreClient::fileTransferListLoaded, this, &ChatMessageListModel::onCatchUpTransfersLoaded );
  connect( &m_client, &CoreClient::vaultAttachmentReady, this, &ChatMessageListModel::onVaultAttachmentReady );
  m_olderPageTimer.setSingleShot( true );
  m_olderPageTimer.setInterval( c_olderPageTimeoutMs );
  connect( &m_olderPageTimer, &QTimer::timeout, this, &ChatMessageListModel::onOlderPageTimedOut );
  // The albums follow the rows, whichever function changed them.
  m_albumTimer.setSingleShot( true );
  m_albumTimer.setInterval( 0 );
  connect( &m_albumTimer, &QTimer::timeout, this, &ChatMessageListModel::recomputeAlbums );
  connect( this, &QAbstractItemModel::rowsInserted, this, &ChatMessageListModel::onOwnRowsChanged );
  connect( this, &QAbstractItemModel::rowsRemoved, this, &ChatMessageListModel::onOwnRowsChanged );
  connect( this, &QAbstractItemModel::modelReset, this, &ChatMessageListModel::onOwnRowsChanged );
  connect( this, &QAbstractItemModel::dataChanged, this, &ChatMessageListModel::onOwnDataChanged );
  connect( &m_client, &CoreClient::chatMessageAdded, this, [ this ]( const ChatMessage& message )
  {
    if( message.groupId() == m_chatId )
      takeMessage( message );
  } );
  // A line BeeBEEP wrote: never a chatMessageAdded(), and never in the
  // database -- Core keeps it for the run, and onChatHistoryLoaded()
  // merges it back into every reload.
  connect( &m_client, &CoreClient::chatSystemLineAdded, this, [ this ]( const ChatMessage& line )
  {
    if( line.groupId() == m_chatId )
      upsertMessage( line );
  } );

  // Where an invitation stands lives in Core: the inviter's record, our
  // acceptance, the group joined.
  connect( &m_client, &CoreClient::groupUpdated, this, &ChatMessageListModel::refreshInvitationRows );
  connect( &m_client, &CoreClient::groupUpdated, this, [ this ]( VNumber group_id )
  {
    if( group_id == m_chatId )
      refreshPollRows();
  } );
  connect( &m_client, &CoreClient::groupJoined, this, &ChatMessageListModel::refreshInvitationRows );
  connect( &m_client, &CoreClient::groupAcceptanceRemovalRequested, this, &ChatMessageListModel::refreshInvitationRows );
  connect( &m_client, &CoreClient::groupAcceptancePersistRequested, this, &ChatMessageListModel::refreshInvitationRows );

  // Where a plugin session invitation stands is the published plugins domain: CoreClient's relays, each after its
  // publication. The plugin policy is the rc's, fixed for the run: no relay is needed for it.
  connect( &m_client, &CoreClient::inviteAnswered, this, &ChatMessageListModel::onPluginFactsChanged );
  connect( &m_client, &CoreClient::sessionStarted, this, &ChatMessageListModel::onPluginFactsChanged );
  connect( &m_client, &CoreClient::sessionEnded, this, [ this ]( const QUuid& session_id )
  {
    m_answeringSessions.remove( session_id ); // over: no answer of ours is waited for any more
    onPluginFactsChanged();
  } );
  connect( &m_client, &CoreClient::sessionSuspended, this, &ChatMessageListModel::onPluginFactsChanged );
  connect( &m_client, &CoreClient::registryChanged, this, &ChatMessageListModel::onPluginFactsChanged );
  // Whether a contact may be called back moves with its presence and its block too.
  connect( &m_client, &CoreClient::userConnected, this, &ChatMessageListModel::askCallBackVerdicts );
  connect( &m_client, &CoreClient::userDisconnected, this, &ChatMessageListModel::askCallBackVerdicts );
  connect( &m_client, &CoreClient::userBlockedChanged, this, &ChatMessageListModel::askCallBackVerdicts );

  connect( &m_client, &CoreClient::userUpdated, this, &ChatMessageListModel::refreshMessagesFromSender );

  // The search inside the chat: the pause after a key, then the history's batches.
  m_searchPauseTimer.setSingleShot( true );
  m_searchPauseTimer.setInterval( c_searchPauseMs );
  connect( &m_searchPauseTimer, &QTimer::timeout, this, &ChatMessageListModel::startSearch );
  connect( &m_client, &CoreClient::chatSearchFound, this, &ChatMessageListModel::onChatSearchFound );
  connect( &m_client, &CoreClient::chatSearchFinished, this, &ChatMessageListModel::onChatSearchFinished );

  // The unread-jump chip -- the exact same
  // Core::unreadCounts()/unreadCountChanged() plumbing ChatListModel's own
  // per-row badge already reads, filtered to whichever chat is currently
  // open (see unreadCount()'s own doc comment).
  connect( &m_client, &CoreClient::unreadCountChanged, this, [ this ]( VNumber chat_id, int unread_count )
  {
    if( chat_id != m_chatId || unread_count == m_unreadCount )
      return;

    m_unreadCount = unread_count;
    emit unreadCountChanged();
  } );
  connect( &m_client, &CoreClient::unreadMentionCountChanged, this, [ this ]( VNumber chat_id, int unread_mention_count )
  {
    if( chat_id != m_chatId || unread_mention_count == m_unreadMentionCount )
      return;

    m_unreadMentionCount = unread_mention_count;
    emit unreadMentionCountChanged();
  } );

  connect( &m_client, &CoreClient::attachmentThumbnailReady, this, &ChatMessageListModel::onAttachmentThumbnailReady );

  connect( &m_client, &CoreClient::fileTransferRecordChanged, this, [ this ]( const FileTransferRecord& record )
  {
    PeerTransferState peer_state = peerTransferStateFromRecord( record );
    if( peer_state.state == FileTransferState::Failed ) // the record does not carry it: kept while the row stays Failed
      peer_state.saveFailedFolder = m_transferPeerStates.value( record.messageId ).value( record.peerUuid ).saveFailedFolder;
    upsertPeerTransferState( record.messageId, record.peerUuid, peer_state );
  } );

  connect( &m_client, &CoreClient::fileTransferSaveFailed, this, [ this ]( const QUuid& message_id, const QUuid& peer_uuid, const QString& folder )
  {
    PeerTransferState peer_state = m_transferPeerStates.value( message_id ).value( peer_uuid );
    peer_state.saveFailedFolder = folder;
    upsertPeerTransferState( message_id, peer_uuid, peer_state );
  } );

  connect( &m_client, &CoreClient::fileTransferStateChanged, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction, FileTransferState state, FileTransferHold held_by )
  {
    PeerTransferState peer_state = m_transferPeerStates.value( message_id ).value( peer_uuid );
    peer_state.state = state;
    if( state != FileTransferState::Failed )
      peer_state.saveFailedFolder.clear(); // a retry under way: the old folder no longer says why
    peer_state.heldBy = state == FileTransferState::Paused ? ( held_by != FileTransferHold::None ? held_by : peer_state.heldBy ) : FileTransferHold::None;
    upsertPeerTransferState( message_id, peer_uuid, peer_state );
  } );

  connect( &m_client, &CoreClient::fileTransferRejected, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason )
  {
    PeerTransferState peer_state = m_transferPeerStates.value( message_id ).value( peer_uuid );
    peer_state.rejectReason = reason;
    upsertPeerTransferState( message_id, peer_uuid, peer_state );
  } );

  // An own file's row ended because the original is not the file offered:
  // the reason the bubble reads ("Send the changed file" on SourceChanged).
  connect( &m_client, &CoreClient::fileTransferSourceEnded, this, [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason )
  {
    PeerTransferState peer_state = m_transferPeerStates.value( message_id ).value( peer_uuid );
    peer_state.state = FileTransferState::Failed;
    peer_state.rejectReason = reason;
    upsertPeerTransferState( message_id, peer_uuid, peer_state );
  } );

  // A peer found to be 5.x (or no longer): its received files' arrows follow.
  connect( &m_client, &CoreClient::legacyPeersChanged, this, [ this ]()
  {
    if( rowCount() > 0 )
      emit dataChanged( index( 0 ), index( rowCount() - 1 ), { SenderIsLegacyRole } );
  } );

  connect( &m_client, &CoreClient::fileTransferUnavailable, this, [ this ]( const QUuid& message_id, const QUuid& peer_uuid )
  {
    PeerTransferState peer_state = m_transferPeerStates.value( message_id ).value( peer_uuid );
    peer_state.state = FileTransferState::Failed;
    peer_state.rejectReason = FileTransferControlPayload::Reason::NoLongerAvailable;
    upsertPeerTransferState( message_id, peer_uuid, peer_state );
  } );

  connect( &m_client, &CoreClient::fileTransferProgress, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction, FileSizeType bytes_transferred, FileSizeType total_bytes )
  {
    PeerTransferState peer_state = m_transferPeerStates.value( message_id ).value( peer_uuid );
    peer_state.bytesTransferred = bytes_transferred;
    peer_state.totalBytes = total_bytes;
    upsertPeerTransferState( message_id, peer_uuid, peer_state );
  } );

  // A removed record is a cancel -- ours or the peer's (Core emits it from
  // nowhere else): the peer's state becomes Canceled rather than being
  // forgotten, or an empty set would read as a fresh offer again (the
  // aggregate's "nothing known yet" default) with Accept/Reject or
  // "Waiting for recipient..." back on the bubble.
  connect( &m_client, &CoreClient::fileTransferRecordRemoved, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction )
  {
    PeerTransferState peer_state = m_transferPeerStates.value( message_id ).value( peer_uuid );
    peer_state.state = FileTransferState::Canceled;
    upsertPeerTransferState( message_id, peer_uuid, peer_state );
  } );

  // The pinned message: filtered to the currently open chat, same shape
  // unreadCountChanged() above already uses. Repaints IsPinnedRole
  // across every loaded row rather than tracking exactly which one or
  // two rows changed (the newly-pinned one, and whichever was pinned
  // before) -- a chat history page is small, and this is a rare event,
  // so the simpler blanket repaint costs nothing worth avoiding.
  connect( &m_client, &CoreClient::pinnedMessageChanged, this, [ this ]( VNumber chat_id, const QUuid& )
  {
    if( chat_id != m_chatId )
      return;

    for( int row = 0; row < m_messages.size(); ++row )
    {
      const QModelIndex model_index = index( row );
      emit dataChanged( model_index, model_index, { IsPinnedRole } );
    }

    emit pinnedMessageChanged();
  } );

  // The typing indicator: filtered to the currently open chat, same shape
  // unreadCountChanged()/pinnedMessageChanged() above already use. Never
  // touches m_messages/resident state of its own here --
  // typingSenderDisplayNames() reads Core::currentlyTypingUsersInChat()
  // live on demand, this connection exists purely to tell QML "go re-read
  // that property now."
  connect( &m_client, &CoreClient::typingStateChanged, this, [ this ]( VNumber chat_id, VNumber, ChatActivity )
  {
    if( chat_id != m_chatId )
      return;

    emit typingIndicatorChanged();
  } );
  // After a hold: who types, the counts and the newest messages read again.
  connect( &m_client, &CoreClient::pictureApplied, this, [ this ]( const CoreState& ) { catchUp(); } );

  // Every change after a message's arrival comes as what changed, never
  // as the message: the resident row is patched in place.
  connect( &m_client, &CoreClient::chatMessageReceiptChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber recipient_id, ChatMessage::ReceiptState state, const QDateTime& at,
              ChatMessageReceiptReason, const ChatMessageReceiptSummary& )
  {
    patchMessage( chat_id, message_uuid, [ recipient_id, state, at ]( ChatMessage& message )
    {
      message.updateRecipientState( recipient_id, state, at );
    }, { DeliveryStateRole, DeliveredCountRole } );
  } );

  connect( &m_client, &CoreClient::chatMessagesMarkedRead, this, [ this ]( VNumber chat_id, const QList<QUuid>& message_uuids, const QDateTime& at )
  {
    for( const QUuid& message_uuid : message_uuids )
    {
      patchMessage( chat_id, message_uuid, [ at ]( ChatMessage& message )
      {
        message.addRecipient( ID_LOCAL_USER );
        message.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, at );
      }, { DeliveryStateRole } );
    }
  } );

  // The line above the composer: this chat's waiting messages, whoever they
  // wait for coming or going, our network up or down.
  connect( &m_client, &CoreClient::waitingMessagesChanged, this, [ this ]( VNumber chat_id ) { if( chat_id == m_chatId ) refreshWaitingLine(); } );
  connect( &m_client, &CoreClient::userConnected, this, &ChatMessageListModel::refreshWaitingLine );
  connect( &m_client, &CoreClient::userDisconnected, this, &ChatMessageListModel::refreshWaitingLine );
  connect( &m_client, &CoreClient::userUpdated, this, &ChatMessageListModel::refreshWaitingLine );
  connect( &m_client, &CoreClient::connectionProblemsChanged, this, &ChatMessageListModel::refreshWaitingLine );
  connect( &m_client, &CoreClient::networkStartProblemChanged, this, &ChatMessageListModel::refreshWaitingLine );
  connect( &m_client, &CoreClient::onlineStateChanged, this, &ChatMessageListModel::refreshWaitingLine );

  connect( &m_client, &CoreClient::chatMessageRecipientsWithdrawn, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, ChatMessageWithdrawalReason )
  {
    patchMessage( chat_id, message_uuid, [ recipient_ids ]( ChatMessage& message )
    {
      for( VNumber recipient_id : recipient_ids )
        message.removeRecipient( recipient_id );
    }, { DeliveryStateRole, DeliveredCountRole } );
  } );

  // A reaction never re-emits chatMessageAdded(), so this is the one
  // way a reacted-to row learns about it -- the local user's own (after
  // Core's lookup) and a peer's alike.
  connect( &m_client, &CoreClient::chatMessageReactionChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber, VNumber reactor_id, const QString& emoji, bool is_removal, const QDateTime& at )
  {
    patchMessage( chat_id, message_uuid, [ reactor_id, emoji, is_removal, at ]( ChatMessage& message )
    {
      if( is_removal )
        message.removeReaction( reactor_id, at );
      else
        message.setReaction( reactor_id, emoji, at );
    }, { ReactionsRole, OwnReactionRole } );
  } );

  // A vote and a closing never re-emit chatMessageAdded(): the poll's row learns them here.
  connect( &m_client, &CoreClient::chatPollVoteChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at )
  {
    patchMessage( chat_id, message_uuid, [ voter_id, &answers, &at ]( ChatMessage& message )
    {
      ChatPoll poll = message.poll();
      if( poll.setVote( voter_id, answers, at ) )
        message.setPoll( poll );
    }, { PollRole } );
  } );

  connect( &m_client, &CoreClient::chatPollClosed, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes,
              const QList<ChatPollElector>& absentees, bool record_known )
  {
    patchMessage( chat_id, message_uuid, [ &closed_at, &final_votes, &absentees, record_known ]( ChatMessage& message )
    {
      if( !message.isPoll() )
        return;
      ChatPoll poll = message.poll();
      poll.close( closed_at, final_votes );
      if( record_known )
        poll.setRecord( absentees );
      message.setPoll( poll );
    }, { PollRole } );
  } );

  connect( &m_client, &CoreClient::chatMessageReactionPendingChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool is_removal )
  {
    patchMessage( chat_id, message_uuid, [ recipient_ids, is_removal ]( ChatMessage& message )
    {
      if( is_removal )
        message.setPendingReactionRemovalRecipientIds( recipient_ids );
      else
        static_cast<void>( message.setReactionPendingRecipients( ID_LOCAL_USER, recipient_ids ) );
    }, { ReactionsRole, OwnReactionRole } );
  } );

  // Usually this model's own edit coming back (toggleMessageImportant(),
  // markVoicePlayed() repaint at once): repainted only when it changes something.
  connect( &m_client, &CoreClient::chatMessageStarredChanged, this, [ this ]( VNumber chat_id, const QUuid& message_uuid, bool starred )
  {
    const int row = rowForMessageId( message_uuid );
    if( row >= 0 && m_messages.at( row ).isImportant() == starred )
      return;
    patchMessage( chat_id, message_uuid, [ starred ]( ChatMessage& message ) { message.setImportant( starred ); }, { IsImportantRole } );
  } );

  // An edit and a deletion for everyone, the local user's or a peer's:
  // the row repaints in place, a deleted one as the placeholder, and every
  // loaded reply quoting a deleted one loses its quote.
  connect( &m_client, &CoreClient::chatMessageEdited, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const QString& text, const QList<ChatMention>& mentions, bool mentions_me, const QDateTime& edited_at,
              const QDateTime& change_shown_at )
  {
    patchMessage( chat_id, message_uuid, [ &text, &mentions, mentions_me, &edited_at, &change_shown_at ]( ChatMessage& message )
    {
      message.setText( text );
      message.setMentions( mentions );
      message.setMentionsMe( mentions_me );
      message.setEditedAt( edited_at );
      message.setChangeShownAt( change_shown_at );
    }, { TextRole, RichTextRole, MentionsMeRole, IsEditedRole, PresentationRole, EmojiCountRole } );
    if( chat_id == m_chatId && message_uuid == m_client.state().chats().pinnedMessageUuid( chat_id ) )
      emit pinnedMessageChanged();
  } );

  connect( &m_client, &CoreClient::chatMessageDeleted, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber, const QDateTime& deleted_at, const QDateTime& change_shown_at )
  {
    if( chat_id != m_chatId )
      return;
    patchMessage( chat_id, message_uuid, [ &deleted_at, &change_shown_at ]( ChatMessage& message )
    {
      message.markDeletedForEveryone( deleted_at );
      message.setChangeShownAt( change_shown_at );
      if( message.senderId() != ID_LOCAL_USER )
      {
        message.addRecipient( ID_LOCAL_USER );
        message.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, deleted_at );
      }
    }, {} );
    for( int row = 0; row < m_messages.size(); ++row )
    {
      if( m_messages.at( row ).replyToMessageUuid() != message_uuid || m_messages.at( row ).isReplyToDeleted() )
        continue;
      m_messages[ row ].markReplyToDeleted();
      const QModelIndex model_index = index( row );
      emit dataChanged( model_index, model_index, { ReplyToTextExcerptRole, ReplyToAttachmentIconRole, ReplyToDeletedRole } );
    }
    if( message_uuid == m_editingMessageUuid )
      cancelEdit();
    if( message_uuid == m_replyToMessageUuid )
      cancelReply();
  } );

  // The open chat deleted as a whole (Core::clearChat(), the chat's
  // information or the console): emptied as a fresh visit would find it --
  // the rows, a search, a selection, a reply, the paging, all started over;
  // the history asked for again finds nothing, the database's own removal
  // being ahead of it on the same thread.
  connect( &m_client, &CoreClient::chatCleared, this, [ this ]( VNumber chat_id )
  {
    if( chat_id == m_chatId && chat_id != ID_INVALID )
      resetForChat( chat_id );
  } );

  // Messages past their time, deleted while the chat is open: their rows
  // go, each run of neighbours at once, and the reader stays where they are.
  connect( &m_client, &CoreClient::chatMessagesExpired, this, [ this ]( VNumber chat_id, const QList<QUuid>& message_uuids )
  {
    if( chat_id != m_chatId || chat_id == ID_INVALID )
      return;
    const QSet<QUuid> gone( message_uuids.cbegin(), message_uuids.cend() );
    bool any = false;
    for( qsizetype last = m_messages.size() - 1; last >= 0; --last )
    {
      if( !gone.contains( m_messages.at( last ).messageUuid() ) )
        continue;
      qsizetype first = last;
      while( first > 0 && gone.contains( m_messages.at( first - 1 ).messageUuid() ) )
        --first;
      beginRemoveRows( QModelIndex(), static_cast<int>( first ), static_cast<int>( last ) );
      m_messages.remove( first, last - first + 1 );
      endRemoveRows();
      any = true;
      last = first;
    }
    if( any )
      refreshPluginInvitationRows(); // what an attempt collapsed reads as the database would give it back
  } );

  // A contact's old identity linked to her new one: the open chat, either of
  // the two, read again as the merged chat -- the database's move is ahead
  // of the history asked for, on the same thread.
  connect( &m_client, &CoreClient::chatMerged, this, [ this ]( VNumber from_chat_id, VNumber to_chat_id )
  {
    if( m_chatId == ID_INVALID || ( m_chatId != from_chat_id && m_chatId != to_chat_id ) )
      return;
    if( m_chatId == from_chat_id )
      setChatId( to_chat_id );
    else
      resetForChat( to_chat_id );
  } );

  // A deletion "for me" asked elsewhere (the console): the row goes here too.
  connect( &m_client, &CoreClient::messageDeleteRequested, this, [ this ]( const QUuid& message_uuid )
  {
    const int row = rowForMessageId( message_uuid );
    if( row < 0 )
      return; // this model's own deleteMessage() already removed it
    const bool was_attempt = m_messages.at( row ).isPluginMissedAttempt();
    beginRemoveRows( QModelIndex(), row, row );
    m_messages.removeAt( row );
    endRemoveRows();
    if( was_attempt )
      refreshPluginInvitationRows(); // what it collapsed reads as the database would give it back
  } );

  connect( &m_client, &CoreClient::chatMessageChangeMissedLegacyPeers, this,
    [ this ]( VNumber chat_id, const QUuid&, const VNumberSet& legacy_peer_ids, bool is_delete )
  {
    if( chat_id != m_chatId )
      return;
    QStringList names;
    for( VNumber peer_id : legacy_peer_ids )
      names.append( ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), peer_id ) );
    emit changeMissedLegacyPeers( QLocale().createSeparatedList( names ), static_cast<int>( names.size() ), is_delete );
  } );

  connect( &m_client, &CoreClient::chatMessageVoicePlayed, this, [ this ]( VNumber chat_id, const QUuid& message_uuid )
  {
    const int row = rowForMessageId( message_uuid );
    if( row >= 0 && m_messages.at( row ).isVoicePlayed() )
      return;
    patchMessage( chat_id, message_uuid, []( ChatMessage& message ) { message.setVoicePlayed( true ); }, { IsVoicePlayedRole } );
  } );

  // A 5.x's voice note kept as Opus: its name, size, waveform and length, by its uuid alone (unique).
  connect( &m_client, &CoreClient::chatMessageVoiceConverted, this, [ this ]( const QUuid& message_uuid, const ChatMessageAttachment& converted )
  {
    const int row = rowForMessageId( message_uuid );
    if( row < 0 )
      return; // not among the loaded rows -- the next history load reads the database, which has the change
    ChatMessageAttachment voice = m_messages.at( row ).attachment();
    voice.takeConvertedVoice( converted );
    m_messages[ row ].setAttachment( voice );
    const QModelIndex model_index = index( row );
    emit dataChanged( model_index, model_index );
  } );

  // A call's card after a restart reads the row: never lowered, as in the database.
  connect( &m_client, &CoreClient::chatMessageCallLengthWritten, this, [ this ]( VNumber chat_id, const QUuid& message_uuid, qint64 msecs )
  {
    patchMessage( chat_id, message_uuid, [ msecs ]( ChatMessage& message ) { message.setCallLengthMsecs( std::max( message.callLengthMsecs().value_or( msecs ), msecs ) ); },
                  { PluginInvitationRole } );
  } );
}

void ChatMessageListModel::setChatId( VNumber new_chat_id )
{
  if( new_chat_id == m_chatId )
    return; // genuinely nothing left to do on re-entry -- see this method's own doc comment

  // The chat being left: its draft is written now, not a second later.
  if( m_chatId != ID_INVALID )
    m_client.flushChatDraft( m_chatId );
  resetForChat( new_chat_id );
}

void ChatMessageListModel::resetForChat( VNumber new_chat_id )
{
  const bool chat_changes = new_chat_id != m_chatId;
  m_composerText.clear();
  m_draftReplyToUuid = QUuid();

  // A search is the chat's: leaving it cancels and forgets it, its text too.
  m_searchPauseTimer.stop();
  m_searchMatches.clear();
  m_searchMatchSet.clear();
  m_searchCurrent = -1;
  m_searchSeekUuid = QUuid();
  m_seekShowsMessage = false;
  if( !m_searchRequestId.isNull() )
    m_client.cancelChatSearch( std::exchange( m_searchRequestId, QUuid() ) );
  const bool had_search = !m_searchText.isEmpty() || m_searchScanning;
  m_searchText.clear();
  m_search = ChatTextSearch();
  m_searchSenderIds.clear();
  m_searchScanning = false;

  forgetPassedMessages();
  beginResetModel();
  m_messages.clear();
  m_chatId = new_chat_id;
  m_answeringSessions.clear();
  m_callBackVerdicts.clear();
  ++m_callBackGeneration; // an answer for the chat left is dropped
  endResetModel();
  if( had_search )
    emit searchChanged();

  // A selection is scoped to whichever chat it was made in -- carrying it
  // over to a freshly-switched-to chat would leave selectionActive() true
  // (and the bottom action bar showing) over messages that were never
  // actually selected here. beginResetModel()/endResetModel() above already
  // covers the per-row IsSelectedRole repaint, so only selectionChanged()
  // itself is still needed.
  if( !m_selectedMessageUuids.isEmpty() )
  {
    m_selectedMessageUuids.clear();
    emit selectionChanged();
  }

  // A reply, like a selection, is scoped to whichever chat it was started
  // in -- see setChatId()'s own reasoning for the selection case just above.
  cancelReply();
  cancelEdit();
  m_draftReplyToUuid = m_client.chatDraft( m_chatId ).replyTo; // given back by onChatHistoryLoaded()

  // Unlike selection/reply, the pin itself isn't cleared here -- it's a
  // durable, per-chat fact, not in-progress local UI state. Only the
  // QML-facing properties need a refresh, since they now describe a
  // different chat's own pin state.
  emit pinnedMessageChanged();

  // Same reasoning as the pin case just above -- Core keeps the resident
  // typing state itself, keyed by chat_id; only the QML-facing properties
  // need telling that they now describe a different chat's own state.
  emit typingIndicatorChanged();

  // The paging starts over with the chat: a page in flight for the old one
  // is told apart by its id and dropped on arrival.
  m_olderPageTimer.stop();
  m_pendingOlderRequestId = QUuid();
  m_pendingOlderPageSize = 0;
  m_pendingOlderUntilUuid = QUuid();
  m_firstPageLoaded = false;
  m_reachedStart = false;
  m_olderMessagesFailed = false;
  m_seekingOldestUnread = false;
  m_pendingCatchUpRequestId = QUuid(); // the chat left's
  m_catchUpReachUuid = QUuid();
  m_catchUpFilling = false;
  m_pendingHistoryRequestId = ( m_chatId != ID_INVALID ) ? m_client.requestChatHistory( m_chatId, ID_INVALID, c_historyPageSize ) : QUuid();
  emit olderMessagesChanged();

  if( chat_changes )
    emit chatIdChanged();
  refreshWaitingLine();

  const int new_unread_count = m_client.state().chats().unreadCounts().value( m_chatId, 0 );
  if( new_unread_count != m_unreadCount )
  {
    m_unreadCount = new_unread_count;
    emit unreadCountChanged();
  }

  const int new_unread_mention_count = m_client.state().chats().unreadMentionCounts().value( m_chatId, 0 );
  if( new_unread_mention_count != m_unreadMentionCount )
  {
    m_unreadMentionCount = new_unread_mention_count;
    emit unreadMentionCountChanged();
  }
}

int ChatMessageListModel::rowCount( const QModelIndex& parent ) const
{
  if( parent.isValid() )
    return 0;

  return m_messages.size();
}

QVariant ChatMessageListModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_messages.size() )
    return QVariant();

  const ChatMessage& message = m_messages.at( index.row() );

  switch( role )
  {
  case TextRole:               return message.text();
  case TimestampRole:          return message.timestamp();
  case IsOwnMessageRole:       return message.senderId() == ID_LOCAL_USER;
  case DeliveryStateRole:      return static_cast<int>( message.overallState() );
  case SenderIdRole:           return message.senderId();
  case SenderDisplayNameRole:  return ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), message );
  case SenderColorHexRole:     return m_client.state().users().findUser( message.senderId() ).profile().color();
  case SenderOriginRole:
    if( !message.hasPublicSender() )
      return QString();
    return message.publicSender().kind == ChatMessagePublicSender::Kind::Venue ? QStringLiteral( "venue" ) : QStringLiteral( "stranger" );
  case SenderFingerprintRole:  return publicSenderFingerprintShown( message );
  case IsCallForHelpRole:      return message.isCallForHelp();
  case IsSenderTimeUncheckedRole: return message.hasPublicSender() && message.publicSender().authorisationTimeUnchecked;
  case IsAutoResponseRole:     return message.isAutoResponse();
  case IsTemporaryRole:        return message.isTemporary();
  case MessageUuidRole:        return message.messageUuid();
  case HasAttachmentRole:      return message.hasAttachment();
  case AttachmentFileNameRole: return RemoteFileName::shownName( message.attachment().fileName );
  case AttachmentFileSizeRole: return static_cast<qlonglong>( message.attachment().fileSize );
  case AttachmentMimeTypeRole: return message.attachment().mimeType;
  case AttachmentIsVoiceMessageRole: return message.attachment().isVoiceMessage;
  case AttachmentDurationMsRole: return message.attachment().durationMs;
  case AttachmentContentHashRole: return message.attachment().contentHash;
  case AttachmentReducedForBluetoothRole: return message.attachment().reducedForBluetooth;
  case AlbumIdRole:            return m_albumPlaces.value( message.messageUuid() ).albumId;
  case AlbumIndexRole:         return m_albumPlaces.value( message.messageUuid() ).index;
  case AlbumSizeRole:          return m_albumPlaces.value( message.messageUuid() ).size;
  case AlbumHiddenRole:        return m_albumPlaces.value( message.messageUuid() ).hidden;
  case AlbumItemsRole:
  case AlbumDeliveryStateRole:
  case AlbumTimestampRole:
  case AlbumReducedForBluetoothRole:
  {
    const AlbumPlace place = m_albumPlaces.value( message.messageUuid() );
    if( place.index != 0 )
    {
      switch( role )
      {
      case AlbumItemsRole:         return QVariantList();
      case AlbumDeliveryStateRole: return -1;
      case AlbumTimestampRole:     return QDateTime();
      default:                     return false;
      }
    }
    if( role == AlbumItemsRole )
      return albumItems( place.albumId, c_albumTilesShown );

    std::optional<ChatMessage::ReceiptState> least_advanced;
    QDateTime newest;
    bool any_reduced = false;
    for( const QUuid& member_uuid : m_albumMembers.value( place.albumId ) )
    {
      const int member_row = rowForMessageId( member_uuid );
      if( member_row < 0 )
        continue;
      const ChatMessage& member = m_messages.at( member_row );
      const ChatMessage::ReceiptState state = member.overallState();
      if( !least_advanced.has_value() || state == ChatMessage::ReceiptState::Failed
          || ( *least_advanced != ChatMessage::ReceiptState::Failed && state < *least_advanced ) )
        least_advanced = state;
      if( !newest.isValid() || member.timestamp() > newest )
        newest = member.timestamp();
      any_reduced = any_reduced || member.attachment().reducedForBluetooth;
    }
    if( role == AlbumReducedForBluetoothRole )
      return any_reduced;
    if( role == AlbumDeliveryStateRole )
      return static_cast<int>( least_advanced.value_or( ChatMessage::ReceiptState::Pending ) );
    return newest;
  }
  case SenderIsLegacyRole:
    return message.senderId() != ID_LOCAL_USER && m_client.state().users().facts( message.senderId() ).legacy;
  case TransferHeldByNameRole:
  {
    const auto& peers = m_transferPeerStates.value( message.messageUuid() );
    if( peers.size() != 1 || peers.cbegin().value().heldBy != FileTransferHold::OtherPerson )
      return QString();
    return m_client.state().users().findUserByUuid( peers.cbegin().key() ).profile().displayName();
  }
  case TransferRejectedByNameRole:
  {
    // Exactly one recipient rejected: whose computer said no.
    QUuid rejecter;
    const auto& peers = m_transferPeerStates.value( message.messageUuid() );
    for( auto it = peers.cbegin(); it != peers.cend(); ++it )
    {
      if( it.value().state != FileTransferState::Rejected )
        continue;
      if( !rejecter.isNull() )
        return QString();
      rejecter = it.key();
    }
    return rejecter.isNull() ? QString() : m_client.state().users().findUserByUuid( rejecter ).profile().displayName();
  }
  case TransferSaveFailedFolderRole:
  {
    for( const PeerTransferState& peer_state : m_transferPeerStates.value( message.messageUuid() ) )
    {
      if( peer_state.state == FileTransferState::Failed && !peer_state.saveFailedFolder.isEmpty() )
        return QDir::toNativeSeparators( peer_state.saveFailedFolder );
    }
    return QString();
  }
  case TransferSourceChangedRole:
  {
    if( !message.hasAttachment() || message.senderId() != ID_LOCAL_USER )
      return false;
    const QHash<QUuid, PeerTransferState> peer_states = m_transferPeerStates.value( message.messageUuid() );
    return std::ranges::any_of( peer_states, []( const PeerTransferState& peer_state )
    {
      return peer_state.state == FileTransferState::Failed && peer_state.rejectReason == FileTransferControlPayload::Reason::SourceChanged;
    } );
  }
  case TransferRejectReasonRole:
  {
    // One reason to word, or none: every rejecting recipient named the same.
    // A download the sender can no longer send keeps its reason beside Failed.
    std::optional<FileTransferControlPayload::Reason> reason;
    for( const PeerTransferState& peer_state : m_transferPeerStates.value( message.messageUuid() ) )
    {
      // An own original edited after the offer is worded as gone too: what was offered is.
      const bool no_longer_available = peer_state.state == FileTransferState::Failed
                                       && ( peer_state.rejectReason == FileTransferControlPayload::Reason::NoLongerAvailable
                                            || peer_state.rejectReason == FileTransferControlPayload::Reason::SourceChanged );
      if( peer_state.state != FileTransferState::Rejected && !no_longer_available )
        continue;
      if( !peer_state.rejectReason || ( reason && *reason != *peer_state.rejectReason ) )
        return -1;
      reason = peer_state.rejectReason;
    }
    return reason ? static_cast<int>( *reason ) : -1;
  }
  case TransferStateRole:
  case TransferBytesTransferredRole:
  case TransferTotalBytesRole:
  {
    if( !message.hasAttachment() )
      return role == TransferStateRole ? QVariant( static_cast<int>( FileTransferState::None ) ) : QVariant( static_cast<qlonglong>( 0 ) );

    const QHash<QUuid, PeerTransferState> peer_states = m_transferPeerStates.value( message.messageUuid() );

    if( role == TransferStateRole )
      return static_cast<int>( aggregateTransferState( peer_states ) );

    FileSizeType total{ 0 };
    for( const PeerTransferState& peer_state : peer_states )
      total += ( role == TransferBytesTransferredRole ) ? peer_state.bytesTransferred : peer_state.totalBytes;
    return static_cast<qlonglong>( total );
  }
  case AttachmentThumbnailUrlRole:
  {
    if( !mp_thumbnailCache || !isPictureAttachment( message ) )
      return QString();
    const QString hash_hex = QString::fromLatin1( message.attachment().contentHash.toHex() );
    return mp_thumbnailCache->contains( hash_hex ) ? c_attachmentThumbnailUrlPrefix + hash_hex : QString();
  }
  case AttachmentOpenPathRole: return attachmentOpenPath( message );
  case AttachmentInVaultRole: return attachmentVaultKind( message ).has_value();
  case AttachmentLastPathRole: return QDir::toNativeSeparators( attachmentLastPath( message ) );
  case AttachmentLastFolderRole:
  {
    const QString last_path = attachmentLastPath( message );
    if( last_path.isEmpty() )
      return QString();
    const QFileInfo folder( QFileInfo( last_path ).absolutePath() );
    return folder.isDir() ? folder.absoluteFilePath() : QString();
  }
  case LocalPathRole:
  {
    if( !message.hasAttachment() )
      return QString();

    const QHash<QUuid, PeerTransferState> peer_states = m_transferPeerStates.value( message.messageUuid() );
    for( const PeerTransferState& peer_state : peer_states )
    {
      if( !peer_state.localPath.isEmpty() )
        return peer_state.localPath;
    }
    return QString();
  }
  case IsSelectedRole:         return m_selectedMessageUuids.contains( message.messageUuid() );
  case IsReplyRole:            return message.isReply();
  case RichTextRole:           return richText( message );
  case IsCurrentSearchMatchRole:
    return m_searchCurrent >= 0 && m_searchMatches.at( m_searchCurrent ) == message.messageUuid();
  case MentionsMeRole:         return message.mentionsMe();
  case IsEditedRole:           return message.isEdited();
  case IsDeletedRole:          return message.isDeleted();
  case PresentationRole:       return static_cast<int>( largeEmojiCount( message ) > 0 ? Presentation::LargeEmoji : Presentation::Normal );
  case EmojiCountRole:         return largeEmojiCount( message );
  case ReplyToDeletedRole:     return message.isReplyToDeleted();
  case ReplyToUnavailableRole:
    return message.isReply() && message.replyToSenderId() == ID_INVALID && message.replyToSenderUuid().isNull() && message.replyToTextExcerpt().isEmpty()
           && message.replyToAttachment().fileName.isEmpty();
  case DeliveredCountRole:     return deliveredCountOf( message );
  case ReplyToMessageUuidRole: return message.replyToMessageUuid();
  case ReplyToSenderNameRole:  return message.isReply() ? replyToSenderName( message ) : QString();
  case ReplyToSenderColorRole:
  {
    if( !message.isReply() )
      return QString();
    const VNumber quoted_id = quotedSenderId( message.replyToSenderId(), message.replyToSenderUuid() );
    if( quoted_id == ID_INVALID && !message.replyToSenderUuid().isNull() )
      return ColorPalette::forUuid( message.replyToSenderUuid() ); // what a row made for the uuid would have had
    return m_client.state().users().findUser( quoted_id ).profile().color();
  }
  case ReplyToTextExcerptRole:
    if( message.isReplyToDeleted() )
      return tr( "Deleted message" );
    return message.replyToTextExcerpt().isEmpty() ? ChatMessagePreview::quotedAttachmentText( message.replyToAttachment() ) : message.replyToTextExcerpt();
  case ReplyToAttachmentIconRole:
    return message.replyToTextExcerpt().isEmpty() ? ChatMessagePreview::quotedAttachmentIconName( message.replyToAttachment() ) : QString();
  case IsForwardedRole:        return message.isForwarded();
  case ForwardedFromDisplayNameRole:
  {
    if( !message.isForwarded() )
      return QString();

    const QString live_name = m_client.state().users().findUser( quotedSenderId( message.forwardedFromSenderId(), message.forwardedFromSenderUuid() ) ).profile().displayName();
    return live_name.isEmpty() ? message.forwardedFromSenderName() : live_name;
  }
  case IsImportantRole:        return message.isImportant();
  case IsPinnedRole:           return !message.messageUuid().isNull() && message.messageUuid() == m_client.state().chats().pinnedMessageUuid( m_chatId );
  case DayKeyRole:             return localDayOf( message.timestamp() ).toString( Qt::ISODate );
  case IsFirstMessageOfDayRole:
  {
    // The oldest currently-loaded row always shows a separator -- nothing
    // older is loaded to compare against (see this role's own doc comment
    // on that accepted page-boundary limitation).
    if( index.row() + 1 >= m_messages.size() )
      return true;

    return localDayOf( m_messages.at( index.row() ).timestamp() ) != localDayOf( m_messages.at( index.row() + 1 ).timestamp() );
  }
  case ReactionsRole:          return aggregatedReactions( message );
  case OwnReactionRole:        return message.reaction( ID_LOCAL_USER ).emoji;
  case AttachmentWaveformRole:
  {
    QVariantList bars;
    bars.reserve( message.attachment().waveform.size() );
    for( const char bar : message.attachment().waveform )
      bars.append( static_cast<int>( static_cast<quint8>( bar ) ) );
    return bars;
  }
  case SenderAvatarVersionRole:
  {
    const QDateTime last_modified = m_client.state().users().findUser( message.senderId() ).avatar().lastModified();
    return last_modified.isValid() ? last_modified.toMSecsSinceEpoch() : qint64( 0 );
  }
  case IsVoicePlayedRole:      return message.isVoicePlayed();
  case InvitationRole:         return message.isInvitation() ? invitationFields( message ) : QVariantMap();
  case InvitationAnswerLineRole: return message.isInvitationAnswer() ? invitationAnswerLine( message ) : QString();
  case PluginInvitationRole:   return message.isPluginInvitation() ? pluginInvitationFields( message ) : QVariantMap();
  case PluginInvitationAnswerLineRole: return message.isPluginInvitationAnswer() ? pluginInvitationAnswerLine( message ) : QString();
  case PluginRowHiddenRole:    return ( message.isPluginInvitation() || message.isPluginInvitationAnswer() ) && pluginRowHidden( message );
  case PluginMissedAttemptRole: return message.isPluginMissedAttempt() ? pluginMissedAttemptFields( message ) : QVariantMap();
  case PollRole:               return message.isPoll() && !message.isDeleted() ? pollFields( message ) : QVariantMap();
  case DefaultChatPreviewRole:
  {
    if( !message.isDefaultChatPreview() )
      return QVariantMap();
    return QVariantMap{ { QStringLiteral( "kind" ), DefaultChatPreview::kindName( message.defaultChatPreview().kind ) },
                        { QStringLiteral( "line" ), ChatMessagePreview::defaultChatPreviewText( message ) },
                        { QStringLiteral( "messageUuid" ), message.defaultChatPreview().messageUuid },
                        { QStringLiteral( "senderId" ), QVariant::fromValue( message.senderId() ) },
                        // A file's name and size, which the bubble shows beside the file's icon.
                        { QStringLiteral( "fileName" ), RemoteFileName::shownName( message.defaultChatPreview().fileName ) },
                        { QStringLiteral( "fileSize" ), static_cast<double>( message.defaultChatPreview().fileSize ) } };
  }
  case SentToEveryoneRole:     return message.isSentToEveryone();
  case CodeRole:               return message.isCode() && !message.isDeleted() ? codeFields( message ) : QVariantMap();
  case SystemLineRole:
  {
    if( !message.isSystemLine() )
      return QString();
    // Each piece escaped, each web address linked: a peer's name is its own text, never markup.
    const QString& text = message.text();
    QString styled;
    qsizetype from = 0;
    for( const ChatWebAddress& address : ChatWebAddress::find( text ) )
    {
      styled += QStringView( text ).sliced( from, address.start() - from ).toString().toHtmlEscaped();
      styled += QStringLiteral( "<a href=\"%1\">%2</a>" ).arg( address.url().toHtmlEscaped(), QStringView( text ).sliced( address.start(), address.length() ).toString().toHtmlEscaped() );
      from = address.end();
    }
    styled += QStringView( text ).sliced( from ).toString().toHtmlEscaped();
    return styled;
  }
  default:                     return QVariant();
  }
}

QHash<int, QByteArray> ChatMessageListModel::roleNames() const
{
  return {
    { TextRole, "text" },
    { TimestampRole, "timestamp" },
    { IsOwnMessageRole, "isOwnMessage" },
    { DeliveryStateRole, "deliveryState" },
    { SenderIdRole, "senderId" },
    { SenderDisplayNameRole, "senderDisplayName" },
    { SenderColorHexRole, "senderColorHex" },
    { SenderOriginRole, "senderOrigin" },
    { SenderFingerprintRole, "senderFingerprint" },
    { IsCallForHelpRole, "isCallForHelp" },
    { IsSenderTimeUncheckedRole, "isSenderTimeUnchecked" },
    { IsAutoResponseRole, "isAutoResponse" },
    { IsTemporaryRole, "isTemporary" },
    { MessageUuidRole, "messageUuid" },
    { HasAttachmentRole, "hasAttachment" },
    { AttachmentFileNameRole, "attachmentFileName" },
    { AttachmentFileSizeRole, "attachmentFileSize" },
    { AttachmentMimeTypeRole, "attachmentMimeType" },
    { AttachmentIsVoiceMessageRole, "attachmentIsVoiceMessage" },
    { AttachmentDurationMsRole, "attachmentDurationMs" },
    { AttachmentContentHashRole, "attachmentContentHash" },
    { TransferStateRole, "transferState" },
    { TransferHeldByNameRole, "transferHeldByName" },
    { TransferRejectReasonRole, "transferRejectReason" },
    { TransferRejectedByNameRole, "transferRejectedByName" },
    { TransferSaveFailedFolderRole, "transferSaveFailedFolder" },
    { TransferSourceChangedRole, "transferSourceChanged" },
    { SenderIsLegacyRole, "senderIsLegacy" },
    { TransferBytesTransferredRole, "transferBytesTransferred" },
    { TransferTotalBytesRole, "transferTotalBytes" },
    { LocalPathRole, "localPath" },
    { IsSelectedRole, "isSelected" },
    { IsReplyRole, "isReply" },
    { ReplyToMessageUuidRole, "replyToMessageUuid" },
    { ReplyToSenderNameRole, "replyToSenderName" },
    { ReplyToSenderColorRole, "replyToSenderColor" },
    { ReplyToTextExcerptRole, "replyToTextExcerpt" },
    { ReplyToAttachmentIconRole, "replyToAttachmentIcon" },
    { IsForwardedRole, "isForwarded" },
    { ForwardedFromDisplayNameRole, "forwardedFromDisplayName" },
    { IsImportantRole, "isImportant" },
    { IsPinnedRole, "isPinned" },
    { DayKeyRole, "dayKey" },
    { IsFirstMessageOfDayRole, "isFirstMessageOfDay" },
    { ReactionsRole, "reactions" },
    { OwnReactionRole, "ownReaction" },
    { AttachmentWaveformRole, "attachmentWaveform" },
    { SenderAvatarVersionRole, "senderAvatarVersion" },
    { IsVoicePlayedRole, "isVoicePlayed" },
    { InvitationRole, "invitation" },
    { InvitationAnswerLineRole, "invitationAnswerLine" },
    { SystemLineRole, "systemLine" },
    { PluginInvitationRole, "pluginInvitation" },
    { PluginInvitationAnswerLineRole, "pluginInvitationAnswerLine" },
    { PluginRowHiddenRole, "pluginRowHidden" },
    { DeliveredCountRole, "deliveredCount" },
    { ReplyToUnavailableRole, "replyToUnavailable" },
    { RichTextRole, "richText" },
    { MentionsMeRole, "mentionsMe" },
    { IsEditedRole, "isEdited" },
    { IsDeletedRole, "isDeleted" },
    { ReplyToDeletedRole, "replyToDeleted" },
    { PluginMissedAttemptRole, "pluginMissedAttempt" },
    { AttachmentThumbnailUrlRole, "attachmentThumbnailUrl" },
    { AttachmentOpenPathRole, "attachmentOpenPath" },
    { AttachmentInVaultRole, "attachmentInVault" },
    { AttachmentLastPathRole, "attachmentLastPath" },
    { AttachmentLastFolderRole, "attachmentLastFolder" },
    { IsCurrentSearchMatchRole, "isCurrentSearchMatch" },
    { PollRole, "poll" },
    { DefaultChatPreviewRole, "defaultChatPreview" },
    { SentToEveryoneRole, "sentToEveryone" },
    { CodeRole, "code" },
    { AttachmentReducedForBluetoothRole, "attachmentReducedForBluetooth" },
    { AlbumIdRole, "albumId" },
    { AlbumIndexRole, "albumIndex" },
    { AlbumSizeRole, "albumSize" },
    { AlbumItemsRole, "albumItems" },
    { AlbumDeliveryStateRole, "albumDeliveryState" },
    { AlbumTimestampRole, "albumTimestamp" },
    { AlbumHiddenRole, "albumHidden" },
    { AlbumReducedForBluetoothRole, "albumReducedForBluetooth" },
    { PresentationRole, "presentation" },
    { EmojiCountRole, "emojiCount" },
  };
}

void ChatMessageListModel::sendMessage( const QString& text, const QVariantList& mention_hints )
{
  QList<QUuid> hint_uuids;
  for( const QVariant& hint : mention_hints )
  {
    const User hinted = m_client.state().users().findUser( hint.value<VNumber>() );
    if( hinted.isValid() )
      hint_uuids.append( hinted.privateUuid() );
  }

  // **Editing sends no new message**: the composer's text replaces the
  // edited one's, judged by Core after its look-up (the row repaints when
  // chatMessageEdited() comes back). The draft is not touched: the
  // composer gets back what it held before the edit.
  if( isEditActive() )
  {
    if( text.trimmed().isEmpty() )
    {
      emit sendFinished( QStringLiteral( "edit" ), QStringLiteral( "refused" ) );
      return;
    }
    m_client.editChatMessage( m_editingMessageUuid, text, hint_uuids );
    cancelEdit();
    emit sendFinished( QStringLiteral( "edit" ), QString() );
    return;
  }

  if( !beginSend() )
    return;
  const VNumber chat_id = m_chatId;
  m_client.sendChatMessage( chat_id, text, m_replyToMessageUuid, m_replyToSenderId, m_replyToTextExcerpt, m_replyToAttachment, hint_uuids, this,
    [ this, chat_id ]( std::optional<DefaultChatRefusal> refusal )
  {
    if( !refusal )
    {
      m_client.setChatDraft( chat_id, QString(), QUuid() ); // the chat's own, whichever is open now
      if( chat_id == m_chatId )
      {
        m_composerText.clear();
        m_draftReplyToUuid = QUuid();
        if( isReplyActive() )
          cancelReply();
      }
    }
    finishSend( chat_id, QStringLiteral( "message" ), refusalWord( refusal ) );
  } );
}

bool ChatMessageListModel::beginSend()
{
  if( m_sendPending )
    return false; // the composers wait on sendPending: a second press before the answer sends nothing
  m_sendPending = true;
  emit sendPendingChanged();
  return true;
}

void ChatMessageListModel::finishSend( VNumber chat_id, const QString& what, const QString& refusal )
{
  m_sendPending = false;
  emit sendPendingChanged();
  if( chat_id == m_chatId )
    emit sendFinished( what, refusal );
}

void ChatMessageListModel::sendPoll( const QString& question, const QStringList& answers, bool multiple_answers )
{
  if( !beginSend() )
    return;
  const VNumber chat_id = m_chatId;
  m_client.sendPoll( chat_id, question, answers, multiple_answers, this, [ this, chat_id ]( std::optional<SmartPollRules::Refusal> refusal )
  {
    finishSend( chat_id, QStringLiteral( "poll" ), refusal ? SmartPollRules::refusalWord( *refusal ) : QString() );
  } );
}

void ChatMessageListModel::togglePollAnswer( const QUuid& message_uuid, int answer_index )
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 || answer_index < 0 || answer_index > 255 || !m_messages.at( row ).isPoll() )
    return;

  // Judged on Core's own vote, never on this row's: a second tap before
  // the first comes back builds on it.
  m_client.togglePollAnswer( message_uuid, static_cast<quint8>( answer_index ) );
}

bool ChatMessageListModel::canClosePoll( const QUuid& message_uuid ) const
{
  const int row = rowForMessageId( message_uuid );
  return row >= 0 && SmartPollRules::closeRefusal( m_messages.at( row ) ) == SmartPollRules::Refusal::None;
}

void ChatMessageListModel::closePoll( const QUuid& message_uuid )
{
  if( canClosePoll( message_uuid ) )
    m_client.closePoll( message_uuid );
}

QVariantList ChatMessageListModel::pollVotes( const QUuid& message_uuid ) const
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 || !m_messages.at( row ).isPoll() )
    return {};

  const ChatPoll poll = SmartPollRules::countedPoll( m_messages.at( row ), CoreStateChatFactsSource( m_client.state() ) );
  const QList<int> counts = poll.counts();
  QVariantList answers;
  for( int i = 0; i < poll.answers().size(); ++i )
  {
    QVariantList voters;
    for( VNumber voter_id : poll.votersOf( i ) )
      voters.append( pollShownVoterFields( poll, voter_id ) );
    answers.append( QVariantMap{ { QStringLiteral( "text" ), poll.answers().at( i ) },
                                 { QStringLiteral( "count" ), counts.value( i ) },
                                 { QStringLiteral( "voters" ), voters } } );
  }
  return answers;
}

QVariantMap ChatMessageListModel::pollNotVoted( const QUuid& message_uuid ) const
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 || !m_messages.at( row ).isPoll() )
    return {};

  const ChatMessage& message = m_messages.at( row );
  const ChatPoll& poll = message.poll();
  QList<QVariantMap> not_voted;
  if( !poll.isClosed() )
  {
    for( VNumber user_id : SmartPollRules::electorateOf( message, CoreStateChatFactsSource( m_client.state() ) ) )
    {
      if( !poll.vote( user_id ).hasAnswers() )
        not_voted.append( pollVoterFields( user_id ) );
    }
  }
  else
  {
    for( const ChatPollElector& absentee : poll.absentees() )
      not_voted.append( pollRecordFields( ID_INVALID, absentee.uuid, absentee.name ) ); // as they were at the closing
  }
  // The local user first, then by name: two openings list them in the same order.
  std::ranges::sort( not_voted, []( const QVariantMap& a, const QVariantMap& b )
  {
    const bool a_own = a.value( QStringLiteral( "isOwn" ) ).toBool();
    if( a_own != b.value( QStringLiteral( "isOwn" ) ).toBool() )
      return a_own;
    return QString::localeAwareCompare( a.value( QStringLiteral( "name" ) ).toString(), b.value( QStringLiteral( "name" ) ).toString() ) < 0;
  } );

  QVariantList voters;
  for( const QVariantMap& voter : std::as_const( not_voted ) )
    voters.append( voter );
  return QVariantMap{ { QStringLiteral( "closed" ), poll.isClosed() },
                      { QStringLiteral( "known" ), !poll.isClosed() || poll.recordKnown() },
                      { QStringLiteral( "voters" ), voters } };
}

void ChatMessageListModel::sendPresetMessage( VNumber preset_id )
{
  if( !beginSend() )
    return;
  const VNumber chat_id = m_chatId;
  m_client.sendPresetMessage( chat_id, preset_id, this, [ this, chat_id ]( std::optional<DefaultChatRefusal> refusal )
  {
    finishSend( chat_id, QStringLiteral( "preset" ), refusalWord( refusal ) );
  } );
}

QString ChatMessageListModel::refusalWord( std::optional<DefaultChatRefusal> refusal )
{
  if( !refusal )
    return QString();
  switch( *refusal )
  {
  case DefaultChatRefusal::NobodyOnline:  return QStringLiteral( "nobodyOnline" );
  case DefaultChatRefusal::TooLong:       return QStringLiteral( "tooLong" );
  case DefaultChatRefusal::TooFast:       return QStringLiteral( "tooFast" );
  case DefaultChatRefusal::TooManyPeople: return QStringLiteral( "tooManyPeople" );
  case DefaultChatRefusal::TextOnly:      return QStringLiteral( "textOnly" );
  case DefaultChatRefusal::ReceiveOnly:   return QStringLiteral( "receiveOnly" );
  case DefaultChatRefusal::None:          break;
  }
  return QStringLiteral( "refused" );
}

QVariantList ChatMessageListModel::mentionCandidates( const QString& query ) const
{
  const Group group = m_client.state().users().findGroup( m_chatId );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
    return {};

  // A name matches when it, or one of its words, starts with what was typed.
  const auto matches = [ &query ]( const QString& name )
  {
    if( name.startsWith( query, Qt::CaseInsensitive ) )
      return true;
    for( qsizetype space = name.indexOf( QLatin1Char( ' ' ) ); space >= 0; space = name.indexOf( QLatin1Char( ' ' ), space + 1 ) )
    {
      if( QStringView( name ).mid( space + 1 ).startsWith( query, Qt::CaseInsensitive ) )
        return true;
    }
    return false;
  };

  QVariantList candidates;
  const QString everyone_word = ChatMentionScanner::everyoneWord();
  //: What an Italian types after "@" to find the mention of the whole group ("tutti"): only matched while typing; the message always says "@all".
  const QString everyone_translated = tr( "all", "the mention of everyone in a group" );
  if( everyone_word.startsWith( query, Qt::CaseInsensitive ) || everyone_translated.startsWith( query, Qt::CaseInsensitive ) )
    candidates.append( QVariantMap{ { QStringLiteral( "userId" ), QVariant::fromValue( ID_INVALID ) }, { QStringLiteral( "name" ), everyone_word },
                                    { QStringLiteral( "isEveryone" ), true } } );

  QList<std::pair<QString, VNumber>> members;
  for( const VNumber member_id : group.usersId() )
  {
    if( member_id == ID_LOCAL_USER )
      continue;
    const QString name = m_client.state().users().findUser( member_id ).profile().displayName();
    if( !name.isEmpty() && matches( name ) )
      members.append( { name, member_id } );
  }
  std::ranges::sort( members, []( const auto& one, const auto& other ) { return QString::localeAwareCompare( one.first, other.first ) < 0; } );
  for( const auto& [ name, member_id ] : std::as_const( members ) )
    candidates.append( QVariantMap{ { QStringLiteral( "userId" ), QVariant::fromValue( member_id ) }, { QStringLiteral( "name" ), name },
                                    { QStringLiteral( "isEveryone" ), false } } );
  return candidates;
}

QString ChatMessageListModel::draftText() const
{
  return m_client.chatDraft( m_chatId ).text;
}

void ChatMessageListModel::saveDraft( VNumber chat_id, const QString& text )
{
  if( chat_id != m_chatId )
  {
    m_client.setChatDraftText( chat_id, text ); // its reply as Core holds it
    return;
  }

  m_composerText = text;
  m_client.setChatDraft( chat_id, text, isReplyActive() ? m_replyToMessageUuid : m_draftReplyToUuid );
}

void ChatMessageListModel::flushDraft( VNumber chat_id )
{
  m_client.flushChatDraft( chat_id );
}

void ChatMessageListModel::saveDraftReplyChange()
{
  if( !m_composerText.trimmed().isEmpty() )
    m_client.setChatDraft( m_chatId, m_composerText, m_replyToMessageUuid );
}

void ChatMessageListModel::markMessagesReadBetween( int newest_visible_index, int oldest_visible_index )
{
  if( oldest_visible_index < 0 || m_messages.isEmpty() )
    return;

  const int last_row = std::min( oldest_visible_index, static_cast<int>( m_messages.size() ) - 1 );
  for( int row = std::max( newest_visible_index, 0 ); row <= last_row; ++row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( message.senderId() == ID_LOCAL_USER )
      continue; // our own message -- nothing of ours to mark Read here

    if( message.recipientState( ID_LOCAL_USER ) == ReceiptState::Read )
      continue; // already Read -- a bubble scrolling back into view

    m_client.markMessageRead( m_chatId, message.messageUuid() );
  }
}

void ChatMessageListModel::noteRowsPassed( int newest_visible_index, int oldest_visible_index )
{
  if( newest_visible_index < 0 || oldest_visible_index < newest_visible_index || oldest_visible_index >= m_messages.size() )
    return;

  int newest_row = newest_visible_index;
  int oldest_row = oldest_visible_index;
  const int last_newest_row = m_passedNewestUuid.isNull() ? -1 : rowForMessageId( m_passedNewestUuid );
  const int last_oldest_row = m_passedOldestUuid.isNull() ? -1 : rowForMessageId( m_passedOldestUuid );
  if( last_newest_row >= 0 && last_oldest_row >= 0 )
  {
    newest_row = std::min( newest_row, last_newest_row );
    oldest_row = std::max( oldest_row, last_oldest_row );
  }
  m_passedNewestUuid = m_messages.at( newest_visible_index ).messageUuid();
  m_passedOldestUuid = m_messages.at( oldest_visible_index ).messageUuid();

  for( int row = newest_row; row <= oldest_row; ++row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( message.senderId() != ID_LOCAL_USER && message.recipientState( ID_LOCAL_USER ) != ReceiptState::Read )
      m_passedUuids.insert( message.messageUuid() );
  }
}

void ChatMessageListModel::endPassing()
{
  m_passedNewestUuid = QUuid();
  m_passedOldestUuid = QUuid();
}

void ChatMessageListModel::markPassedMessagesRead()
{
  const QSet<QUuid> passed_uuids = std::exchange( m_passedUuids, QSet<QUuid>() );
  if( passed_uuids.isEmpty() )
    return;

  for( const ChatMessage& message : std::as_const( m_messages ) )
  {
    if( passed_uuids.contains( message.messageUuid() ) && message.recipientState( ID_LOCAL_USER ) != ReceiptState::Read )
      m_client.markMessageRead( m_chatId, message.messageUuid() );
  }
}

void ChatMessageListModel::forgetPassedMessages()
{
  m_passedUuids.clear();
  endPassing();
}

void ChatMessageListModel::markAllRead()
{
  m_client.markChatRead( m_chatId );
}

QVariantMap ChatMessageListModel::waitingLine() const
{
  return m_waitingLine;
}

void ChatMessageListModel::refreshWaitingLine()
{
  if( m_chatId == ID_INVALID )
  {
    applyWaitingLine( ID_INVALID, WaitingMessages() );
    return;
  }
  const VNumber chat_id = m_chatId;
  m_client.askWaitingMessagesIn( chat_id, this, [ this, chat_id ]( const WaitingMessages& waiting ) { applyWaitingLine( chat_id, waiting ); } );
}

void ChatMessageListModel::applyWaitingLine( VNumber chat_id, const WaitingMessages& waiting )
{
  if( chat_id != m_chatId )
    return; // asked for a chat no longer open: the open one's answer follows
  QVariantMap line_map;
  if( m_chatId != ID_INVALID )
  {
    const WaitingLine line = SmartWaitingLine::summarize( waiting );
    if( line.isShown() )
    {
      QStringList names;
      for( VNumber user_id : line.namedIds )
        names.append( UserListModel::displayNameOf( m_client.state().users().findUser( user_id ) ) );
      const QString reason = line.reason == WaitingReason::NetworkDown ? QStringLiteral( "networkDown" )
                           : line.reason == WaitingReason::KeyChangeUnconfirmed ? QStringLiteral( "keyChangeUnconfirmed" )
                           : line.reason == WaitingReason::OutOfSight ? QStringLiteral( "outOfSight" ) : QStringLiteral( "offline" );
      line_map = { { QStringLiteral( "count" ), line.messageCount }, { QStringLiteral( "reason" ), reason },
                   { QStringLiteral( "names" ), names }, { QStringLiteral( "others" ), line.othersCount },
                   { QStringLiteral( "offlineSince" ), line.offlineSince } };
    }
  }
  if( line_map == m_waitingLine )
    return;
  m_waitingLine = line_map;
  emit waitingLineChanged();
}

void ChatMessageListModel::sendMessageAgain( const QUuid& message_uuid )
{
  m_client.sendChatMessageAgain( message_uuid );
}

QStringList ChatMessageListModel::notDeliveredNames( const QUuid& message_uuid ) const
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return {};

  QStringList names;
  const ChatMessage& message = m_messages.at( row );
  for( VNumber recipient_id : message.recipients() )
  {
    if( recipient_id != ID_LOCAL_USER && message.recipientState( recipient_id ) == ReceiptState::Failed )
      names.append( UserListModel::displayNameOf( m_client.state().users().findUser( recipient_id ) ) );
  }
  std::sort( names.begin(), names.end(), []( const QString& a, const QString& b ) { return a.localeAwareCompare( b ) < 0; } );
  return names;
}

QVariantMap ChatMessageListModel::messageInfo( const QUuid& message_uuid ) const
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return {};

  const ChatMessage& message = m_messages.at( row );

  QVariantList recipients;
  for( VNumber recipient_id : message.recipients() )
  {
    // A received message's own recipients() only ever holds ID_LOCAL_USER
    // (see CoreChat.cpp's addRecipient( ID_LOCAL_USER ) on receipt) -- that
    // is this installation's own read/delivery bookkeeping for the
    // message, not a real "recipient" a reader would expect to see listed
    // here (this screen is about who *else* got the message).
    if( recipient_id == ID_LOCAL_USER )
      continue;

    const RecipientInfo info = message.recipientInfo( recipient_id );

    recipients.append( QVariantMap{
      { QStringLiteral( "recipientId" ), QVariant::fromValue( recipient_id ) },
      { QStringLiteral( "displayName" ), m_client.state().users().findUser( recipient_id ).profile().displayName() },
      { QStringLiteral( "colorHex" ), m_client.state().users().findUser( recipient_id ).profile().color() },
      { QStringLiteral( "state" ), static_cast<int>( info.state ) },
      { QStringLiteral( "deliveryTimestamp" ), info.deliveryTimestamp },
      { QStringLiteral( "readTimestamp" ), info.readTimestamp },
    } );
  }

  std::sort( recipients.begin(), recipients.end(), []( const QVariant& a, const QVariant& b )
  {
    return a.toMap().value( QStringLiteral( "displayName" ) ).toString().localeAwareCompare(
      b.toMap().value( QStringLiteral( "displayName" ) ).toString() ) < 0;
  } );

  // Who reacted with what, newest first -- the local user's own entry
  // resolves through localUser(), a peer's through findUser(), same
  // split senderDisplayName below uses.
  QVariantList reactions;
  const QHash<VNumber, ChatMessageReaction>& reaction_by_reactor = message.reactions();
  for( auto it = reaction_by_reactor.cbegin(); it != reaction_by_reactor.cend(); ++it )
  {
    const User reactor = it.key() == ID_LOCAL_USER ? m_client.state().users().localUser() : m_client.state().users().findUser( it.key() );
    reactions.append( QVariantMap{
      { QStringLiteral( "reactorId" ), QVariant::fromValue( it.key() ) },
      { QStringLiteral( "isOwn" ), it.key() == ID_LOCAL_USER },
      { QStringLiteral( "displayName" ), reactor.profile().displayName() },
      { QStringLiteral( "colorHex" ), reactor.profile().color() },
      { QStringLiteral( "emoji" ), it.value().emoji },
      { QStringLiteral( "timestamp" ), it.value().timestamp },
    } );
  }
  std::sort( reactions.begin(), reactions.end(), []( const QVariant& a, const QVariant& b )
  {
    return a.toMap().value( QStringLiteral( "timestamp" ) ).toDateTime() > b.toMap().value( QStringLiteral( "timestamp" ) ).toDateTime();
  } );

  return {
    { QStringLiteral( "messageUuid" ), message.messageUuid() },
    { QStringLiteral( "text" ), message.text() },
    { QStringLiteral( "isCode" ), message.isCode() },
    { QStringLiteral( "createdTimestamp" ), message.timestamp() },
    { QStringLiteral( "editedTimestamp" ), message.isEdited() ? message.changeShownAt() : QDateTime() },   // information only: the Info screen's "Edited"
    { QStringLiteral( "deletedTimestamp" ), message.isDeleted() ? message.changeShownAt() : QDateTime() }, // and its "Deleted"
    { QStringLiteral( "isOwnMessage" ), message.senderId() == ID_LOCAL_USER },
    { QStringLiteral( "senderDisplayName" ), ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), message ) },
    { QStringLiteral( "senderColorHex" ), m_client.state().users().findUser( message.senderId() ).profile().color() },
    { QStringLiteral( "hasAttachment" ), message.hasAttachment() },
    { QStringLiteral( "attachmentFileName" ), RemoteFileName::shownName( message.attachment().fileName ) },
    { QStringLiteral( "recipients" ), recipients },
    { QStringLiteral( "recipientCount" ), recipients.size() },
    { QStringLiteral( "deliveredCount" ), deliveredCountOf( message ) },
    { QStringLiteral( "isDefaultChat" ), message.groupId() == ID_DEFAULT_CHAT },
    { QStringLiteral( "reactions" ), reactions },
  };
}

void ChatMessageListModel::enterSelectionMode( const QUuid& message_uuid )
{
  // Selection and reply are mutually exclusive -- send_row itself hides
  // while selectionActive() is true (ConversationScreen.qml), leaving the
  // reply banner nowhere sensible to render; cancelReply() is a silent
  // no-op if there was nothing to cancel. An edit too.
  cancelReply();
  cancelEdit();

  if( m_selectedMessageUuids.contains( message_uuid ) || !isSelectable( message_uuid ) )
    return; // already selected, or nothing to select -- nothing to seed

  m_selectedMessageUuids.insert( message_uuid );
  notifySelectionRowChanged( message_uuid );
  emit selectionChanged();
}

bool ChatMessageListModel::isSelectable( const QUuid& message_uuid ) const
{
  // A missed attempt is BeeBEEP's own record: nothing to forward, quote or pick for deletion with others.
  const int row = indexOfMessage( message_uuid );
  return row < 0 || !m_messages.at( row ).isPluginMissedAttempt();
}

void ChatMessageListModel::toggleMessageSelected( const QUuid& message_uuid )
{
  if( !m_selectedMessageUuids.remove( message_uuid ) )
  {
    if( !isSelectable( message_uuid ) )
      return;
    m_selectedMessageUuids.insert( message_uuid );
  }

  notifySelectionRowChanged( message_uuid );
  emit selectionChanged();
}

void ChatMessageListModel::clearSelection()
{
  if( m_selectedMessageUuids.isEmpty() )
    return;

  const QSet<QUuid> previously_selected = m_selectedMessageUuids;
  m_selectedMessageUuids.clear();

  for( const QUuid& message_uuid : previously_selected )
    notifySelectionRowChanged( message_uuid );

  emit selectionChanged();
}

QStringList ChatMessageListModel::selectedMessageTexts() const
{
  QStringList texts;
  for( int row = m_messages.size() - 1; row >= 0; --row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( m_selectedMessageUuids.contains( message.messageUuid() ) && !message.text().isEmpty() )
      texts.append( copyTextOf( message.messageUuid() ) );
  }
  return texts;
}

QString ChatMessageListModel::copyTextOf( const QUuid& message_uuid ) const
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return QString();
  const ChatMessage& message = m_messages.at( row );
  const ChatPoll& poll = message.poll();
  if( !message.isPoll() || message.isDeleted() || !poll.isClosed() || !poll.recordKnown() )
    return message.text();

  QStringList lines{ QStringLiteral( "%1 %2 (%3)" ).arg( ChatPoll::sign(), message.text(), tr( "Final results" ) ) };
  const QList<int> counts = poll.counts();
  for( int i = 0; i < poll.answers().size(); ++i )
  {
    QStringList names;
    for( VNumber voter_id : poll.votersOf( i ) )
      names.append( poll.vote( voter_id ).name );
    names.removeAll( QString() );
    QString line = QStringLiteral( "%1. %2 (%3)" ).arg( i + 1 ).arg( poll.answers().at( i ) ).arg( counts.value( i ) );
    if( !names.isEmpty() )
      line += QStringLiteral( ": " ) + names.join( QStringLiteral( ", " ) );
    lines.append( line );
  }
  QStringList absentees;
  for( const ChatPollElector& absentee : poll.absentees() )
    absentees.append( absentee.name );
  if( !absentees.isEmpty() )
    lines.append( tr( "Did not vote" ) + QStringLiteral( ": " ) + absentees.join( QStringLiteral( ", " ) ) );
  return lines.join( QLatin1Char( '\n' ) );
}

QString ChatMessageListModel::replyPreviewSenderName() const
{
  if( !isReplyActive() )
    return QString();

  return m_client.state().users().findUser( m_replyToSenderId ).profile().displayName();
}

QString ChatMessageListModel::replyPreviewSenderColor() const
{
  if( !isReplyActive() )
    return QString();

  return m_client.state().users().findUser( m_replyToSenderId ).profile().color();
}

void ChatMessageListModel::startReply( const QUuid& message_uuid )
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return; // not currently loaded -- nothing to quote, see this method's own doc comment

  // A missed attempt quotes nothing: its sender wrote no words, and one written here was never sent at all.
  if( m_messages.at( row ).isPluginMissedAttempt() )
    return;

  clearSelection(); // mutually exclusive with selection -- see enterSelectionMode()'s own comment
  cancelEdit();     // and with an edit

  const ChatMessage& message = m_messages.at( row );
  m_replyToMessageUuid = message.messageUuid();
  m_replyToSenderId = message.senderId();
  // A poll's quote and a code's read as one, as their previews do.
  m_replyToTextExcerpt = truncatedExcerpt( message.isPoll() ? ChatMessagePreview::pollText( message.text() )
                                           : message.isCode() ? ChatMessagePreview::codeText( message.text() ) : message.text() );
  m_replyToAttachment = ChatMessageAttachment();
  if( message.hasAttachment() )
  {
    m_replyToAttachment.fileName = message.attachment().fileName;
    m_replyToAttachment.isVoiceMessage = message.attachment().isVoiceMessage;
    m_replyToAttachment.durationMs = message.attachment().durationMs;
  }
  m_draftReplyToUuid = QUuid();
  saveDraftReplyChange();
  emit replyChanged();
}

void ChatMessageListModel::cancelReply()
{
  if( !isReplyActive() )
    return;

  m_replyToMessageUuid = QUuid();
  m_replyToSenderId = ID_INVALID;
  m_replyToTextExcerpt.clear();
  m_replyToAttachment = ChatMessageAttachment();
  saveDraftReplyChange();
  emit replyChanged();
}

QVariant ChatMessageListModel::composerState() const
{
  return QVariant::fromValue( ComposerState{ m_replyToMessageUuid, m_replyToSenderId, m_replyToTextExcerpt, m_replyToAttachment, m_editingMessageUuid, m_editingOriginalText } );
}

void ChatMessageListModel::takeComposerState( const QVariant& composer_state )
{
  if( composer_state.metaType() != QMetaType::fromType<ComposerState>() )
    return;

  const ComposerState state = composer_state.value<ComposerState>();
  clearSelection(); // mutually exclusive, as when either starts
  m_draftReplyToUuid = QUuid(); // the reply in hand, or none: the draft's would come back with the history and end an edit
  m_replyToMessageUuid = state.replyToMessageUuid;
  m_replyToSenderId = state.replyToSenderId;
  m_replyToTextExcerpt = state.replyToTextExcerpt;
  m_replyToAttachment = state.replyToAttachment;
  m_editingMessageUuid = state.editingMessageUuid;
  m_editingOriginalText = state.editingOriginalText;
  emit replyChanged();
  emit editChanged();
}

bool ChatMessageListModel::canEditMessage( const QUuid& message_uuid ) const
{
  const int row = rowForMessageId( message_uuid );
  return row >= 0 && changeRefusal( m_messages.at( row ), false ) == SmartMessageChange::Refusal::None;
}

bool ChatMessageListModel::canDeleteMessageForEveryone( const QUuid& message_uuid ) const
{
  const int row = rowForMessageId( message_uuid );
  return row >= 0 && changeRefusal( m_messages.at( row ), true ) == SmartMessageChange::Refusal::None;
}

SmartMessageChange::Refusal ChatMessageListModel::changeRefusal( const ChatMessage& message, bool is_delete ) const
{
  // Core's own rule, on the row as this model keeps it (its receipts follow
  // Core's signals) and Core's clock as published, run on now: the menu
  // offers what Core would take, and Core judges again when it is asked.
  const CoreStateChats& chats = m_client.state().chats();
  const QDateTime now = m_client.state().app().clockNow().toUTC();
  const bool may_have_arrived = SmartMessageChange::mayHaveArrived( message, chats.copiesLeftBeforeStart( message.messageUuid() ) );
  return is_delete ? SmartMessageChange::deleteRefusal( message, now, chats.messageChangeConfig(), may_have_arrived )
                   : SmartMessageChange::editRefusal( message, now, chats.messageChangeConfig(), may_have_arrived );
}

QString ChatMessageListModel::startEdit( const QUuid& message_uuid )
{
  if( !canEditMessage( message_uuid ) )
    return QString();

  clearSelection(); // mutually exclusive, as a reply is
  cancelReply();
  const ChatMessage& message = m_messages.at( rowForMessageId( message_uuid ) );
  m_editingMessageUuid = message_uuid;
  m_editingOriginalText = message.text();
  emit editChanged();
  return message.text();
}

void ChatMessageListModel::cancelEdit()
{
  if( !isEditActive() )
    return;

  m_editingMessageUuid = QUuid();
  m_editingOriginalText.clear();
  emit editChanged();
}

QString ChatMessageListModel::editPreviewText() const
{
  return truncatedExcerpt( m_editingOriginalText );
}

void ChatMessageListModel::deleteMessageForEveryone( const QUuid& message_uuid )
{
  if( message_uuid == m_editingMessageUuid )
    cancelEdit();
  m_client.deleteChatMessageForEveryone( message_uuid );
}

bool ChatMessageListModel::canDeleteSelectedMessagesForEveryone() const
{
  if( m_selectedMessageUuids.isEmpty() )
    return false;
  return std::ranges::all_of( m_selectedMessageUuids, [ this ]( const QUuid& message_uuid ) { return canDeleteMessageForEveryone( message_uuid ); } );
}

void ChatMessageListModel::deleteSelectedMessagesForEveryone()
{
  const QList<QUuid> message_uuids( m_selectedMessageUuids.cbegin(), m_selectedMessageUuids.cend() );
  clearSelection();
  for( const QUuid& message_uuid : message_uuids )
    deleteMessageForEveryone( message_uuid );
}

QString ChatMessageListModel::replyPreviewText() const
{
  return m_replyToTextExcerpt.isEmpty() ? ChatMessagePreview::quotedAttachmentText( m_replyToAttachment ) : m_replyToTextExcerpt;
}

QString ChatMessageListModel::replyPreviewIconName() const
{
  return m_replyToTextExcerpt.isEmpty() ? ChatMessagePreview::quotedAttachmentIconName( m_replyToAttachment ) : QString();
}

QString ChatMessageListModel::replyToSenderName( const ChatMessage& message ) const
{
  // A quoted stranger over Bluetooth has no user: the quoted row, while it is loaded, holds the name.
  if( message.replyToSenderId() == ID_PUBLIC_SENDER )
  {
    const int quoted_row = indexOfMessage( message.replyToMessageUuid() );
    if( quoted_row >= 0 )
      return ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), m_messages.at( quoted_row ) );
  }
  const VNumber quoted_id = quotedSenderId( message.replyToSenderId(), message.replyToSenderUuid() );
  if( quoted_id == ID_INVALID && !message.replyToSenderUuid().isNull() )
    return TextRules::fallbackName( message.replyToSenderUuid() ); // what a row made for the uuid would have shown
  return ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), quoted_id );
}

VNumber ChatMessageListModel::quotedSenderId( VNumber sender_id, const QUuid& sender_uuid ) const
{
  if( sender_id != ID_INVALID || sender_uuid.isNull() )
    return sender_id;
  const User holder = m_client.state().users().findUserByUuid( sender_uuid );
  return holder.isValid() ? holder.id() : ID_INVALID;
}

QString ChatMessageListModel::publicSenderFingerprintShown( const ChatMessage& message ) const
{
  if( !message.hasPublicSender() )
    return QString();
  const ChatMessagePublicSender& sender = message.publicSender();
  bool misleads = sender.name.trimmed().isEmpty();
  for( auto it = m_client.state().users().remoteUsers().begin(); !misleads && it != m_client.state().users().remoteUsers().end(); ++it )
    misleads = it.value().profile().displayName().compare( sender.name, Qt::CaseInsensitive ) == 0;
  return misleads ? sender.shortFingerprint() : QString();
}

int ChatMessageListModel::indexOfMessage( const QUuid& message_uuid ) const
{
  return rowForMessageId( message_uuid );
}

QString ChatMessageListModel::dayKeyForRow( int row ) const
{
  if( row < 0 || row >= m_messages.size() )
    return QString();

  return localDayOf( m_messages.at( row ).timestamp() ).toString( Qt::ISODate );
}

QVariantList ChatMessageListModel::selectedMessagesForForward() const
{
  QVariantList messages;
  for( int row = m_messages.size() - 1; row >= 0; --row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( !m_selectedMessageUuids.contains( message.messageUuid() ) )
      continue;
    // A missed attempt is no one's words to pass on -- one written here was never even its sender's.
    if( message.isPluginMissedAttempt() )
      continue;

    messages.append( forwardEntryOf( message ) );
  }
  return messages;
}

QVariantMap ChatMessageListModel::forwardEntryFor( const QUuid& message_uuid ) const
{
  const int row = indexOfMessage( message_uuid );
  return row < 0 ? QVariantMap() : forwardEntryOf( m_messages.at( row ) );
}

QVariantMap ChatMessageListModel::forwardEntryOf( const ChatMessage& message ) const
{
  QVariantMap entry{
    { QStringLiteral( "text" ), message.text() },
    { QStringLiteral( "senderId" ), QVariant::fromValue( message.senderId() ) },
    { QStringLiteral( "senderName" ), ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), message ) },
    { QStringLiteral( "textKind" ), ChatTextFormat::kindName( message.textFormat().kind ) },
    { QStringLiteral( "language" ), message.textFormat().language },
  };
  if( message.hasAttachment() )
  {
    entry.insert( QStringLiteral( "attachmentMessageUuid" ), message.messageUuid() );
    entry.insert( QStringLiteral( "isVoiceMessage" ), message.attachment().isVoiceMessage );
  }
  return entry;
}

void ChatMessageListModel::toggleMessageImportant( const QUuid& message_uuid )
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return;

  ChatMessage message = m_messages.at( row );
  message.setImportant( !message.isImportant() );
  m_messages[ row ] = message;

  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, { IsImportantRole } );

  m_client.setMessageStarred( m_chatId, message_uuid, message.isImportant() );
}

void ChatMessageListModel::markVoicePlayed( const QUuid& message_uuid )
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return;

  ChatMessage message = m_messages.at( row );
  if( !message.attachment().isVoiceMessage || message.senderId() == ID_LOCAL_USER || message.isVoicePlayed() )
    return;

  message.setVoicePlayed( true );
  m_messages[ row ] = message;

  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, { IsVoicePlayedRole } );

  m_client.markVoicePlayed( m_chatId, message_uuid );
}

int ChatMessageListModel::indexOfOldestUnreadMention() const
{
  for( int row = m_messages.size() - 1; row >= 0; --row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( message.mentionsMe() && message.recipientState( ID_LOCAL_USER ) != ReceiptState::Read )
      return row;
  }
  return -1;
}

void ChatMessageListModel::setMentionColor( const QColor& color )
{
  if( m_mentionColor == color )
    return;
  m_mentionColor = color;
  if( !m_messages.isEmpty() )
    emit dataChanged( index( 0 ), index( m_messages.size() - 1 ), { RichTextRole } );
  emit mentionColorsChanged();
}

void ChatMessageListModel::setMentionMeBackgroundColor( const QColor& color )
{
  if( m_mentionMeBackgroundColor == color )
    return;
  m_mentionMeBackgroundColor = color;
  if( !m_messages.isEmpty() )
    emit dataChanged( index( 0 ), index( m_messages.size() - 1 ), { RichTextRole } );
  emit mentionColorsChanged();
}

void ChatMessageListModel::setLinkColor( const QColor& color )
{
  if( m_linkColor == color )
    return;
  m_linkColor = color;
  if( !m_messages.isEmpty() )
    emit dataChanged( index( 0 ), index( m_messages.size() - 1 ), { RichTextRole } );
  emit linkColorChanged();
}

void ChatMessageListModel::setEmojiCatalog( const EmojiCatalog* catalog )
{
  if( mp_emojiCatalog == catalog )
    return;
  mp_emojiCatalog = catalog;
  if( !m_messages.isEmpty() )
    emit dataChanged( index( 0 ), index( m_messages.size() - 1 ), { PresentationRole, EmojiCountRole } );
}

void ChatMessageListModel::setLargeEmoji( bool large )
{
  if( m_largeEmoji == large )
    return;
  m_largeEmoji = large;
  if( !m_messages.isEmpty() )
    emit dataChanged( index( 0 ), index( m_messages.size() - 1 ), { PresentationRole, EmojiCountRole } );
}

int ChatMessageListModel::largeEmojiCount( const ChatMessage& message ) const
{
  if( !m_largeEmoji || !mp_emojiCatalog )
    return 0;
  if( message.isSystemLine() || message.isDeleted() || message.isEdited() || message.isReply() || message.hasAttachment() || !message.mentions().isEmpty()
      || message.isPoll() || message.isCode() || message.isInvitation() || message.isInvitationAnswer() || message.isPluginInvitation()
      || message.isPluginInvitationAnswer() || message.isPluginMissedAttempt() || message.isDefaultChatPreview() )
    return 0;
  return EmojiOnlyText::count( message.text(), *mp_emojiCatalog );
}

QString ChatMessageListModel::richText( const ChatMessage& message ) const
{
  const QString& text = message.text();
  const QList<ChatTextSearch::Range> found = m_searchMatchSet.contains( message.messageUuid() ) ? m_search.ranges( text ) : QList<ChatTextSearch::Range>();
  const QList<ChatWebAddress> addresses = ChatWebAddress::find( text );
  if( message.mentions().isEmpty() && found.isEmpty() && addresses.isEmpty() )
    return QString();

  // The mentions drawn, in order: one range per start (one "@Luca" calling two people is drawn once).
  struct MentionSpan
  {
    qsizetype start;
    qsizetype end;
    bool callsMe;
  };
  QList<ChatMention> mentions = message.mentions();
  std::ranges::sort( mentions, []( const ChatMention& one, const ChatMention& other ) { return one.start < other.start; } );
  const QUuid local_uuid = m_client.state().users().localUser().privateUuid();
  const bool received = message.senderId() != ID_LOCAL_USER;
  QList<MentionSpan> spans;
  for( const ChatMention& mention : std::as_const( mentions ) )
  {
    if( !mention.fitsText( text ) || ( !spans.isEmpty() && mention.start < spans.last().end ) )
      continue;
    spans.append( { mention.start, mention.start + mention.length, received && ( mention.isEveryone() || mention.userUuid == local_uuid ) } );
  }

  // Cut wherever a mention or a found word starts or ends; each piece takes the style of what covers it.
  QList<qsizetype> cuts{ 0, text.size() };
  for( const MentionSpan& span : std::as_const( spans ) )
    cuts << span.start << span.end;
  for( const ChatTextSearch::Range& range : found )
    cuts << range.first << range.first + range.second;
  for( const ChatWebAddress& address : addresses )
    cuts << address.start() << address.end();
  std::ranges::sort( cuts );
  cuts.erase( std::unique( cuts.begin(), cuts.end() ), cuts.end() );

  // Escaped piece by piece; a line break kept as one, every space as typed.
  const auto escaped = []( QStringView piece )
  {
    return piece.toString().toHtmlEscaped().replace( QLatin1Char( '\n' ), QStringLiteral( "<br>" ) );
  };
  QString html = QStringLiteral( "<span style=\"white-space:pre-wrap\">" );
  for( qsizetype cut = 0; cut + 1 < cuts.size(); ++cut )
  {
    const qsizetype from = cuts.at( cut );
    const qsizetype to = cuts.at( cut + 1 );
    const QString piece = escaped( QStringView( text ).mid( from, to - from ) );
    const bool in_found = std::ranges::any_of( found, [ from ]( const ChatTextSearch::Range& range ) { return from >= range.first && from < range.first + range.second; } );
    const auto span = std::ranges::find_if( spans, [ from ]( const MentionSpan& one ) { return from >= one.start && from < one.end; } );
    const auto address = std::ranges::find_if( addresses, [ from ]( const ChatWebAddress& one ) { return from >= one.start() && from < one.end(); } );
    if( address != addresses.cend() )
      html += QStringLiteral( "<a href=\"%1\" style=\"color:%2\">" ).arg( address->url().toHtmlEscaped(), m_linkColor.name() );
    if( span != spans.cend() )
    {
      // Found inside a mention: the mention's weight, the text's own colour on the fill -- the accent on it is too faint to read.
      QString style;
      if( in_found )
        style = QStringLiteral( "background-color:%1" ).arg( m_searchMatchColor.name() );
      else if( span->callsMe )
        style = QStringLiteral( "color:%1;background-color:%2" ).arg( m_mentionColor.name(), m_mentionMeBackgroundColor.name() );
      else
        style = QStringLiteral( "color:%1" ).arg( m_mentionColor.name() );
      html += QStringLiteral( "<b style=\"%1\">%2</b>" ).arg( style, piece );
    }
    else if( in_found )
    {
      html += QStringLiteral( "<span style=\"background-color:%1\">%2</span>" ).arg( m_searchMatchColor.name(), piece );
    }
    else
    {
      html += piece;
    }
    if( address != addresses.cend() )
      html += QStringLiteral( "</a>" );
  }
  html += QStringLiteral( "</span>" );
  return html;
}

int ChatMessageListModel::indexOfOldestUnreadMessage() const
{
  for( int row = m_messages.size() - 1; row >= 0; --row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( message.senderId() == ID_LOCAL_USER )
      continue; // our own message -- never counted as unread

    if( message.recipientState( ID_LOCAL_USER ) != ReceiptState::Read )
      return row;
  }

  return -1;
}

void ChatMessageListModel::onChatHistoryLoaded( const QUuid& request_id, const QList<ChatMessage>& messages )
{
  if( request_id.isNull() )
    return;
  if( request_id == m_pendingOlderRequestId )
  {
    onOlderPageLoaded( messages );
    return;
  }
  if( request_id == m_pendingCatchUpRequestId )
  {
    m_pendingCatchUpRequestId = QUuid();
    onCatchUpPageLoaded( messages );
    return;
  }
  if( request_id != m_pendingHistoryRequestId )
    return; // a stale reply for a chat we've since switched away from

  beginResetModel();

  // messages arrives in chronological (oldest-first) order -- see
  // DatabaseInterface::loadChatMessages()'s own actual contract, and this
  // class's own doc comment on why that isn't what it looks like from its
  // SQL query alone. Reversed here to land on this model's own
  // newest-first convention (index 0 = newest) before anything else
  // touches it.
  //
  // Any message that already arrived live (via chatMessageAdded()) while
  // this request was still in flight is kept -- not necessarily newer than
  // the page just loaded (a live arrival's own timestamp can be well in the
  // past), so given its correct chronological position by the sort below
  // rather than assumed to belong at the front. **Put before the page**: it
  // arrived after every row the page holds, so of equal stamps it is the
  // newer, and the stable sort keeps it so.
  QList<ChatMessage> merged;
  merged.reserve( m_messages.size() + messages.size() );
  for( const ChatMessage& live_message : std::as_const( m_messages ) )
  {
    const bool in_the_page = std::any_of( messages.cbegin(), messages.cend(), [ &live_message ]( const ChatMessage& m )
    {
      return m.messageUuid() == live_message.messageUuid();
    } );
    if( !in_the_page )
      merged.append( live_message );
  }
  for( auto it = messages.crbegin(); it != messages.crend(); ++it )
    merged.append( *it );

  // The chat's system lines, never in the database (Core::systemLines()).
  for( const ChatMessage& line : m_client.state().chats().systemLines( m_chatId ) )
  {
    if( std::none_of( merged.cbegin(), merged.cend(), [ &line ]( const ChatMessage& m ) { return m.messageUuid() == line.messageUuid(); } ) )
      merged.append( line );
  }

  std::stable_sort( merged.begin(), merged.end(), []( const ChatMessage& a, const ChatMessage& b ) { return a.timestamp() > b.timestamp(); } );

  m_messages = merged;
  m_answeringSessions.clear(); // the rows read again: no button waits for an answer asked before

  endResetModel();
  askCallBackVerdicts();

  for( const ChatMessage& message : std::as_const( m_messages ) )
    ensureThumbnail( message );

  // A first page shorter than asked is the whole conversation.
  m_firstPageLoaded = true;
  m_reachedStart = messages.size() < c_historyPageSize;
  emit olderMessagesChanged();

  // The draft's reply comes back once the message it quotes is loaded;
  // one older than the page loaded is dropped without a word.
  if( !m_draftReplyToUuid.isNull() )
  {
    const QUuid draft_reply_to_uuid = std::exchange( m_draftReplyToUuid, QUuid() );
    if( !isReplyActive() && rowForMessageId( draft_reply_to_uuid ) >= 0 )
      startReply( draft_reply_to_uuid );
  }
}

void ChatMessageListModel::onChatHistoryFileTransfersLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records )
{
  if( request_id.isNull() || ( request_id != m_pendingHistoryRequestId && request_id != m_pendingOlderRequestId && request_id != m_pendingCatchUpRequestId ) )
    return; // a stale reply for a chat we've since switched away from

  const bool catch_up = request_id == m_pendingCatchUpRequestId;
  for( const FileTransferRecord& record : records )
  {
    QHash<QUuid, PeerTransferState>& peer_states = m_transferPeerStates[ record.messageId ];
    if( catch_up ? !catchUpMayReplace( record.messageId, record.peerUuid ) : peer_states.contains( record.peerUuid ) )
      continue; // a live update already landed -- see this method's own doc comment

    peer_states.insert( record.peerUuid, peerTransferStateFromRecord( record ) );
    notifyTransferRowChanged( record.messageId );
  }
}

void ChatMessageListModel::onCatchUpTransfersLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records )
{
  if( !m_catchUpTransferRequestIds.remove( request_id ) )
    return; // another caller's list, or the active rows FileTransferListModel asked for
  for( const FileTransferRecord& record : records )
  {
    if( !catchUpMayReplace( record.messageId, record.peerUuid ) )
      continue;
    m_transferPeerStates[ record.messageId ].insert( record.peerUuid, peerTransferStateFromRecord( record ) );
    notifyTransferRowChanged( record.messageId );
  }
}

void ChatMessageListModel::askTransfersAgain()
{
  const auto isOver = []( const PeerTransferState& peer_state )
  {
    return peer_state.state == FileTransferState::Completed || peer_state.state == FileTransferState::Rejected
        || peer_state.state == FileTransferState::Failed || peer_state.state == FileTransferState::Canceled;
  };
  QSet<QUuid> message_ids;
  for( auto it = m_transferPeerStates.cbegin(); it != m_transferPeerStates.cend(); ++it )
  {
    if( !std::all_of( it.value().cbegin(), it.value().cend(), isOver ) )
      message_ids.insert( it.key() );
  }
  for( const ChatMessage& message : std::as_const( m_messages ) )
  {
    if( message.hasAttachment() && m_transferPeerStates.value( message.messageUuid() ).isEmpty() )
      message_ids.insert( message.messageUuid() );
  }
  m_transfersLiveSinceCatchUp.clear(); // kept until here: the page's answer may come after the messages' own
  for( const QUuid& message_id : std::as_const( message_ids ) )
    m_client.requestFileTransfersOf( message_id, this, [ this ]( const QUuid& request_id ) { m_catchUpTransferRequestIds.insert( request_id ); } );
}

bool ChatMessageListModel::catchUpMayReplace( const QUuid& message_id, const QUuid& peer_uuid ) const
{
  return !m_transfersLiveSinceCatchUp.contains( { message_id, peer_uuid } );
}

bool ChatMessageListModel::canFetchMore( const QModelIndex& parent ) const
{
  if( parent.isValid() || m_chatId == ID_INVALID || !m_firstPageLoaded || m_reachedStart )
    return false;
  return olderPageCursor() != ID_INVALID;
}

bool ChatMessageListModel::canLoadOlderMessages() const
{
  return canFetchMore( QModelIndex() );
}

void ChatMessageListModel::fetchMore( const QModelIndex& parent )
{
  if( !canFetchMore( parent ) )
    return;
  if( !m_pendingOlderRequestId.isNull() && !m_olderMessagesFailed )
    return; // one older page at a time; its answer asks for the next if a seek wants it

  // A retry replaces the failed request: its late answer, if it ever
  // comes, no longer matches and is dropped.
  m_olderMessagesFailed = false;
  m_pendingOlderRequestId = m_client.requestChatHistory( m_chatId, olderPageCursor(), c_historyPageSize );
  m_pendingOlderPageSize = c_historyPageSize;
  m_pendingOlderUntilUuid = QUuid();
  m_olderPageTimer.start();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "asks for the page older than message" << olderPageCursor() << "of chat" << m_chatId;
  emit olderMessagesChanged();
}

void ChatMessageListModel::loadOlderMessages()
{
  fetchMore( QModelIndex() );
}

void ChatMessageListModel::setOlderPageTimeoutMs( int msecs )
{
  m_olderPageTimer.setInterval( msecs );
}

VNumber ChatMessageListModel::olderPageCursor() const
{
  for( auto it = m_messages.crbegin(); it != m_messages.crend(); ++it )
  {
    if( it->id() != ID_INVALID && !it->isTemporary() )
      return it->id();
  }
  return ID_INVALID;
}

void ChatMessageListModel::onOlderPageLoaded( const QList<ChatMessage>& page )
{
  m_olderPageTimer.stop();
  m_pendingOlderRequestId = QUuid();
  m_olderMessagesFailed = false;
  // A page that reaches a match was asked for as many rows as the database counted: its size says nothing of the start.
  if( m_pendingOlderPageSize > 0 && page.size() < m_pendingOlderPageSize )
    m_reachedStart = true;
  const QUuid reached_uuid = std::exchange( m_pendingOlderUntilUuid, QUuid() );
  m_pendingOlderPageSize = 0;

  // The page arrives oldest-first (see onChatHistoryLoaded()); newest-first
  // here, the order the rows take after the last one.
  QList<ChatMessage> rows;
  rows.reserve( page.size() );
  for( auto it = page.crbegin(); it != page.crend(); ++it )
  {
    if( rowForMessageId( it->messageUuid() ) < 0 )
      rows.append( *it );
  }

  if( !rows.isEmpty() )
  {
    const bool all_after_the_last = m_messages.isEmpty() || rows.first().timestamp() <= m_messages.last().timestamp();
    if( all_after_the_last )
    {
      const int first_row = m_messages.size();
      beginInsertRows( QModelIndex(), first_row, first_row + rows.size() - 1 );
      m_messages.append( rows );
      endInsertRows();
    }
    else
    {
      for( const ChatMessage& message : std::as_const( rows ) )
      {
        const auto insert_it = std::upper_bound( m_messages.begin(), m_messages.end(), message,
          []( const ChatMessage& a, const ChatMessage& b ) { return a.timestamp() > b.timestamp(); } );
        const int row = static_cast<int>( std::distance( m_messages.begin(), insert_it ) );
        beginInsertRows( QModelIndex(), row, row );
        m_messages.insert( insert_it, message );
        endInsertRows();
      }
    }
  }

  for( const ChatMessage& message : std::as_const( rows ) )
    ensureThumbnail( message );

  qCDebug( lcUi ) << qPrintable( objectName() ) << "loaded" << rows.size() << "older messages of chat" << m_chatId << ( m_reachedStart ? "(the start of the conversation)" : "" );
  emit olderMessagesChanged();

  if( m_seekingOldestUnread )
  {
    if( loadedUnreadCount() >= m_unreadCount || !canFetchMore( QModelIndex() ) )
      finishSeekingOldestUnread();
    else
      fetchMore( QModelIndex() );
  }

  // A match waited for: here now, gone (the page that should have held it does not), or still older (an ordinary page landed).
  if( !m_searchSeekUuid.isNull() )
  {
    const int row = rowForMessageId( m_searchSeekUuid );
    if( row >= 0 || reached_uuid == m_searchSeekUuid )
      finishSearchSeek( row );
    else if( m_pendingOlderRequestId.isNull() )
      requestSearchMatchPage();
  }
}

void ChatMessageListModel::onOlderPageTimedOut()
{
  if( m_pendingOlderRequestId.isNull() )
    return;
  qCWarning( lcUi ) << qPrintable( objectName() ) << "got no older page of chat" << m_chatId << "in" << c_olderPageTimeoutMs << "ms";
  m_olderMessagesFailed = true;
  emit olderMessagesChanged();
  if( m_seekingOldestUnread )
    finishSeekingOldestUnread();
  if( !m_searchSeekUuid.isNull() )
    finishSearchSeek( -1 );
}

int ChatMessageListModel::loadedUnreadCount() const
{
  int unread = 0;
  for( const ChatMessage& message : std::as_const( m_messages ) )
  {
    if( message.senderId() != ID_LOCAL_USER && message.recipientState( ID_LOCAL_USER ) != ChatMessage::ReceiptState::Read )
      ++unread;
  }
  return unread;
}

bool ChatMessageListModel::isEveryUnreadUpTo( int row ) const
{
  return indexOfOldestUnreadMessage() <= row && loadedUnreadCount() >= m_unreadCount;
}

void ChatMessageListModel::loadUntilOldestUnread()
{
  if( loadedUnreadCount() >= m_unreadCount || !canFetchMore( QModelIndex() ) )
  {
    finishSeekingOldestUnread();
    return;
  }
  m_seekingOldestUnread = true;
  fetchMore( QModelIndex() );
}

void ChatMessageListModel::finishSeekingOldestUnread()
{
  m_seekingOldestUnread = false;
  emit oldestUnreadMessageLoaded( indexOfOldestUnreadMessage() );
}

void ChatMessageListModel::setSearchText( const QString& text )
{
  if( text == m_searchText )
    return;

  m_searchText = text;
  resetSearch();
  m_searchScanning = ChatTextSearch( text ).isValid();
  if( m_searchScanning )
    m_searchPauseTimer.start();
  else
    m_searchPauseTimer.stop();
  emit searchChanged();
}

bool ChatMessageListModel::isSearchValid() const
{
  return ChatTextSearch( m_searchText ).isValid();
}

void ChatMessageListModel::setSearchMatchColor( const QColor& color )
{
  if( m_searchMatchColor == color )
    return;
  m_searchMatchColor = color;
  if( !m_searchMatches.isEmpty() )
    notifySearchRowsChanged( m_searchMatches );
  emit searchMatchColorChanged();
}

void ChatMessageListModel::resetSearch()
{
  if( !m_searchRequestId.isNull() )
    m_client.cancelChatSearch( std::exchange( m_searchRequestId, QUuid() ) );
  if( !m_seekShowsMessage ) // a message being brought in is not the search's to cancel
    m_searchSeekUuid = QUuid();
  m_search = ChatTextSearch();
  m_searchSenderIds.clear();
  m_searchScanning = false;
  m_searchCurrent = -1;
  const QList<QUuid> tinted = std::exchange( m_searchMatches, {} );
  m_searchMatchSet.clear();
  notifySearchRowsChanged( tinted );
}

void ChatMessageListModel::startSearch()
{
  const ChatTextSearch search( m_searchText );
  if( !search.isValid() || m_chatId == ID_INVALID )
    return;

  m_search = search;
  m_searchSenderIds = ChatHistorySearch::senderIds( m_chatId, m_search, CoreStateChatFactsSource( m_client.state() ) );

  // At once: the rows loaded, newest first, by the rule the history read applies.
  for( const ChatMessage& message : std::as_const( m_messages ) )
  {
    if( !message.isSystemLine() && ChatHistorySearch::matches( message, m_search, m_searchSenderIds ) && !m_searchMatchSet.contains( message.messageUuid() ) )
    {
      m_searchMatches.append( message.messageUuid() );
      m_searchMatchSet.insert( message.messageUuid() );
    }
  }
  notifySearchRowsChanged( m_searchMatches );

  // Then the stored history older than what was searched here; none when the whole conversation is loaded.
  const bool whole_chat_loaded = m_firstPageLoaded && m_reachedStart;
  m_searchRequestId = whole_chat_loaded ? QUuid() : m_client.requestChatSearch( m_chatId, m_search, olderPageCursor() );
  m_searchScanning = !m_searchRequestId.isNull();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "found" << m_searchMatches.size() << "loaded match(es) in chat" << m_chatId
                  << ( m_searchScanning ? "and reads its history" : "" );

  if( !m_searchMatches.isEmpty() )
    setCurrentSearchMatch( 0 );
  emit searchChanged();
}

void ChatMessageListModel::onChatSearchFound( const QUuid& request_id, const QList<QUuid>& message_uuids )
{
  if( request_id.isNull() || request_id != m_searchRequestId )
    return; // a search since cancelled

  QList<QUuid> added;
  for( const QUuid& message_uuid : message_uuids )
  {
    if( m_searchMatchSet.contains( message_uuid ) )
      continue;
    m_searchMatchSet.insert( message_uuid );
    m_searchMatches.append( message_uuid );
    added.append( message_uuid );
  }
  notifySearchRowsChanged( added ); // the rows loaded meanwhile, by a scroll
  if( m_searchCurrent < 0 && !m_searchMatches.isEmpty() )
    setCurrentSearchMatch( 0 );
  emit searchChanged();
}

void ChatMessageListModel::onChatSearchFinished( const QUuid& request_id )
{
  if( request_id.isNull() || request_id != m_searchRequestId )
    return;
  m_searchRequestId = QUuid();
  m_searchScanning = false;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "read the history of chat" << m_chatId << ":" << m_searchMatches.size() << "match(es)";
  emit searchChanged();
}

void ChatMessageListModel::noteArrivalForSearch( const ChatMessage& message )
{
  if( !m_search.isValid() || message.isSystemLine() || m_searchMatchSet.contains( message.messageUuid() )
      || !ChatHistorySearch::matches( message, m_search, m_searchSenderIds ) )
    return;

  // **Deliberately at the newest end**: what arrives live is the newest
  // there is, and the current match keeps being the same message. It is
  // the current one only when there was none -- and the view stays where
  // it is: arriving is not a jump.
  m_searchMatches.prepend( message.messageUuid() );
  m_searchMatchSet.insert( message.messageUuid() );
  ++m_searchCurrent;
  notifySearchRowsChanged( { message.messageUuid() } );
  emit searchChanged();
}

void ChatMessageListModel::goToSearchMatch( bool older )
{
  const int target = m_searchCurrent + ( older ? 1 : -1 );
  if( m_searchMatches.isEmpty() || target < 0 || target >= m_searchMatches.size() )
    return; // no wrapping: the oldest or the newest known match is an end
  setCurrentSearchMatch( target );
  emit searchChanged();
}

void ChatMessageListModel::setCurrentSearchMatch( int match_index )
{
  const QUuid before = m_searchCurrent >= 0 ? m_searchMatches.at( m_searchCurrent ) : QUuid();
  m_searchCurrent = match_index;
  for( const QUuid& message_uuid : { before, m_searchMatches.at( match_index ) } )
  {
    const int row = message_uuid.isNull() ? -1 : rowForMessageId( message_uuid );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ), { IsCurrentSearchMatchRole } );
  }
  showCurrentSearchMatch();
}

void ChatMessageListModel::sendCode( const QString& code, const QString& language )
{
  if( !beginSend() )
    return;
  const VNumber chat_id = m_chatId;
  m_client.sendCode( chat_id, code, language, this, [ this, chat_id ]( std::optional<DefaultChatRefusal> refusal )
  {
    finishSend( chat_id, QStringLiteral( "code" ), refusalWord( refusal ) );
  } );
}

void ChatMessageListModel::editCode( const QString& message_uuid, const QString& code )
{
  if( code.trimmed().isEmpty() )
  {
    emit sendFinished( QStringLiteral( "edit" ), QStringLiteral( "refused" ) );
    return;
  }
  m_client.editChatMessage( QUuid::fromString( message_uuid ), code, {} );
  emit sendFinished( QStringLiteral( "edit" ), QString() );
}

QVariantMap ChatMessageListModel::codeFields( const ChatMessage& message ) const
{
  QStringList lines = message.text().split( QLatin1Char( '\n' ) );
  if( lines.size() > 1 && lines.last().isEmpty() )
    lines.removeLast(); // the newline that ends the code opens no line
  const qsizetype shown = std::min<qsizetype>( lines.size(), c_codeBlockLines );
  const QString preview = lines.mid( 0, shown ).join( QLatin1Char( '\n' ) );

  // The search's words, tinted on the preview's lines; escaped piece by piece, every blank kept.
  QString rich;
  const QList<ChatTextSearch::Range> found = m_searchMatchSet.contains( message.messageUuid() ) ? m_search.ranges( preview ) : QList<ChatTextSearch::Range>();
  if( !found.isEmpty() )
  {
    // A tab drawn as four spaces, as the block's plain text draws it.
    const auto escaped = []( QStringView piece )
    {
      return piece.toString().replace( QLatin1Char( '\t' ), QStringLiteral( "    " ) ).toHtmlEscaped().replace( QLatin1Char( '\n' ), QStringLiteral( "<br>" ) );
    };
    rich = QStringLiteral( "<span style=\"white-space:pre\">" );
    qsizetype last = 0;
    for( const ChatTextSearch::Range& range : found )
    {
      rich += escaped( QStringView( preview ).mid( last, range.first - last ) );
      rich += QStringLiteral( "<span style=\"background-color:%1\">" ).arg( m_searchMatchColor.name() ) + escaped( QStringView( preview ).mid( range.first, range.second ) )
              + QStringLiteral( "</span>" );
      last = range.first + range.second;
    }
    rich += escaped( QStringView( preview ).mid( last ) ) + QStringLiteral( "</span>" );
  }

  return QVariantMap{ { QStringLiteral( "language" ), message.textFormat().language },
                      { QStringLiteral( "lineCount" ), static_cast<int>( lines.size() ) },
                      { QStringLiteral( "previewText" ), preview },
                      { QStringLiteral( "previewRichText" ), rich },
                      { QStringLiteral( "hiddenLineCount" ), static_cast<int>( lines.size() - shown ) } };
}

void ChatMessageListModel::showMessage( const QUuid& message_uuid )
{
  if( message_uuid.isNull() )
  {
    emit messageShown( -1 );
    return;
  }
  m_seekShowsMessage = true;
  m_searchSeekUuid = message_uuid;
  const int row = rowForMessageId( m_searchSeekUuid );
  if( row >= 0 )
  {
    finishSearchSeek( row );
    return;
  }
  // Not loaded: wait for the older page in flight, if any, else ask for the page that reaches it.
  if( m_pendingOlderRequestId.isNull() || m_olderMessagesFailed )
    requestSearchMatchPage();
}

void ChatMessageListModel::showCurrentSearchMatch()
{
  m_seekShowsMessage = false;
  m_searchSeekUuid = m_searchMatches.at( m_searchCurrent );
  const int row = rowForMessageId( m_searchSeekUuid );
  if( row >= 0 )
  {
    finishSearchSeek( row );
    return;
  }
  // Not loaded: wait for the older page in flight, if any, else ask for the page that reaches it.
  if( m_pendingOlderRequestId.isNull() || m_olderMessagesFailed )
    requestSearchMatchPage();
}

void ChatMessageListModel::requestSearchMatchPage()
{
  m_olderMessagesFailed = false;
  m_pendingOlderRequestId = m_client.requestChatHistoryUntil( m_chatId, olderPageCursor(), m_searchSeekUuid );
  if( m_pendingOlderRequestId.isNull() )
  {
    finishSearchSeek( -1 );
    return;
  }
  m_pendingOlderPageSize = 0;
  m_pendingOlderUntilUuid = m_searchSeekUuid;
  m_olderPageTimer.start();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "asks for the page that reaches a match of chat" << m_chatId;
  emit olderMessagesChanged();
}

void ChatMessageListModel::finishSearchSeek( int row )
{
  m_searchSeekUuid = QUuid();
  if( m_seekShowsMessage )
  {
    m_seekShowsMessage = false;
    emit messageShown( row );
    return;
  }
  emit searchMatchLoaded( row );
}

void ChatMessageListModel::notifySearchRowsChanged( const QList<QUuid>& message_uuids )
{
  if( message_uuids.isEmpty() || m_messages.isEmpty() )
    return;

  // One walk of the rows, whatever the size of the batch.
  const QSet<QUuid> wanted( message_uuids.cbegin(), message_uuids.cend() );
  for( int row = 0; row < m_messages.size(); ++row )
  {
    if( wanted.contains( m_messages.at( row ).messageUuid() ) )
      emit dataChanged( index( row ), index( row ), { RichTextRole, IsCurrentSearchMatchRole, CodeRole } );
  }
}

ChatMessageListModel::PeerTransferState ChatMessageListModel::peerTransferStateFromRecord( const FileTransferRecord& record )
{
  PeerTransferState state;
  state.state = record.state;
  state.bytesTransferred = record.bytesCheckpoint;
  state.totalBytes = record.fileSize;
  state.localPath = record.localPath;
  state.sourcePath = record.sourcePath;
  state.savedModifiedMsecs = record.savedModifiedMsecs;
  state.savedFileId = record.savedFileId;
  state.vaultKind = record.vaultKind;
  state.rejectReason = record.rejectReason;
  state.heldBy = record.heldBy;
  return state;
}

void ChatMessageListModel::takeMessage( const ChatMessage& message )
{
  const bool is_new = rowForMessageId( message.messageUuid() ) < 0;
  upsertMessage( message );
  if( is_new )
    noteArrivalForSearch( message );
  if( is_new && message.senderId() == ID_LOCAL_USER && !message.isAutoResponse() && !message.isInvitationAnswer() )
    emit ownMessageAdded();
  if( message.isInvitationAnswer() )
    refreshInvitationRows(); // an answer moves its invitation's state
  if( message.isPluginInvitationAnswer() || message.isPluginMissedAttempt() )
    refreshPluginInvitationRows(); // an attempt collapses the invitation it stands for
  if( is_new && ( message.isPluginInvitation() || message.isPluginMissedAttempt() ) )
    askCallBackVerdicts(); // a ring or an attempt from someone the verdicts may not cover yet
}

void ChatMessageListModel::catchUp()
{
  emit typingIndicatorChanged(); // who types is the state's
  askTransfersAgain(); // the transfers are the database's, whichever chat they belong to
  if( m_chatId == ID_INVALID )
    return;
  askCallBackVerdicts(); // who is online now decides them

  const int unread_count = m_client.state().chats().unreadCounts().value( m_chatId, 0 );
  if( unread_count != m_unreadCount )
  {
    m_unreadCount = unread_count;
    emit unreadCountChanged();
  }
  const int unread_mention_count = m_client.state().chats().unreadMentionCounts().value( m_chatId, 0 );
  if( unread_mention_count != m_unreadMentionCount )
  {
    m_unreadMentionCount = unread_mention_count;
    emit unreadMentionCountChanged();
  }
  refreshWaitingLine();
  emit pinnedMessageChanged();
  refreshInvitationRows(); // a group joined or changed inside the hold
  refreshPollRows();       // its members, the polls' electorate
  // A name, colour or picture changed inside the hold: every row's people are read again, in one notice.
  if( !m_messages.isEmpty() )
    emit dataChanged( index( 0 ), index( static_cast<int>( m_messages.size() ) - 1 ),
                      { SenderDisplayNameRole, SenderColorHexRole, SenderAvatarVersionRole, ReplyToSenderNameRole, ReplyToSenderColorRole, ForwardedFromDisplayNameRole, SenderFingerprintRole } );

  // The first page, still on its way, already brings the newest.
  if( !m_firstPageLoaded )
    return;
  m_catchUpReachUuid = m_messages.isEmpty() ? QUuid() : m_messages.constFirst().messageUuid();
  m_catchUpFilling = false;
  m_catchUpPageSize = std::clamp( static_cast<int>( m_messages.size() ), c_historyPageSize, c_catchUpFillCapRows );
  m_pendingCatchUpRequestId = m_client.requestChatHistory( m_chatId, ID_INVALID, m_catchUpPageSize );
}

void ChatMessageListModel::onCatchUpPageLoaded( const QList<ChatMessage>& messages )
{
  const bool filling = std::exchange( m_catchUpFilling, false );
  const bool reaches = m_catchUpReachUuid.isNull() || std::any_of( messages.cbegin(), messages.cend(), [ this ]( const ChatMessage& message )
  {
    return message.messageUuid() == m_catchUpReachUuid || rowForMessageId( message.messageUuid() ) >= 0;
  } );
  if( filling && !reaches && messages.size() >= c_catchUpFillCapRows && !messages.isEmpty() )
  {
    // More than the cap came: the rows shown stay behind the gap, so they go, and "older" pages on from here.
    const QDateTime fill_oldest = messages.constFirst().timestamp();
    const auto behind = std::find_if( m_messages.cbegin(), m_messages.cend(), [ &fill_oldest ]( const ChatMessage& message ) { return message.timestamp() < fill_oldest; } );
    const int first_behind = static_cast<int>( std::distance( m_messages.cbegin(), behind ) );
    if( first_behind < m_messages.size() )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "more than" << c_catchUpFillCapRows << "came in the hold: the" << m_messages.size() - first_behind << "row(s) behind the gap let go";
      beginRemoveRows( QModelIndex(), first_behind, static_cast<int>( m_messages.size() ) - 1 );
      m_messages.erase( m_messages.cbegin() + first_behind, m_messages.cend() );
      endRemoveRows();
    }
    m_reachedStart = false;
    emit olderMessagesChanged();
  }
  // Oldest first, as every page: each lands at its own time among the rows, or is merged into the row held.
  for( const ChatMessage& message : messages )
  {
    const int row = rowForMessageId( message.messageUuid() );
    if( row >= 0 )
      mergeCaughtUp( row, message );
    else
      takeMessage( message );
  }

  // A full newest page that does not reach the rows shown: what lies between, as one page of at most the cap.
  VNumber oldest_id = ID_INVALID;
  for( const ChatMessage& message : messages )
  {
    if( message.id() != ID_INVALID && !message.isTemporary() )
    {
      oldest_id = message.id();
      break;
    }
  }
  if( filling || reaches || messages.size() < m_catchUpPageSize || oldest_id == ID_INVALID )
  {
    m_catchUpReachUuid = QUuid();
    return;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "more came in the hold than a page: up to" << c_catchUpFillCapRows << "more asked, down to the rows shown";
  m_catchUpFilling = true;
  m_pendingCatchUpRequestId = m_client.requestChatHistory( m_chatId, oldest_id, c_catchUpFillCapRows );
}

void ChatMessageListModel::mergeCaughtUp( int row, const ChatMessage& from )
{
  ChatMessage& message = m_messages[ row ];
  QList<int> roles;
  bool receipts_moved = false;
  for( VNumber recipient_id : from.recipients() )
  {
    const ChatMessage::RecipientInfo info = from.recipientInfo( recipient_id );
    const ChatMessage::RecipientInfo before = message.recipientInfo( recipient_id );
    if( !message.recipients().contains( recipient_id ) )
      message.restoreRecipientInfo( info );
    else
      message.updateRecipientState( recipient_id, info.state, info.state == ReceiptState::Read ? info.readTimestamp : info.deliveryTimestamp );
    const ChatMessage::RecipientInfo after = message.recipientInfo( recipient_id );
    receipts_moved = receipts_moved || after.state != before.state || after.recipientId != before.recipientId;
  }
  if( receipts_moved )
    roles << DeliveryStateRole << DeliveredCountRole;
  if( !message.isDeleted() && from.editedAt().isValid() && ( !message.editedAt().isValid() || from.editedAt() > message.editedAt() ) )
  {
    message.setText( from.text() );
    message.setMentions( from.mentions() );
    message.setMentionsMe( from.mentionsMe() );
    message.setEditedAt( from.editedAt() );
    message.setChangeShownAt( from.changeShownAt() );
    roles << TextRole << RichTextRole << MentionsMeRole << IsEditedRole << PresentationRole << EmojiCountRole;
  }
  if( roles.isEmpty() )
    return;
  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, roles );
}

void ChatMessageListModel::upsertMessage( const ChatMessage& message )
{
  const auto existing = std::find_if( m_messages.begin(), m_messages.end(), [ &message ]( const ChatMessage& m )
  {
    return m.messageUuid() == message.messageUuid();
  } );

  if( existing != m_messages.end() )
  {
    // A message shown again (held for lack of disk space, then saved)
    // comes as Core's copy, which never carries this model's own local
    // edits (toggleMessageImportant()/markVoicePlayed()) -- keep them.
    const bool is_important = existing->isImportant();
    const bool is_voice_played = existing->isVoicePlayed();
    const std::optional<qint64> call_length = existing->callLengthMsecs();
    *existing = message;
    existing->setImportant( is_important );
    existing->setVoicePlayed( is_voice_played );
    if( call_length && ( !message.callLengthMsecs() || *call_length > *message.callLengthMsecs() ) )
      existing->setCallLengthMsecs( call_length );
    const int row = static_cast<int>( std::distance( m_messages.begin(), existing ) );
    const QModelIndex model_index = index( row );
    // IsTemporaryRole included here unlike IsAutoResponseRole (set once at
    // construction, never changes): a still-temporary message can flip to
    // durable later, via Core::onDeferredChatMessageFlushed()'s own
    // re-emission of chatMessageAdded() once DatabaseMain's periodic
    // sweep actually flushes it -- the "not saved" badge needs to repaint
    // away at that point, not just on the next full reload.
    emit dataChanged( model_index, model_index, { TextRole, TimestampRole, IsOwnMessageRole, DeliveryStateRole, DeliveredCountRole, IsTemporaryRole,
                                                  PresentationRole, EmojiCountRole } );
    return;
  }

  // Insert at the position matching this message's own timestamp, not
  // always at row 0 -- m_messages is newest-first (index 0 = newest), and a
  // message that arrives well after it was actually sent (composed while
  // the recipient was offline, or retried --
  // Core::retryUnacknowledgedChatMessages()) must land where it
  // chronologically belongs among whatever is already loaded, not above
  // messages that are genuinely newer than it. **Of equal stamps the later
  // arrival is the newer**, as the database's row id says on a reload: so
  // before the rows of its own stamp (lower_bound), never after them.
  const auto insert_it = std::lower_bound( m_messages.begin(), m_messages.end(), message,
    []( const ChatMessage& a, const ChatMessage& b ) { return a.timestamp() > b.timestamp(); } );
  const int row = static_cast<int>( std::distance( m_messages.begin(), insert_it ) );

  beginInsertRows( QModelIndex(), row, row );
  m_messages.insert( insert_it, message );
  endInsertRows();

  ensureThumbnail( message );
}

void ChatMessageListModel::refreshMessagesFromSender( VNumber sender_id )
{
  for( int row = 0; row < m_messages.size(); ++row )
  {
    const ChatMessage& message = m_messages.at( row );
    const QModelIndex model_index = index( row );

    if( message.senderId() == sender_id )
      emit dataChanged( model_index, model_index, { SenderDisplayNameRole, SenderColorHexRole, SenderAvatarVersionRole } );

    // A rename/recolor of the *original* sender of a message this row
    // replies to is a distinct id from the row's own senderId() above --
    // both checked, independently, since either or both can be true for
    // the same row (replying to your own earlier message, e.g.).
    if( message.isReply() && quotedSenderId( message.replyToSenderId(), message.replyToSenderUuid() ) == sender_id )
      emit dataChanged( model_index, model_index, { ReplyToSenderNameRole, ReplyToSenderColorRole } );

    // Same independent-id reasoning for a forwarded row's own original
    // sender -- ForwardedFromDisplayNameRole's own live lookup only
    // matters once this installation actually learns/updates that user.
    if( message.isForwarded() && quotedSenderId( message.forwardedFromSenderId(), message.forwardedFromSenderUuid() ) == sender_id )
      emit dataChanged( model_index, model_index, { ForwardedFromDisplayNameRole } );
  }
}

int ChatMessageListModel::rowForMessageId( const QUuid& message_id ) const
{
  const auto it = std::find_if( m_messages.cbegin(), m_messages.cend(), [ &message_id ]( const ChatMessage& m )
  {
    return m.messageUuid() == message_id;
  } );

  return ( it == m_messages.cend() ) ? -1 : static_cast<int>( std::distance( m_messages.cbegin(), it ) );
}

void ChatMessageListModel::notifyTransferRowChanged( const QUuid& message_id )
{
  const int row = rowForMessageId( message_id );
  if( row < 0 )
    return; // no matching row yet (or any more) -- the next data() call on whichever row does appear will pick up m_transferPeerStates fresh regardless

  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, { TransferStateRole, TransferHeldByNameRole, TransferBytesTransferredRole, TransferTotalBytesRole, TransferRejectReasonRole, TransferRejectedByNameRole, TransferSaveFailedFolderRole, TransferSourceChangedRole, LocalPathRole,
                                                AttachmentOpenPathRole, AttachmentInVaultRole, AttachmentLastPathRole, AttachmentLastFolderRole } );

  // A file just known complete (an offer's, a download's) is what an
  // absent thumbnail waits for.
  ensureThumbnail( m_messages.at( row ) );
}

void ChatMessageListModel::setAttachmentThumbnailCache( AttachmentThumbnailCache* cache )
{
  mp_thumbnailCache = cache;
  for( const ChatMessage& message : std::as_const( m_messages ) )
    ensureThumbnail( message );
}

bool ChatMessageListModel::isPictureAttachment( const ChatMessage& message )
{
  if( !message.hasAttachment() || message.isDeleted() )
    return false;
  const ChatMessageAttachment& attachment = message.attachment();
  return !attachment.isVoiceMessage && !attachment.contentHash.isEmpty() && attachment.mimeType.startsWith( QLatin1String( "image/" ) )
         && SafePictureReader::isAllowedMimeType( attachment.mimeType.toLatin1() );
}

bool ChatMessageListModel::isAlbumMedia( const ChatMessage& message )
{
  return !message.isDeleted() && !message.isSystemLine() && message.hasPhotoOrVideo();
}

void ChatMessageListModel::recomputeAlbums()
{
  m_albumTimer.stop();
  QHash<QUuid, AlbumPlace> places;
  QHash<QUuid, QList<QUuid>> members;
  QList<QUuid> run;      // the run's photos and videos, oldest first
  QList<QUuid> run_gone; // its photos and videos deleted for everyone: hidden while one is left
  const auto close_run = [ &places, &members, &run, &run_gone ]()
  {
    const QUuid album_id = run.size() >= c_albumMinSize ? run.first() : QUuid();
    if( !album_id.isNull() )
    {
      for( int index = 0; index < run.size(); ++index )
        places.insert( run.at( index ), AlbumPlace{ album_id, index, static_cast<int>( run.size() ), false } );
      members.insert( album_id, run );
    }
    if( !run.isEmpty() )
    {
      for( const QUuid& gone_uuid : std::as_const( run_gone ) )
        places.insert( gone_uuid, AlbumPlace{ album_id, -1, album_id.isNull() ? 0 : static_cast<int>( run.size() ), true } );
    }
    run.clear();
    run_gone.clear();
  };
  // The day last: localDayOf() converts to local time, the dearest test.
  const auto follows = []( const ChatMessage* before, const ChatMessage& message )
  {
    return before != nullptr
      && before->senderId() == message.senderId()
      && qAbs( before->timestamp().secsTo( message.timestamp() ) ) <= c_albumMaxGapSecs
      && localDayOf( before->timestamp() ) == localDayOf( message.timestamp() );
  };

  // The rows are newest first: walked from the oldest, so a run's first
  // member is the first picked. A photo or video deleted for everyone
  // (ChatMessage::wasPhotoOrVideo()) stays in its run, hidden, wherever it
  // is -- a deleted text never: it ends the run and keeps its line.
  const ChatMessage* previous = nullptr;
  for( qsizetype row = m_messages.size() - 1; row >= 0; --row )
  {
    const ChatMessage& message = m_messages.at( row );
    const bool is_media = isAlbumMedia( message );
    const bool is_gone_media = !is_media && message.isDeleted() && message.wasPhotoOrVideo() && !message.isSystemLine();
    if( !is_media && !is_gone_media )
    {
      close_run();
      previous = nullptr;
      continue;
    }
    if( !follows( previous, message ) )
      close_run();
    if( is_media )
      run.append( message.messageUuid() );
    else
      run_gone.append( message.messageUuid() );
    previous = &message;
  }
  close_run();

  QList<QUuid> changed;
  for( auto it = m_albumPlaces.constBegin(); it != m_albumPlaces.constEnd(); ++it )
  {
    if( places.value( it.key() ) != it.value() )
      changed.append( it.key() );
  }
  for( auto it = places.constBegin(); it != places.constEnd(); ++it )
  {
    if( !m_albumPlaces.contains( it.key() ) )
      changed.append( it.key() );
  }
  m_albumPlaces = places;
  m_albumMembers = members;

  if( changed.isEmpty() )
    return;
  // One pass for every row's place: a first page may move hundreds.
  QHash<QUuid, int> row_of;
  row_of.reserve( m_messages.size() );
  for( qsizetype row = 0; row < m_messages.size(); ++row )
    row_of.insert( m_messages.at( row ).messageUuid(), static_cast<int>( row ) );
  m_emittingAlbumRoles = true;
  for( const QUuid& message_uuid : std::as_const( changed ) )
  {
    const int row = row_of.value( message_uuid, -1 );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ), c_albumRoles );
  }
  m_emittingAlbumRoles = false;
}

void ChatMessageListModel::onOwnRowsChanged()
{
  m_albumTimer.start();
}

void ChatMessageListModel::onOwnDataChanged( const QModelIndex& top_left, const QModelIndex& bottom_right, const QList<int>& roles )
{
  if( m_emittingAlbumRoles )
    return;

  const bool membership_may_change = roles.isEmpty()
    || std::any_of( roles.cbegin(), roles.cend(), []( int role ) { return c_albumMembershipRoles.contains( role ); } );
  if( membership_may_change )
    m_albumTimer.start();

  // Whatever else changed in a member -- its progress, thumbnail, receipt
  // -- shows on its album's first row, which draws every tile.
  QList<int> heads;
  for( int row = top_left.row(); row <= bottom_right.row() && row < m_messages.size(); ++row )
  {
    const auto it = m_albumPlaces.constFind( m_messages.at( row ).messageUuid() );
    if( it == m_albumPlaces.constEnd() )
      continue;
    const int head_row = rowForMessageId( it->albumId );
    if( head_row >= 0 && !heads.contains( head_row ) )
      heads.append( head_row );
  }
  m_emittingAlbumRoles = true;
  for( int head_row : std::as_const( heads ) )
    emit dataChanged( index( head_row ), index( head_row ), c_albumHeadRoles );
  m_emittingAlbumRoles = false;
}

QString ChatMessageListModel::albumCountText( const QUuid& album_id ) const
{
  int photos = 0;
  int videos = 0;
  for( const QUuid& member_uuid : albumMembersOf( album_id ) )
  {
    const int row = rowForMessageId( member_uuid );
    if( row < 0 )
      continue;
    if( m_messages.at( row ).isVideo() )
      ++videos;
    else
      ++photos;
  }
  //: How many photos an album holds: "7 photos".
  const QString photos_text = tr( "%n photo(s)", "", photos );
  //: How many videos an album holds: "5 videos".
  const QString videos_text = tr( "%n video(s)", "", videos );
  if( photos > 0 && videos > 0 )
    //: An album with both kinds: "6 photos and 1 video".
    return tr( "%1 and %2" ).arg( photos_text, videos_text );
  if( videos > 0 )
    return videos_text;
  return photos > 0 ? photos_text : QString();
}

QVariantList ChatMessageListModel::albumItems( const QUuid& album_id, int limit ) const
{
  QVariantList items;
  const QList<QUuid> members = albumMembersOf( album_id );
  for( qsizetype member = 0; member < members.size() && ( limit < 0 || member < limit ); ++member )
  {
    const int row = rowForMessageId( members.at( member ) );
    if( row < 0 )
      continue;
    const QModelIndex member_index = index( row );
    items.append( QVariantMap{
      { QStringLiteral( "messageUuid" ), members.at( member ) },
      { QStringLiteral( "fileName" ), data( member_index, AttachmentFileNameRole ) },
      { QStringLiteral( "senderName" ), data( member_index, SenderDisplayNameRole ) },
      { QStringLiteral( "thumbnailUrl" ), data( member_index, AttachmentThumbnailUrlRole ) },
      { QStringLiteral( "isVideo" ), m_messages.at( row ).isVideo() },
      { QStringLiteral( "transferState" ), data( member_index, TransferStateRole ) },
      { QStringLiteral( "bytesTransferred" ), data( member_index, TransferBytesTransferredRole ) },
      { QStringLiteral( "totalBytes" ), data( member_index, TransferTotalBytesRole ) },
      { QStringLiteral( "openPath" ), data( member_index, AttachmentOpenPathRole ) },
      { QStringLiteral( "inVault" ), data( member_index, AttachmentInVaultRole ) },
      // **Deliberately a string, like thumbnailUrl**: QML takes an empty url as true, so
      // "vaultImageUrl || thumbnailUrl" would pick an empty QUrl() and draw nothing.
      { QStringLiteral( "vaultImageUrl" ), attachmentVaultKind( m_messages.at( row ) ) == VaultKind::Screenshot ? VaultImageProvider::url( members.at( member ) ).toString() : QString() },
      { QStringLiteral( "isOwn" ), data( member_index, IsOwnMessageRole ) },
      { QStringLiteral( "isSelected" ), data( member_index, IsSelectedRole ) },
      { QStringLiteral( "timestamp" ), data( member_index, TimestampRole ) },
      { QStringLiteral( "deliveryState" ), data( member_index, DeliveryStateRole ) } } );
  }
  return items;
}

QString ChatMessageListModel::attachmentOpenPath( const ChatMessage& message ) const
{
  if( !message.hasAttachment() || message.attachment().isVoiceMessage )
    return QString();

  const QHash<QUuid, PeerTransferState> peer_states = m_transferPeerStates.value( message.messageUuid() );
  // **Never asked of an Android address**: each look at one is several questions to another process, and the list
  // asks this for every row it draws, on the window's thread -- a dozen of them drew a message a second late.
  // The press asks (AttachmentOpener::openFile()), and says when the file is gone.
  const auto is_file = []( const QString& path ) { return PickedFile::isContentAddress( path ) || ( !path.isEmpty() && QFileInfo( path ).isFile() ); };
  if( message.senderId() == ID_LOCAL_USER )
  {
    // **The original first**, where the person keeps it; then what was
    // served, when it is not the original (a picture made smaller).
    for( const PeerTransferState& peer_state : peer_states )
    {
      if( is_file( peer_state.sourcePath ) )
        return peer_state.sourcePath;
    }
    for( const PeerTransferState& peer_state : peer_states )
    {
      if( is_file( peer_state.localPath ) )
        return peer_state.localPath;
    }
    return QString();
  }

  // **Only while it is still the file saved**: one moved away and another
  // put at its path would open under this message's name.
  for( const PeerTransferState& peer_state : peer_states )
  {
    if( peer_state.state == FileTransferState::Completed
        && SavedFileIdentity::isStillTheSavedFile( peer_state.localPath, message.attachment().fileSize, peer_state.savedModifiedMsecs, peer_state.savedFileId ) )
      return peer_state.localPath;
  }
  return QString();
}

std::optional<VaultKind> ChatMessageListModel::attachmentVaultKind( const ChatMessage& message ) const
{
  if( message.senderId() != ID_LOCAL_USER || !message.hasAttachment() || message.isDeleted() || message.attachment().isVoiceMessage )
    return std::nullopt;
  if( !attachmentOpenPath( message ).isEmpty() )
    return std::nullopt; // a file to open: the original wins
  for( const PeerTransferState& peer_state : m_transferPeerStates.value( message.messageUuid() ) )
  {
    if( peer_state.vaultKind == VaultKind::Text || peer_state.vaultKind == VaultKind::Code || peer_state.vaultKind == VaultKind::Screenshot )
      return peer_state.vaultKind;
  }
  return std::nullopt;
}

QList<QUuid> ChatMessageListModel::albumMembersOf( const QUuid& album_id ) const
{
  const auto album = m_albumMembers.constFind( album_id );
  if( album != m_albumMembers.constEnd() )
    return album.value();
  const int row = rowForMessageId( album_id );
  if( row >= 0 && isPictureAttachment( m_messages.at( row ) ) )
    return { album_id };
  return {};
}

void ChatMessageListModel::fetchVaultText( const QUuid& message_uuid )
{
  m_vaultTextReads.insert( message_uuid );
  m_client.requestVaultAttachment( message_uuid );
}

void ChatMessageListModel::saveVaultAttachment( const QUuid& message_uuid, const QUrl& file_url )
{
  m_vaultSaves.insert( message_uuid, file_url );
  m_client.requestVaultAttachment( message_uuid );
}

void ChatMessageListModel::onVaultAttachmentReady( const QUuid& message_uuid, VaultKind kind, const QByteArray& bytes, bool ok )
{
  if( m_vaultTextReads.remove( message_uuid ) )
  {
    const bool is_text = ok && ( kind == VaultKind::Text || kind == VaultKind::Code );
    if( !is_text )
      qCWarning( lcUi ) << qPrintable( objectName() ) << "has no text of message" << message_uuid << "in the vault";
    emit vaultTextReady( message_uuid, is_text ? QString::fromUtf8( bytes ) : QString(), is_text );
  }

  const auto save = m_vaultSaves.constFind( message_uuid );
  if( save == m_vaultSaves.constEnd() )
    return;
  const QUrl file_url = save.value();
  m_vaultSaves.erase( save );
  if( !ok || kind != VaultKind::Screenshot )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "has no screenshot of message" << message_uuid << "in the vault to save";
    emit vaultAttachmentSaved( message_uuid, false );
    return;
  }
  auto* watcher = new QFutureWatcher<bool>( this );
  connect( watcher, &QFutureWatcher<bool>::finished, this, [ this, watcher, message_uuid ]()
  {
    const bool written = watcher->result();
    watcher->deleteLater();
    emit vaultAttachmentSaved( message_uuid, written );
  } );
  const QString object_name = objectName();
  watcher->setFuture( QtConcurrent::run( [ file_url, bytes, object_name ]()
  {
    QString reason;
    if( !PickedFile::write( file_url, bytes, &reason ) )
    {
      qCWarning( lcUi ) << qPrintable( object_name ) << "could not save a screenshot to" << qPrintable( PickedFile::shownInLog( file_url ) ) << ":" << reason;
      return false;
    }
    return true;
  } ) );
}

QString ChatMessageListModel::attachmentLastPath( const ChatMessage& message ) const
{
  if( !message.hasAttachment() || message.attachment().isVoiceMessage )
    return QString();

  const QHash<QUuid, PeerTransferState> peer_states = m_transferPeerStates.value( message.messageUuid() );
  if( message.senderId() == ID_LOCAL_USER )
  {
    for( const PeerTransferState& peer_state : peer_states )
    {
      if( !peer_state.sourcePath.isEmpty() )
        return PickedFile::isContentAddress( peer_state.sourcePath ) ? QString() : peer_state.sourcePath; // Android's address is no place to tell a person
    }
    for( const PeerTransferState& peer_state : peer_states )
    {
      if( !peer_state.localPath.isEmpty() )
        return peer_state.localPath;
    }
    return QString();
  }

  for( const PeerTransferState& peer_state : peer_states )
  {
    if( peer_state.state == FileTransferState::Completed && !peer_state.localPath.isEmpty() )
      return peer_state.localPath;
  }
  return QString();
}

void ChatMessageListModel::ensureThumbnail( const ChatMessage& message )
{
  if( !mp_thumbnailCache || !isPictureAttachment( message ) )
    return;

  const QByteArray& content_hash = message.attachment().contentHash;
  if( mp_thumbnailCache->contains( QString::fromLatin1( content_hash.toHex() ) ) )
    return;

  const auto status = m_thumbnailStatus.constFind( content_hash );
  if( status == m_thumbnailStatus.constEnd() )
  {
    m_thumbnailStatus.insert( content_hash, ThumbnailStatus::Fetching );
    m_client.requestAttachmentThumbnail( content_hash );
    return;
  }
  if( status.value() != ThumbnailStatus::Absent )
    return; // an answer or a making is on its way

  const QString file_path = attachmentOpenPath( message );
  if( file_path.isEmpty() || m_thumbnailTriedPaths.value( content_hash ) == file_path )
    return;
  makeThumbnailFromFile( content_hash, file_path );
}

void ChatMessageListModel::onAttachmentThumbnailReady( const QByteArray& content_hash, const QByteArray& thumbnail_bytes, bool ok )
{
  if( !mp_thumbnailCache )
    return;

  if( ok && !thumbnail_bytes.isEmpty() )
  {
    mp_thumbnailCache->insert( QString::fromLatin1( content_hash.toHex() ), thumbnail_bytes );
    m_thumbnailStatus.remove( content_hash );
    notifyThumbnailRows( content_hash );
    return;
  }

  const auto status = m_thumbnailStatus.find( content_hash );
  if( status == m_thumbnailStatus.end() || status.value() != ThumbnailStatus::Fetching )
    return; // another view's question
  status.value() = ThumbnailStatus::Absent;
  const auto row = std::find_if( m_messages.cbegin(), m_messages.cend(), [ &content_hash ]( const ChatMessage& message )
  {
    return isPictureAttachment( message ) && message.attachment().contentHash == content_hash;
  } );
  if( row != m_messages.cend() )
    ensureThumbnail( *row );
}

void ChatMessageListModel::makeThumbnailFromFile( const QByteArray& content_hash, const QString& file_path )
{
  m_thumbnailStatus.insert( content_hash, ThumbnailStatus::Making );
  m_thumbnailTriedPaths.insert( content_hash, file_path );

  auto* watcher = new QFutureWatcher<QByteArray>( this );
  connect( watcher, &QFutureWatcher<QByteArray>::finished, this, [ this, watcher, content_hash, file_path ]()
  {
    const QByteArray thumbnail_bytes = watcher->result();
    watcher->deleteLater();
    if( thumbnail_bytes.isEmpty() )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "could not make a thumbnail of" << qPrintable( LogText::path( file_path ) );
      m_thumbnailStatus.insert( content_hash, ThumbnailStatus::Absent );
      return;
    }
    mp_thumbnailCache->insert( QString::fromLatin1( content_hash.toHex() ), thumbnail_bytes );
    m_thumbnailStatus.remove( content_hash );
    m_client.storeAttachmentThumbnail( content_hash, thumbnail_bytes );
    notifyThumbnailRows( content_hash );
  } );
  watcher->setFuture( QtConcurrent::run( &AttachmentThumbnailMaker::fromFile, file_path ) );
}

void ChatMessageListModel::notifyThumbnailRows( const QByteArray& content_hash )
{
  for( int row = 0; row < m_messages.size(); ++row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( message.hasAttachment() && message.attachment().contentHash == content_hash )
    {
      const QModelIndex model_index = index( row );
      emit dataChanged( model_index, model_index, { AttachmentThumbnailUrlRole } );
    }
  }
}

void ChatMessageListModel::upsertPeerTransferState( const QUuid& message_id, const QUuid& peer_uuid, const PeerTransferState& state )
{
  if( !m_catchUpTransferRequestIds.isEmpty() || !m_pendingCatchUpRequestId.isNull() )
    m_transfersLiveSinceCatchUp.insert( { message_id, peer_uuid } );
  m_transferPeerStates[ message_id ][ peer_uuid ] = state;
  notifyTransferRowChanged( message_id );
}

QString ChatMessageListModel::truncatedExcerpt( const QString& text )
{
  constexpr int c_maxExcerptUtf8Bytes = 140;
  constexpr int c_ellipsisUtf8Bytes = 3; // U+2026, counted in the 140
  if( text.toUtf8().size() <= c_maxExcerptUtf8Bytes )
    return text;

  return TextRules::truncateAtByte( text, c_maxExcerptUtf8Bytes - c_ellipsisUtf8Bytes ) + QChar( 0x2026 ); // "…"
}

void ChatMessageListModel::deleteMessage( const QUuid& message_uuid )
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return;

  const bool was_attempt = m_messages.at( row ).isPluginMissedAttempt();
  beginRemoveRows( QModelIndex(), row, row );
  m_messages.removeAt( row );
  endRemoveRows();
  if( was_attempt )
    refreshPluginInvitationRows(); // what it collapsed reads as the database would give it back

  m_client.deleteMessageForMe( message_uuid );
}

void ChatMessageListModel::hideSenderOf( const QUuid& message_uuid )
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 || !m_messages.at( row ).hasPublicSender() || m_messages.at( row ).publicSender().kind != ChatMessagePublicSender::Kind::Person )
    return;
  m_client.hidePublicSender( m_messages.at( row ).publicSender().key );
}

void ChatMessageListModel::blockBusinessOf( const QUuid& message_uuid )
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 || !m_messages.at( row ).hasPublicSender() || m_messages.at( row ).publicSender().kind != ChatMessagePublicSender::Kind::Venue )
    return;
  m_client.blockVenue( m_messages.at( row ).publicSender().key, m_messages.at( row ).publicSender().name );
}

void ChatMessageListModel::deleteSelectedMessages()
{
  const QSet<QUuid> uuids_to_delete = m_selectedMessageUuids;
  clearSelection();

  for( const QUuid& message_uuid : uuids_to_delete )
    deleteMessage( message_uuid );
}

bool ChatMessageListModel::hasPinnedMessage() const
{
  return !m_client.state().chats().pinnedMessageUuid( m_chatId ).isNull();
}

QUuid ChatMessageListModel::pinnedMessageUuid() const
{
  return m_client.state().chats().pinnedMessageUuid( m_chatId );
}

QString ChatMessageListModel::pinnedMessagePreviewText() const
{
  const QUuid pinned_uuid = m_client.state().chats().pinnedMessageUuid( m_chatId );
  if( pinned_uuid.isNull() )
    return QString();

  const int row = rowForMessageId( pinned_uuid );
  if( row < 0 )
    return QString(); // not currently loaded -- the bar still shows, just without a preview, see this method's own doc comment

  const ChatMessage& message = m_messages.at( row );
  const QString excerpt = truncatedExcerpt( message.isCode() ? ChatMessagePreview::codeText( message.text() ) : message.text() );
  return excerpt.isEmpty() ? ChatMessagePreview::quotedAttachmentText( message.attachment() ) : excerpt;
}

QString ChatMessageListModel::pinnedMessagePreviewIconName() const
{
  const QUuid pinned_uuid = m_client.state().chats().pinnedMessageUuid( m_chatId );
  if( pinned_uuid.isNull() )
    return QString();

  const int row = rowForMessageId( pinned_uuid );
  if( row < 0 )
    return QString();

  const ChatMessage& message = m_messages.at( row );
  return message.text().isEmpty() ? ChatMessagePreview::quotedAttachmentIconName( message.attachment() ) : QString();
}

void ChatMessageListModel::toggleMessagePinned( const QUuid& message_uuid )
{
  m_client.toggleMessagePinned( m_chatId, message_uuid ); // judged on Core's thread: the published pin may be a tap behind
}

void ChatMessageListModel::toggleReaction( const QUuid& message_uuid, const QString& emoji )
{
  m_client.sendChatMessageReaction( message_uuid, emoji );
}

void ChatMessageListModel::patchMessage( VNumber chat_id, const QUuid& message_uuid, const std::function<void( ChatMessage& )>& change, const QList<int>& roles )
{
  if( chat_id != m_chatId )
    return;

  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return; // not among the loaded rows -- the next history load reads the database, which already has the change

  change( m_messages[ row ] );

  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, roles );
}

QVariantList ChatMessageListModel::aggregatedReactions( const ChatMessage& message )
{
  struct EmojiTally
  {
    QString emoji;
    int count{ 0 };
    bool isOwn{ false };
    QDateTime firstReactedAt;
  };

  QList<EmojiTally> tallies;
  const QHash<VNumber, ChatMessageReaction>& reaction_by_reactor = message.reactions();
  for( auto it = reaction_by_reactor.cbegin(); it != reaction_by_reactor.cend(); ++it )
  {
    const ChatMessageReaction& reaction = it.value();
    auto tally = std::find_if( tallies.begin(), tallies.end(), [ &reaction ]( const EmojiTally& t ) { return t.emoji == reaction.emoji; } );
    if( tally == tallies.end() )
    {
      tallies.append( EmojiTally{ reaction.emoji, 0, false, reaction.timestamp } );
      tally = tallies.end() - 1;
    }
    ++tally->count;
    tally->isOwn = tally->isOwn || it.key() == ID_LOCAL_USER;
    if( reaction.timestamp.isValid() && ( !tally->firstReactedAt.isValid() || reaction.timestamp < tally->firstReactedAt ) )
      tally->firstReactedAt = reaction.timestamp;
  }

  // Oldest-first-reacted emoji first, a stable order that doesn't jump
  // around as counts change (WhatsApp's own chip order); the emoji string
  // breaks a tie so QHash iteration order never leaks into the UI.
  std::sort( tallies.begin(), tallies.end(), []( const EmojiTally& a, const EmojiTally& b )
  {
    if( a.firstReactedAt != b.firstReactedAt )
      return a.firstReactedAt < b.firstReactedAt;
    return a.emoji < b.emoji;
  } );

  QVariantList result;
  for( const EmojiTally& tally : std::as_const( tallies ) )
  {
    result.append( QVariantMap{
      { QStringLiteral( "emoji" ), tally.emoji },
      { QStringLiteral( "count" ), tally.count },
      { QStringLiteral( "isOwn" ), tally.isOwn },
    } );
  }
  return result;
}

void ChatMessageListModel::unpinCurrentMessage()
{
  m_client.unpinMessage( m_chatId );
}

void ChatMessageListModel::sendTypingIndicator( bool is_typing )
{
  m_client.sendTypingIndicator( m_chatId, is_typing ? ChatActivity::Typing : ChatActivity::Idle );
}

void ChatMessageListModel::sendRecordingIndicator( bool is_recording )
{
  m_client.sendTypingIndicator( m_chatId, is_recording ? ChatActivity::RecordingVoice : ChatActivity::Idle );
}

QStringList ChatMessageListModel::typingSenderDisplayNames() const
{
  return senderDisplayNamesDoing( ChatActivity::Typing );
}

QStringList ChatMessageListModel::recordingSenderDisplayNames() const
{
  return senderDisplayNamesDoing( ChatActivity::RecordingVoice );
}

QVariantList ChatMessageListModel::typingSenders() const
{
  QVariantList senders;
  for( VNumber sender_id : m_client.state().chats().currentlyTypingUsersInChat( m_chatId ) )
  {
    if( m_client.state().chats().chatActivityOf( m_chatId, sender_id ) != ChatActivity::Typing )
      continue;
    const User sender = m_client.state().users().findUser( sender_id );
    const QDateTime avatar_modified = sender.avatar().lastModified();
    senders.append( QVariantMap{ { QStringLiteral( "userId" ), sender_id },
                                 { QStringLiteral( "displayName" ), sender.profile().displayName() },
                                 { QStringLiteral( "colorHex" ), sender.profile().color() },
                                 { QStringLiteral( "avatarVersion" ), avatar_modified.isValid() ? avatar_modified.toMSecsSinceEpoch() : qint64( 0 ) } } );
  }
  return senders;
}

QStringList ChatMessageListModel::senderDisplayNamesDoing( ChatActivity activity ) const
{
  QStringList names;
  for( VNumber sender_id : m_client.state().chats().currentlyTypingUsersInChat( m_chatId ) )
  {
    if( m_client.state().chats().chatActivityOf( m_chatId, sender_id ) == activity )
      names << m_client.state().users().findUser( sender_id ).profile().displayName();
  }

  return names;
}

void ChatMessageListModel::notifySelectionRowChanged( const QUuid& message_uuid )
{
  const int row = rowForMessageId( message_uuid );
  if( row < 0 )
    return; // not currently loaded -- nothing on screen needs repainting

  const QModelIndex model_index = index( row );
  emit dataChanged( model_index, model_index, { IsSelectedRole } );
}

FileTransferState ChatMessageListModel::aggregateTransferState( const QHash<QUuid, PeerTransferState>& peer_states )
{
  if( peer_states.isEmpty() )
    return FileTransferState::Offered; // an attachment message whose transfer rows haven't arrived/been looked up yet -- Offered is the correct "nothing requested yet" default, never None (see FileTransferState's own doc comment on None only ever meaning "not found")

  // Lower rank = more attention-needing / less final; the lowest-ranked
  // entry present wins, so "every recipient Completed" is the only way
  // this can return Completed for a group send -- see this method's own
  // doc comment in the header.
  static const QHash<FileTransferState, int> c_stateRank = {
    { FileTransferState::Transferring, 0 },
    { FileTransferState::Requesting,   0 },
    { FileTransferState::Paused,       1 },
    { FileTransferState::Accepted,     2 },
    { FileTransferState::Offered,      3 },
    { FileTransferState::Failed,       4 },
    { FileTransferState::Canceled,     5 },
    { FileTransferState::Rejected,     6 },
    { FileTransferState::Completed,    7 },
    { FileTransferState::None,         8 },
  };

  FileTransferState best = FileTransferState::None;
  int best_rank = std::numeric_limits<int>::max();
  for( const PeerTransferState& peer_state : peer_states )
  {
    const int rank = c_stateRank.value( peer_state.state, 8 );
    if( rank < best_rank )
    {
      best_rank = rank;
      best = peer_state.state;
    }
  }
  return best;
}

QVariantMap ChatMessageListModel::pollVoterFields( VNumber user_id ) const
{
  const bool is_own = user_id == ID_LOCAL_USER;
  const User user = is_own ? m_client.state().users().localUser() : m_client.state().users().findUser( user_id );
  const QDateTime avatar_modified = user.avatar().lastModified();
  const QString display_name = is_own ? user.profile().displayName() : ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), user_id );
  return QVariantMap{ { QStringLiteral( "userId" ), QVariant::fromValue( user_id ) },
                      { QStringLiteral( "name" ), is_own ? tr( "You" ) : display_name },
                      { QStringLiteral( "avatarName" ), display_name }, // the avatar's initials: never "You"'s
                      { QStringLiteral( "color" ), user.profile().color() },
                      { QStringLiteral( "avatarVersion" ), avatar_modified.isValid() ? avatar_modified.toMSecsSinceEpoch() : qint64( 0 ) },
                      { QStringLiteral( "isOwn" ), is_own } };
}

QVariantMap ChatMessageListModel::pollRecordFields( VNumber user_id, const QUuid& user_uuid, const QString& name ) const
{
  const User local_user = m_client.state().users().localUser();
  const bool is_own = user_id == ID_LOCAL_USER || ( !user_uuid.isNull() && user_uuid == local_user.privateUuid() );
  const User user = is_own ? local_user : user_id != ID_INVALID ? m_client.state().users().findUser( user_id ) : m_client.state().users().findUserByUuid( user_uuid );
  // Their colour while they are known here; once gone, one their uuid -- or the name, all that is left of a voter -- always folds to.
  const QString color = user.isValid() ? user.profile().color()
                                       : ColorPalette::forUuid( !user_uuid.isNull() ? user_uuid : QUuid::createUuidV5( QUuid(), name ) );
  return QVariantMap{ { QStringLiteral( "userId" ), 0 }, // initials from the record's name: a picture may have changed or gone
                      { QStringLiteral( "name" ), is_own ? tr( "You" ) : name },
                      { QStringLiteral( "avatarName" ), name },
                      { QStringLiteral( "color" ), color },
                      { QStringLiteral( "avatarVersion" ), qint64( 0 ) },
                      { QStringLiteral( "isOwn" ), is_own } };
}

QVariantMap ChatMessageListModel::pollShownVoterFields( const ChatPoll& poll, VNumber user_id ) const
{
  const ChatPollVote vote = poll.vote( user_id );
  if( poll.isClosed() && poll.recordKnown() && !vote.name.isEmpty() )
    return pollRecordFields( user_id, QUuid(), vote.name );
  return pollVoterFields( user_id );
}

QVariantMap ChatMessageListModel::pollFields( const ChatMessage& message ) const
{
  // **Shown before voting** (WhatsApp): the counts never wait for the local user's vote.
  constexpr int c_avatarsShown = 3;
  const CoreStateChatFactsSource facts( m_client.state() );
  const VNumberSet electorate = SmartPollRules::electorateOf( message, facts );
  const ChatPoll poll = SmartPollRules::countedPoll( message, facts );
  const QList<int> counts = poll.counts();
  const int voter_count = poll.voterCount();
  const QList<quint8> mine = poll.vote( ID_LOCAL_USER ).answers;

  QVariantList answers;
  for( int i = 0; i < poll.answers().size(); ++i )
  {
    QVariantList voters;
    for( VNumber voter_id : poll.votersOf( i ).mid( 0, c_avatarsShown ) )
      voters.append( pollShownVoterFields( poll, voter_id ) );
    const int count = counts.value( i );
    answers.append( QVariantMap{ { QStringLiteral( "text" ), poll.answers().at( i ) },
                                 { QStringLiteral( "count" ), count },
                                 { QStringLiteral( "percent" ), voter_count > 0 ? qRound( 100.0 * count / voter_count ) : 0 },
                                 { QStringLiteral( "chosen" ), mine.contains( static_cast<quint8>( i ) ) },
                                 { QStringLiteral( "voters" ), voters } } );
  }
  return QVariantMap{ { QStringLiteral( "answers" ), answers },
                      { QStringLiteral( "multipleAnswers" ), poll.multipleAnswers() },
                      { QStringLiteral( "voterCount" ), voter_count },
                      { QStringLiteral( "closed" ), poll.isClosed() },
                      { QStringLiteral( "mayClose" ), SmartPollRules::closeRefusal( message ) == SmartPollRules::Refusal::None },
                      { QStringLiteral( "isOwn" ), message.senderId() == ID_LOCAL_USER },
                      { QStringLiteral( "awaitsMyVote" ), !poll.isClosed() && electorate.contains( ID_LOCAL_USER ) && mine.isEmpty() } };
}

QVariantMap ChatMessageListModel::invitationFields( const ChatMessage& message ) const
{
  const GroupInvitation& invitation = message.invitation();
  const bool is_own = message.senderId() == ID_LOCAL_USER;
  const User other = m_client.state().users().findUser( is_own ? message.groupId() : message.senderId() );

  QString state;
  if( is_own )
  {
    // The inviter: our own record says it.
    const QList<GroupInvitationRecord> records = m_client.state().users().findGroupByUuid( invitation.groupUuid ).pendingInvitations();
    const auto record = std::ranges::find( records, invitation.invitationId, &GroupInvitationRecord::invitationId );
    if( record != records.end() )
      state = GroupInvitationRecord::stateName( record->state );
    else if( other.isValid() && m_client.state().users().findGroupByUuid( invitation.groupUuid ).hasUser( other.id() ) )
      state = QStringLiteral( "accepted" ); // a closed record dropped long after: she is in
    // else: closed long ago, nothing left to say
  }
  else
  {
    const Group group = m_client.state().users().findGroupByUuid( invitation.groupUuid );
    const GroupAcceptance acceptance = m_client.state().chats().groupAcceptance( invitation.groupUuid );
    // Our own answer, or the inviter's "no longer valid", for this very
    // invitation: newer rows than the invitation, so loaded with it.
    std::optional<GroupInvitationAnswer::Answer> ours;
    bool no_longer_valid = false;
    for( const ChatMessage& row : m_messages )
    {
      if( !row.isInvitationAnswer() || row.invitationAnswer().invitationId != invitation.invitationId )
        continue;
      if( row.senderId() == ID_LOCAL_USER )
        ours = row.invitationAnswer().answer;
      else if( row.invitationAnswer().answer == GroupInvitationAnswer::Answer::NoLongerValid )
        no_longer_valid = true;
    }

    if( group.isValid() && group.hasUser( ID_LOCAL_USER ) )
      state = QStringLiteral( "member" );
    else if( acceptance.isValid() && acceptance.invitationId == invitation.invitationId )
      state = QStringLiteral( "joining" );
    else if( no_longer_valid )
      state = QStringLiteral( "noLongerValid" );
    else if( ours )
      state = *ours == GroupInvitationAnswer::Answer::Decline ? QStringLiteral( "declined" ) : QStringLiteral( "accepted" );
    else if( invitation.expiresAt.isValid() && invitation.expiresAt <= m_client.state().app().clockNow() ) // Core's clock, the one that refuses
      state = QStringLiteral( "expired" );
    else
      state = QStringLiteral( "pending" );
  }

  return {
    { QStringLiteral( "groupName" ), invitation.groupName },
    { QStringLiteral( "groupColor" ), invitation.groupColor },
    { QStringLiteral( "memberCount" ), static_cast<int>( invitation.memberCount ) },
    { QStringLiteral( "otherName" ), other.profile().displayName() },
    { QStringLiteral( "inviterIsContact" ), is_own || other.relationship() == User::Contact },
    { QStringLiteral( "isOwn" ), is_own },
    { QStringLiteral( "state" ), state },
  };
}

QString ChatMessageListModel::invitationAnswerLine( const ChatMessage& message ) const
{
  const GroupInvitationAnswer& answer = message.invitationAnswer();
  QString group_name = m_client.state().users().findGroupByUuid( answer.groupUuid ).name();
  if( group_name.isEmpty() )
  {
    // Not ours (declined, or never joined): the invitation row names it.
    const auto invitation = std::ranges::find_if( m_messages, [ &answer ]( const ChatMessage& row )
    {
      return row.isInvitation() && row.invitation().invitationId == answer.invitationId;
    } );
    if( invitation != m_messages.end() )
      group_name = invitation->invitation().groupName;
  }
  const QString sender_name = m_client.state().users().findUser( message.senderId() ).profile().displayName();
  const QString inviter_name = m_client.state().users().findUser( message.groupId() ).profile().displayName(); // our own answer: the private chat is the inviter's
  return ChatMessagePreview::invitationAnswerText( answer.answer, message.senderId() == ID_LOCAL_USER, sender_name, group_name, message.isAutoResponse(), inviter_name );
}

void ChatMessageListModel::answerPluginInvitation( const QUuid& message_uuid, bool accept )
{
  const auto it = std::ranges::find( m_messages, message_uuid, &ChatMessage::messageUuid );
  if( it == m_messages.end() || !it->isPluginInvitation() || it->senderId() == ID_LOCAL_USER )
    return;
  // A copy: the answer is a row of this list, inserted before Core is done
  // reading the invitation -- a reference into m_messages would dangle.
  const PluginInvitation invitation = it->pluginInvitation();
  if( m_answeringSessions.contains( invitation.sessionId ) )
    return; // one answer on its way already: a second tap sends nothing
  const QUuid inviter_uuid = m_client.state().users().findUser( it->senderId() ).privateUuid();
  m_answeringSessions.insert( invitation.sessionId );
  refreshPluginInvitationRows(); // the buttons wait
  m_client.answerPluginInvitation( inviter_uuid, invitation, accept, this, [ this, session_id = invitation.sessionId ]( std::pair<bool, bool> answer )
  {
    Q_UNUSED( answer ) // answered: the publication's relays repaint; not: the row reads Core's verdict now
    m_answeringSessions.remove( session_id );
    refreshPluginInvitationRows();
  } );
}

void ChatMessageListModel::clearAnswering()
{
  if( m_answeringSessions.isEmpty() )
    return;
  m_answeringSessions.clear();
  refreshPluginInvitationRows();
}

QVariantMap ChatMessageListModel::pluginInvitationFields( const ChatMessage& message ) const
{
  const PluginInvitation& invitation = message.pluginInvitation();
  const bool is_own = message.senderId() == ID_LOCAL_USER;
  // The private chat with the other side: for our own invitation the chat id is the invitee's user id.
  const User other = m_client.state().users().findUser( is_own ? message.groupId() : message.senderId() );
  const CoreStatePlugins& plugins = m_client.state().plugins();
  const std::optional<PluginManifest> manifest = plugins.findManifest( invitation.pluginId );
  const bool has_plugin = manifest && !manifest->mode( invitation.modeId ).id.isEmpty();
  const PluginSession record = plugins.session( invitation.sessionId );
  const QUuid local_uuid = m_client.state().users().localUser().privateUuid();

  // The answer row for this session in the chat: the other side's for our invitation, our own for a received one.
  std::optional<PluginInvitationAnswer::Answer> answer_row;
  for( const ChatMessage& row : m_messages )
  {
    if( !row.isPluginInvitationAnswer() || row.pluginInvitationAnswer().sessionId != invitation.sessionId )
      continue;
    if( ( row.senderId() == ID_LOCAL_USER ) != is_own )
      answer_row = row.pluginInvitationAnswer().answer;
  }
  const auto answer_word = []( PluginInvitationAnswer::Answer answer )
  {
    switch( answer )
    {
    case PluginInvitationAnswer::Answer::Accept: return QStringLiteral( "accepted" );
    case PluginInvitationAnswer::Answer::Decline: return QStringLiteral( "declined" );
    case PluginInvitationAnswer::Answer::Busy: return QStringLiteral( "busy" );
    case PluginInvitationAnswer::Answer::Unavailable: return QStringLiteral( "unavailable" );
    case PluginInvitationAnswer::Answer::NoMicrophone: return QStringLiteral( "noMicrophone" );
    case PluginInvitationAnswer::Answer::NumAnswers: break;
    }
    return QStringLiteral( "over" );
  };
  const bool expired = invitation.expiresAt.isValid() && invitation.expiresAt <= m_client.state().app().clockNow(); // Core's clock, the one that refuses

  QString state;
  if( record.isValid() )
  {
    const QUuid seat = is_own ? other.privateUuid() : local_uuid;
    const PluginInviteRecord* invite = record.findInvite( seat );
    const bool accepted = invite != nullptr && invite->state == PluginInviteRecord::State::Accepted;
    if( invite != nullptr && !accepted && !invite->isPending() )
      state = PluginInviteRecord::stateName( invite->state ); // declined, busy, unavailable, expired, replaced: the seat's own story
    else if( record.state == PluginSessionState::Active )
      state = QStringLiteral( "started" );
    else if( record.state == PluginSessionState::Suspended )
      state = QStringLiteral( "suspended" );
    else if( record.isEnded() )
      state = QStringLiteral( "over" );
    else if( accepted )
      state = QStringLiteral( "accepted" );
    else if( invite != nullptr && invite->isPending() )
      state = expired ? QStringLiteral( "expired" ) : QStringLiteral( "pending" );
    else
      state = QStringLiteral( "over" );
  }
  else if( answer_row && *answer_row == PluginInvitationAnswer::Answer::Accept )
    state = QStringLiteral( "over" ); // taken, its record gone (a live mode keeps none across a restart, and ended ones are pruned): no start can come for it
  else if( answer_row )
    state = answer_word( *answer_row );
  else if( is_own )
    state = QStringLiteral( "over" ); // the record is gone: nothing left to say
  else
    state = expired ? QStringLiteral( "expired" ) : QStringLiteral( "pending" ); // a record is made from the block on the answer

  // A mode that rings (a call): the row of a ring never taken is the
  // missed attempt BeeBEEP wrote, and this invitation collapses beside it
  // (pluginRowHidden()). "missed" is the invitee's fallback when none was
  // written -- the application closed while it rang, and a call keeps no
  // record across a restart. The inviter's unanswered ring stays
  // "expired", also once its record is gone.
  const bool rings = has_plugin && manifest->mode( invitation.modeId ).rings;
  if( rings )
  {
    const PluginInviteRecord* own_seat = record.isValid() ? record.findInvite( is_own ? other.privateUuid() : local_uuid ) : nullptr;
    const bool taken = ( own_seat != nullptr && own_seat->state == PluginInviteRecord::State::Accepted )
                       || ( answer_row && *answer_row == PluginInvitationAnswer::Answer::Accept );
    const bool record_gone_unanswered = !record.isValid() && !answer_row && expired;
    if( is_own && state == QLatin1String( "over" ) && record_gone_unanswered )
      state = QStringLiteral( "expired" );
    else if( !is_own && !taken && ( state == QLatin1String( "expired" ) || state == QLatin1String( "over" ) || state == QLatin1String( "busy" ) ) )
      state = QStringLiteral( "missed" );
    // A call this side wrote on the row did start here: over, whatever the answer rows still say.
    if( !record.isValid() && message.callLengthMsecs() )
      state = QStringLiteral( "over" );
  }

  // The way back to a session this side takes part in, from its card: Open while it runs and has a screen, Resume
  // while it is put aside. Never a ring's (its badge has its own), never someone else's game seen in a group, never
  // the side that shares its screen (it opens no screen of the session: its bar is its screen).
  const bool takes_part = record.isValid() && record.hasParticipant( local_uuid );
  const bool can_open = takes_part && has_plugin && !rings
                        && ( ( state == QLatin1String( "started" ) && !manifest->sessionScreenUrl.isEmpty()
                               && !plugins.isCapturingScreen( invitation.sessionId ) )
                             || state == QLatin1String( "suspended" ) );
  // The record while it is here; after a restart the row: a length, or a call BeeBEEP stopped during (-1).
  const std::optional<qint64> stored_length = record.isValid() ? std::nullopt : message.callLengthMsecs();
  const bool interrupted = rings && state == QLatin1String( "over" ) && stored_length && *stored_length < 0;
  const QString duration = !rings || state != QLatin1String( "over" ) ? QString()
                           : record.startedAtMsecs > 0 && record.endedAtMsecs >= record.startedAtMsecs ? DurationText::compact( record.endedAtMsecs - record.startedAtMsecs )
                           : stored_length && *stored_length >= 0 ? DurationText::compact( *stored_length ) : QString();
  const bool is_game = isInvitationToAGame( invitation );
  QVariantMap fields = {
    { QStringLiteral( "sessionId" ), invitation.sessionId.toString( QUuid::WithoutBraces ) },
    { QStringLiteral( "pluginId" ), invitation.pluginId },
    { QStringLiteral( "modeId" ), invitation.modeId },
    { QStringLiteral( "pluginName" ), invitation.pluginName },
    { QStringLiteral( "modeName" ), PluginShownName::mode( manifest, invitation.pluginId, invitation.modeId, invitation.modeName, QString() ) },
    { QStringLiteral( "otherName" ), other.profile().displayName() },
    { QStringLiteral( "seats" ), static_cast<int>( invitation.seats ) },
    { QStringLiteral( "isOwn" ), is_own },
    { QStringLiteral( "hasPlugin" ), has_plugin },
    { QStringLiteral( "storeUrl" ), invitation.storeUrl },
    { QStringLiteral( "isGame" ), is_game },
    // Who keeps the games off here, asked now and never saved with the row: "person", "administrator" (a domain too), or nobody.
    { QStringLiteral( "gamesOff" ), is_game && !is_own ? gamesOffHere() : QString() },
    { QStringLiteral( "hidden" ), !is_own && plugins.isInvitationSuppressed( invitation ) },
    { QStringLiteral( "canStartNow" ), is_own && plugins.canStartWithAccepted( invitation.sessionId ) },
    // Our answer on its way to Core: the buttons wait for it.
    { QStringLiteral( "answering" ), m_answeringSessions.contains( invitation.sessionId ) },
    { QStringLiteral( "state" ), state },
    { QStringLiteral( "canOpen" ), can_open },
    { QStringLiteral( "rings" ), rings },
    // The inviter shares its screen: the card says so in those words, and View rather than Accept.
    { QStringLiteral( "capturesScreen" ), has_plugin && manifest->mode( invitation.modeId ).capturesScreen },
    { QStringLiteral( "iconName" ), has_plugin ? manifest->mode( invitation.modeId ).iconName : QString() },
    // A ring that was taken, over: how long it lasted, while its record is here (a call keeps none across a restart).
    { QStringLiteral( "duration" ), duration },
    // The host's offer to continue a session this side lost: the card asks it in its own words, Continue or End.
    { QStringLiteral( "continues" ), invitation.continuesSession },
    // The app as this side's Apps tab names and draws it: empty when it is not here (the card falls back to its own words and icon).
    { QStringLiteral( "appName" ), has_plugin ? manifest->name : QString() },
    { QStringLiteral( "appIconUrl" ), has_plugin && !plugins.miniAppInfo( invitation.pluginId ).iconPng.isEmpty()
                                        ? MiniAppIconProvider::url( manifest->id, manifest->version ).toString() : QString() },
  };
  if( rings )
  {
    // A ring's row is a call badge: what it was, where it stands, and what a tap does.
    const bool answered_record_gone = !record.isValid() && answer_row && *answer_row == PluginInvitationAnswer::Answer::Accept;
    const bool taken = state == QLatin1String( "started" ) || ( state == QLatin1String( "over" ) && ( record.startedAtMsecs > 0 || answered_record_gone || stored_length ) );
    QString subtitle;
    if( state == QLatin1String( "pending" ) )
      subtitle = tr( "Ringing..." );
    else if( state == QLatin1String( "accepted" ) )
      subtitle = tr( "Connecting..." );
    else if( state == QLatin1String( "started" ) )
      subtitle = tr( "In progress" );
    else if( taken && interrupted )
      //: A call badge: a call cut short when BeeBEEP stopped.
      subtitle = tr( "Interrupted" );
    else if( taken && record.endReason == PluginSessionControlPayload::Reason::NoMicrophone )
      //: A call badge: the call ended at once, this computer's microphone did not start (%1 the other person's, below).
      subtitle = record.endedHere ? tr( "Your microphone could not start" ) : tr( "%1's microphone could not start" ).arg( other.profile().displayName() );
    else if( taken )
      subtitle = duration.isEmpty() ? tr( "Ended" ) : duration;
    else if( state == QLatin1String( "declined" ) )
      subtitle = is_own ? tr( "Declined" ) : tr( "You declined" );
    else if( state == QLatin1String( "busy" ) )
      subtitle = tr( "Busy" );
    else if( state == QLatin1String( "unavailable" ) )
      //: A call badge: %1 is who was called, %2 the plugin they lack.
      subtitle = is_own ? tr( "%1 does not have %2" ).arg( other.profile().displayName(), invitation.pluginName ) : tr( "Could not be answered here" );
    else if( state == QLatin1String( "noMicrophone" ) )
      //: A call badge: %1's computer has no microphone, so it answered by itself without ringing.
      subtitle = is_own ? tr( "%1 has no microphone" ).arg( other.profile().displayName() ) : tr( "No microphone found" );
    else if( state == QLatin1String( "missed" ) )
      subtitle = tr( "Missed" );
    else if( state == QLatin1String( "expired" ) )
      subtitle = is_own ? tr( "No answer" ) : tr( "Missed" );
    else
      subtitle = tr( "Ended" );
    const bool missed = !is_own && ( state == QLatin1String( "missed" ) || state == QLatin1String( "expired" ) );
    const bool can_return = state == QLatin1String( "started" ) && !manifest->sessionScreenUrl.isEmpty();
    fields.insert( QStringLiteral( "badgeTitle" ), PluginShownName::mode( manifest, invitation.pluginId, invitation.modeId, invitation.modeName, invitation.pluginName ) );
    fields.insert( QStringLiteral( "badgeSubtitle" ), subtitle );
    fields.insert( QStringLiteral( "badgeTone" ), taken ? QStringLiteral( "taken" ) : missed ? QStringLiteral( "missed" ) : QStringLiteral( "plain" ) );
    fields.insert( QStringLiteral( "tapAction" ), can_return ? QStringLiteral( "return" ) : missed && canCallBack( invitation.pluginId, invitation.modeId, other ) ? QStringLiteral( "callBack" ) : QString() );
    fields.insert( QStringLiteral( "otherId" ), QVariant::fromValue( other.id() ) );
  }
  return fields;
}

bool ChatMessageListModel::isInvitationToAGame( const PluginInvitation& invitation ) const
{
  if( invitation.category.has_value() )
    return *invitation.category == PluginManifest::Category::Game;
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( invitation.pluginId ); // an older sender did not say
  return manifest && manifest->category == PluginManifest::Category::Game;
}

QString ChatMessageListModel::gamesOffHere() const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  if( plugins.policy().locksGamesOff() )
    return QStringLiteral( "administrator" );
  return plugins.areGamesTurnedOff() ? QStringLiteral( "person" ) : QString();
}

bool ChatMessageListModel::canCallBack( const QString& plugin_id, const QString& mode_id, const User& other ) const
{
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( plugin_id );
  if( !manifest || manifest->mode( mode_id ).id.isEmpty() || !other.isValid() )
    return false;
  // **Only a mode that rings, and never one that captures the screen**: the sender names the mode, and calling back in a
  // screen share would offer our own screen to them.
  if( !manifest->mode( mode_id ).rings || manifest->mode( mode_id ).capturesScreen )
    return false;
  const auto of_mode = m_callBackVerdicts.constFind( { plugin_id, mode_id } );
  if( of_mode == m_callBackVerdicts.cend() )
    return false; // not answered yet: no Call back until Core says
  const auto verdict = of_mode->constFind( other.privateUuid() );
  if( verdict == of_mode->cend() )
    return false;
  return SmartPluginInvitePolicy::isInvitable( *verdict ) || SmartPluginInvitePolicy::isSentAsMissed( *verdict );
}

void ChatMessageListModel::askCallBackVerdicts()
{
  // The other sides of the rows that may offer Call back: a ring received, a missed attempt received.
  QList<QUuid> others;
  for( const ChatMessage& row : std::as_const( m_messages ) )
  {
    if( row.senderId() == ID_LOCAL_USER || !( row.isPluginInvitation() || row.isPluginMissedAttempt() ) )
      continue;
    const QUuid uuid = m_client.state().users().findUser( row.senderId() ).privateUuid();
    if( !uuid.isNull() && !others.contains( uuid ) )
      others.append( uuid );
  }
  const quint64 generation = ++m_callBackGeneration;
  if( others.isEmpty() )
  {
    m_callBackVerdicts.clear();
    return;
  }
  auto then = [ this, generation ]( const PluginInviteVerdicts& verdicts )
  {
    if( generation != m_callBackGeneration )
      return; // a newer ask is on its way, or the chat changed
    m_callBackVerdicts = verdicts;
    refreshPluginInvitationRows();
  };
  if( m_verdictAsk )
    m_verdictAsk( others, std::move( then ) );
  else
    m_client.askInviteVerdicts( others, this, std::move( then ) );
}

void ChatMessageListModel::setVerdictAsk( VerdictAsk ask )
{
  m_verdictAsk = std::move( ask );
}

void ChatMessageListModel::onPluginFactsChanged()
{
  refreshPluginInvitationRows();
  askCallBackVerdicts();
}

QString ChatMessageListModel::pluginInvitationAnswerLine( const ChatMessage& message ) const
{
  const PluginInvitationAnswer& answer = message.pluginInvitationAnswer();
  if( pluginRowHidden( message ) )
    return QString();
  QString plugin_name;
  QString mode_name;
  bool is_game = false;
  const auto invitation = std::ranges::find_if( m_messages, [ &answer ]( const ChatMessage& row )
  {
    return row.isPluginInvitation() && row.pluginInvitation().sessionId == answer.sessionId;
  } );
  if( invitation != m_messages.end() )
  {
    const PluginInvitation& sent = invitation->pluginInvitation();
    plugin_name = sent.pluginName;
    is_game = isInvitationToAGame( sent );
    mode_name = PluginShownName::mode( m_client.state().plugins().findManifest( sent.pluginId ), sent.pluginId, sent.modeId, sent.modeName, QString() );
  }
  else
  {
    // The invitation row not loaded (an older page): the host's record and the plugin's manifest name it, when here.
    const CoreStatePlugins& plugins = m_client.state().plugins();
    const PluginSession session = plugins.session( answer.sessionId );
    if( const std::optional<PluginManifest> manifest = session.isValid() ? plugins.findManifest( session.pluginId ) : std::nullopt )
    {
      plugin_name = manifest->name;
      mode_name = manifest->mode( session.modeId ).name;
      is_game = manifest->category == PluginManifest::Category::Game;
    }
  }
  const QString sender_name = m_client.state().users().findUser( message.senderId() ).profile().displayName();
  return ChatMessagePreview::pluginInvitationAnswerText( answer.answer, message.senderId() == ID_LOCAL_USER, sender_name, plugin_name, mode_name, is_game );
}

bool ChatMessageListModel::hasMissedAttemptRow( const QUuid& session_id ) const
{
  return std::ranges::any_of( m_messages, [ &session_id ]( const ChatMessage& row ) { return row.isPluginMissedAttempt() && row.pluginMissedAttempt().sessionId == session_id; } );
}

QVariantMap ChatMessageListModel::pluginMissedAttemptFields( const ChatMessage& message ) const
{
  const PluginMissedAttempt& attempt = message.pluginMissedAttempt();
  const bool is_own = message.senderId() == ID_LOCAL_USER;
  const User other = m_client.state().users().findUser( is_own ? message.groupId() : message.senderId() );
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( attempt.pluginId );
  const bool has_plugin = manifest && !manifest->mode( attempt.modeId ).id.isEmpty();
  // This side's own words for BeeBEEP's own plugins, the sender's for any other.
  const QString mode_name = PluginShownName::mode( manifest, attempt.pluginId, attempt.modeId, attempt.modeName, QString() );
  const bool can_call_back = !is_own && canCallBack( attempt.pluginId, attempt.modeId, other );
  // The call badge: the mode, then what became of the attempt -- the chat is the person's, the name is not repeated.
  QString subtitle = ChatMessagePreview::missedAttemptOutcomeText( attempt.reason(), is_own );
  QString title = mode_name.isEmpty() ? attempt.pluginName : mode_name;
  QString line = ChatMessagePreview::pluginMissedAttemptText( attempt.reason(), is_own, attempt.pluginName, mode_name );
  QString tap_action = can_call_back ? QStringLiteral( "callBack" ) : QString();
  QString action_text;
  if( !is_own && attempt.reason() == PluginMissedAttempt::Reason::NotAContact )
  {
    // A non-contact's attempt: it never rang. Its button adds them -- a call then calls anew; nothing is joined from the line.
    const UserFacts& facts = m_client.state().users().facts( other.id() );
    const QString name = other.profile().displayName();
    const bool rings = has_plugin && manifest->mode( attempt.modeId ).rings;
    const bool contact_now = facts.effectiveContact;
    const bool paused = other.isContactSuspendedByKeyChange();
    line = ChatMessagePreview::notAContactLineText( manifest, attempt, name, mode_name );
    title = line;
    subtitle = ChatMessagePreview::notAContactWhyText( manifest, attempt, name, !contact_now && !paused );
    if( paused )
    {
      tap_action = QStringLiteral( "verify" );
      //: The button of a non-contact's line when their security key changed: opens their details to verify them.
      action_text = tr( "Verify %1" ).arg( name );
    }
    else if( rings && !contact_now && can_call_back )
    {
      tap_action = QStringLiteral( "addAndCallBack" );
      action_text = tr( "Add to contacts and call back" );
    }
    else if( !contact_now && other.relationship() != User::Contact && other.isValid() )
    {
      tap_action = QStringLiteral( "addContact" );
      action_text = tr( "Add to contacts" );
    }
    else if( !rings || !can_call_back )
      tap_action.clear();
  }
  return {
    { QStringLiteral( "sessionId" ), attempt.sessionId.toString( QUuid::WithoutBraces ) },
    { QStringLiteral( "pluginId" ), attempt.pluginId },
    { QStringLiteral( "modeId" ), attempt.modeId },
    { QStringLiteral( "pluginName" ), attempt.pluginName },
    { QStringLiteral( "modeName" ), mode_name },
    { QStringLiteral( "otherName" ), other.profile().displayName() },
    { QStringLiteral( "otherId" ), QVariant::fromValue( other.id() ) },
    { QStringLiteral( "isOwn" ), is_own },
    { QStringLiteral( "reason" ), PluginMissedAttempt::reasonName( attempt.reason() ) },
    { QStringLiteral( "attemptAt" ), attempt.attemptAt },
    // The time the line shows: when they tried, by their clock -- not when the row arrived (a late one, hours later) nor the message's own.
    { QStringLiteral( "shownAt" ), attempt.attemptAt.isValid() && attempt.attemptAt.toMSecsSinceEpoch() > 0 ? attempt.attemptAt : message.timestamp() },
    { QStringLiteral( "writtenHere" ), message.isWrittenHere() },
    { QStringLiteral( "hasPlugin" ), has_plugin },
    { QStringLiteral( "iconName" ), has_plugin ? manifest->mode( attempt.modeId ).iconName : QString() },
    { QStringLiteral( "canCallBack" ), can_call_back },
    { QStringLiteral( "line" ), line },
    { QStringLiteral( "badgeTitle" ), title },
    { QStringLiteral( "badgeSubtitle" ), subtitle },
    { QStringLiteral( "badgeTone" ), is_own ? QStringLiteral( "plain" ) : QStringLiteral( "missed" ) },
    { QStringLiteral( "tapAction" ), tap_action },
    { QStringLiteral( "actionText" ), action_text }, // the button's own words, when it is not "Tap to call back"
  };
}

bool ChatMessageListModel::pluginRowHidden( const ChatMessage& message ) const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  // A ring with its missed attempt beside it, received or ours (the pager's after our undelivered invitation expired): one row, the attempt.
  if( message.isPluginInvitation() )
    return hasMissedAttemptRow( message.pluginInvitation().sessionId )
           || ( message.senderId() != ID_LOCAL_USER && plugins.isInvitationSuppressed( message.pluginInvitation() ) );
  // BeeBEEP's own Busy to a ring: the missed attempt beside it says it all.
  if( message.isPluginInvitationAnswer() && message.senderId() == ID_LOCAL_USER && hasMissedAttemptRow( message.pluginInvitationAnswer().sessionId ) )
    return true;
  // An answer to a ring: the ring's card says it ("Declined", "Busy"), never a line beside it.
  if( message.isPluginInvitationAnswer() )
  {
    const auto ring = std::ranges::find_if( m_messages, [ &message ]( const ChatMessage& row )
    {
      return row.isPluginInvitation() && row.pluginInvitation().sessionId == message.pluginInvitationAnswer().sessionId;
    } );
    const std::optional<PluginManifest> manifest = ring != m_messages.end() ? plugins.findManifest( ring->pluginInvitation().pluginId ) : std::nullopt;
    if( manifest && manifest->mode( ring->pluginInvitation().modeId ).rings )
      return true;
  }
  if( !message.isPluginInvitationAnswer() || message.senderId() != ID_LOCAL_USER || message.pluginInvitationAnswer().answer != PluginInvitationAnswer::Answer::Unavailable )
    return false;
  // Our own "unavailable" to an invitation this side never showed (the
  // rc policy): the invitation row suppressed, or never saved at all
  // and no record -- nothing is shown of it, the answer included.
  const auto invitation = std::ranges::find_if( m_messages, [ &message ]( const ChatMessage& row )
  {
    return row.isPluginInvitation() && row.pluginInvitation().sessionId == message.pluginInvitationAnswer().sessionId;
  } );
  if( invitation != m_messages.end() )
    return plugins.isInvitationSuppressed( invitation->pluginInvitation() );
  return !plugins.session( message.pluginInvitationAnswer().sessionId ).isValid();
}

void ChatMessageListModel::refreshPluginInvitationRows()
{
  for( int row = 0; row < m_messages.size(); ++row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( !message.isPluginInvitation() && !message.isPluginInvitationAnswer() && !message.isPluginMissedAttempt() )
      continue;
    const QModelIndex model_index = index( row );
    emit dataChanged( model_index, model_index, { PluginInvitationRole, PluginInvitationAnswerLineRole, PluginRowHiddenRole, PluginMissedAttemptRole } );
  }
}

void ChatMessageListModel::refreshPollRows()
{
  for( int row = 0; row < m_messages.size(); ++row )
  {
    if( !m_messages.at( row ).isPoll() )
      continue;
    const QModelIndex model_index = index( row );
    emit dataChanged( model_index, model_index, { PollRole } );
  }
}

void ChatMessageListModel::refreshInvitationRows()
{
  for( int row = 0; row < m_messages.size(); ++row )
  {
    const ChatMessage& message = m_messages.at( row );
    if( !message.isInvitation() && !message.isInvitationAnswer() )
      continue;
    const QModelIndex model_index = index( row );
    emit dataChanged( model_index, model_index, { InvitationRole, InvitationAnswerLineRole } );
  }
}

bool ChatMessageListModel::answerInvitation( const QUuid& message_uuid, bool accept )
{
  const auto it = std::ranges::find( m_messages, message_uuid, &ChatMessage::messageUuid );
  if( it == m_messages.end() || !it->isInvitation() || it->senderId() == ID_LOCAL_USER )
    return false;
  // A copy: the answer is a row of this list, inserted before Core is done
  // reading the invitation -- a reference into m_messages would dangle.
  const GroupInvitation invitation = it->invitation();
  // An answer sent repaints through Core's own signals; a refusal (expired
  // since the row was painted -- nothing times an expiry out) repaints
  // here, so the buttons give way to "expired".
  m_client.answerGroupInvitation( it->senderId(), invitation, accept, this, [ this ]( bool answered )
  {
    if( !answered )
      refreshInvitationRows();
  } );
  return true;
}
