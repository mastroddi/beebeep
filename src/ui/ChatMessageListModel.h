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

#ifndef MM_CHATMESSAGELISTMODEL_H
#define MM_CHATMESSAGELISTMODEL_H

#include "ChatActivity.h"
#include "ChatMessage.h"
#include "ChatTextSearch.h"
#include "CoreTypes.h"
#include "DefaultChatRefusal.h"
#include "FileTransferRecord.h"
#include "FileTransferState.h"
#include "VaultKind.h"
#include "PluginInviteVerdicts.h"
#include "SmartMessageChange.h"
#include "VNumberSet.h"
#include "WaitingMessages.h"

#include <QAbstractListModel>
#include <QColor>
#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>

#include <utility>

#include <functional>
#include <optional>

class AttachmentThumbnailCache;
class EmojiCatalog;
class CoreClient;
class User;

/**
 * @class ChatMessageListModel
 * @brief QML-facing message list for whichever one chat is currently open.
 *
 * A single instance, owned by src/app/Main.cpp like every other src/ui object this
 * project has built so far -- not a singleton, just the one conversation that can be
 * open at a time. Setting chatId resets the model and issues Core::requestChatHistory();
 * the answer arrives asynchronously via Core::chatHistoryLoaded(), guarded by the
 * request's own correlation id (see setChatId()'s own comment) so a stale reply arriving
 * after chatId changed again is safely ignored.
 *
 * Rows are kept newest-first (index 0 = newest) -- the QML side pairs
 * this with ListView.verticalLayoutDirection: ListView.BottomToTop, the
 * standard chat-UI idiom. DatabaseInterface::loadChatMessages() itself
 * returns a page in chronological (oldest-first) order despite its own
 * SQL query reading `ORDER BY timestamp DESC` -- it deliberately
 * `prepend()`s each row while iterating that descending result set,
 * reversing it back to oldest-first before returning (see its own inline
 * comment, "Maintain chronological order"). onChatHistoryLoaded() reverses
 * that page again on the way in, to land on this model's own newest-first
 * convention.
 *
 * A single upsertMessage() entry point, connected to
 * Core::chatMessageAdded() filtered to the current chatId, naturally
 * covers three cases at once with no special-casing: a message just sent
 * locally (sendMessage()), one just received, and a live delivery-state
 * update on an already-shown message of ours (chatMessageAdded() is
 * re-emitted on every receipt-state transition, not just on first
 * send/receive) -- reconciled by messageUuid().
 *
 * SenderDisplayNameRole/SenderColorHexRole resolve message.senderId()
 * against UserManager::findUser() fresh on every data() call (never
 * cached) -- for MessageBubble.qml's own per-sender name header in a
 * multi-person chat (see its own comment on why it's only shown there,
 * and never for the local user's own messages). Since resolving live
 * still means "whatever data() happens to be called with," not "whenever
 * the sender's own name/color actually changes,"
 * Core::userUpdated(sender_id) is separately wired to
 * refreshMessagesFromSender(), which re-emits dataChanged() for exactly
 * this pair of roles on every already-loaded row from that sender --
 * otherwise a peer's mid-conversation rename/recolor would sit stale in
 * every bubble already on screen until some unrelated event (a new
 * incoming message, a chat switch) happened to force a repaint.
 *
 * **Attachment/transfer roles**:
 * HasAttachmentRole/AttachmentFileNameRole/AttachmentFileSizeRole/AttachmentMimeTypeRole/
 * AttachmentIsVoiceMessageRole/AttachmentDurationMsRole/AttachmentContentHashRole read
 * straight off ChatMessage::attachment() (static, part of the wire payload already) --
 * the last three back MessageBubble.qml's own voice-note player branch
 * (AttachmentContentHashRole is VoicePlaybackController's own beecache.db lookup key,
 * since a Completed voice attachment's LocalPathRole is empty -- there is no real file
 * left on disk once vaulted). TransferStateRole/TransferBytesTransferredRole/
 * TransferTotalBytesRole/LocalPathRole are dynamic and looked up in m_transferPeerStates
 * instead -- fed by Core::fileTransferRecordChanged()/StateChanged()/
 * Progress()/RecordRemoved(), and seeded from a history page's own persisted rows by
 * Core::chatHistoryFileTransfersLoaded() (without it, every attachment loaded after a
 * restart read as Offered), aggregated across every known peer for a group send (see
 * aggregateTransferState()'s own doc comment). LocalPathRole backs MessageBubble.qml's
 * own image/video preview once TransferStateRole reaches Completed -- the first
 * non-empty localPath found across every known peer, since a group send's own localPath
 * (the local source file) is identical for every recipient regardless of that one being
 * ambiguous across recipients the way progress/state are. Bubble actions themselves
 * (accept/reject/pause/resume/cancel) go through fileTransferController, not this
 * model -- see FileTransferController's own class comment for why.
 *
 * **ForwardedFromDisplayNameRole** prefers a live `UserManager::findUser()` lookup by
 * `forwardedFromSenderId()` -- same "never cached" choice `SenderDisplayNameRole` makes,
 * so a forwarded sender's name stays current if this installation already knows them --
 * and falls back to `ChatMessage::forwardedFromSenderName()`'s own send-time snapshot
 * only when that lookup comes back empty (a sender this installation has never actually
 * met).
 *
 * **DayKeyRole** / **IsFirstMessageOfDayRole** back
 * `ConversationScreen.qml`'s WhatsApp-style "Today"/"Yesterday"/date
 * separator, rendered by `MessageBubble.qml` itself directly above a
 * bubble when `isFirstMessageOfDay` is true (`DateTimeFormat.js`'s
 * `formatDaySeparator()` turns `dayKey`'s raw ISO date into the human
 * label). **Deliberately not `ListView.section`**: an empirical probe
 * (a standalone `qml` scene with the exact same `BottomToTop`/newest-
 * first setup) showed `section.delegate`'s default "before the first item
 * of a new section, in model order" placement lands each label at the
 * *trailing* edge of its own day's block once the layout direction is
 * reversed -- visually one slot late, with a spurious extra label past
 * the newest message and none above the oldest one. Comparing each row to
 * its own next-older neighbor (`m_messages.at( row + 1 )`) sidesteps that
 * direction-dependent positioning entirely, and keeps every index-based
 * feature this class already has (`markMessagesReadBetween()`,
 * `indexOfMessage()`, multi-select) untouched -- no synthetic row is ever
 * inserted into `m_messages`, this is still purely a per-row display flag.
 * `IsFirstMessageOfDayRole` is true for the oldest currently-loaded row
 * unconditionally (nothing to compare against -- same honest "only one
 * page of history is ever loaded" limitation `messageInfo()`/
 * `indexOfMessage()` already document, so a chat scrolled further back
 * than what's paged in can show a day separator that repeats once more
 * history loads and reveals it was misplaced -- accepted, matching every
 * other page-boundary limitation this class has). `dayKeyForRow()` is the
 * same date string, looked up by row index rather than `QModelIndex`, for
 * the floating "sticky" pill `ConversationScreen.qml` shows while
 * actively scrolling (see its own doc comment).
 */
class ChatMessageListModel : public QAbstractListModel
{
  Q_OBJECT
  Q_PROPERTY( VNumber chatId READ chatId WRITE setChatId NOTIFY chatIdChanged )
  Q_PROPERTY( int unreadCount READ unreadCount NOTIFY unreadCountChanged )
  Q_PROPERTY( bool selectionActive READ isSelectionActive NOTIFY selectionChanged )
  Q_PROPERTY( int selectedCount READ selectedCount NOTIFY selectionChanged )
  Q_PROPERTY( bool replyActive READ isReplyActive NOTIFY replyChanged )
  Q_PROPERTY( QString replyPreviewText READ replyPreviewText NOTIFY replyChanged )
  Q_PROPERTY( QString replyPreviewIconName READ replyPreviewIconName NOTIFY replyChanged )
  Q_PROPERTY( QString replyPreviewSenderName READ replyPreviewSenderName NOTIFY replyChanged )
  Q_PROPERTY( QString replyPreviewSenderColor READ replyPreviewSenderColor NOTIFY replyChanged )
  Q_PROPERTY( bool editActive READ isEditActive NOTIFY editChanged )
  /** A send asked of Core and not answered yet: the composers' Send waits on it (sendFinished()). */
  Q_PROPERTY( bool sendPending READ isSendPending NOTIFY sendPendingChanged )
  Q_PROPERTY( QString editPreviewText READ editPreviewText NOTIFY editChanged )
  Q_PROPERTY( bool hasPinnedMessage READ hasPinnedMessage NOTIFY pinnedMessageChanged )
  Q_PROPERTY( QUuid pinnedMessageUuid READ pinnedMessageUuid NOTIFY pinnedMessageChanged )
  Q_PROPERTY( QString pinnedMessagePreviewText READ pinnedMessagePreviewText NOTIFY pinnedMessageChanged )
  Q_PROPERTY( QString pinnedMessagePreviewIconName READ pinnedMessagePreviewIconName NOTIFY pinnedMessageChanged )
  Q_PROPERTY( QStringList typingSenderDisplayNames READ typingSenderDisplayNames NOTIFY typingIndicatorChanged )
  Q_PROPERTY( QStringList recordingSenderDisplayNames READ recordingSenderDisplayNames NOTIFY typingIndicatorChanged )
  Q_PROPERTY( QVariantList typingSenders READ typingSenders NOTIFY typingIndicatorChanged )
  Q_PROPERTY( int unreadMentionCount READ unreadMentionCount NOTIFY unreadMentionCountChanged )
  Q_PROPERTY( QColor mentionColor READ mentionColor WRITE setMentionColor NOTIFY mentionColorsChanged )
  Q_PROPERTY( QColor mentionMeBackgroundColor READ mentionMeBackgroundColor WRITE setMentionMeBackgroundColor NOTIFY mentionColorsChanged )
  Q_PROPERTY( QColor linkColor READ linkColor WRITE setLinkColor NOTIFY linkColorChanged )
  Q_PROPERTY( bool canLoadOlderMessages READ canLoadOlderMessages NOTIFY olderMessagesChanged )
  Q_PROPERTY( bool loadingOlderMessages READ isLoadingOlderMessages NOTIFY olderMessagesChanged )
  Q_PROPERTY( bool olderMessagesFailed READ olderMessagesFailed NOTIFY olderMessagesChanged )
  Q_PROPERTY( bool reachedStart READ hasReachedStart NOTIFY olderMessagesChanged )
  Q_PROPERTY( QString searchText READ searchText WRITE setSearchText NOTIFY searchChanged )
  Q_PROPERTY( int searchMatchCount READ searchMatchCount NOTIFY searchChanged )
  Q_PROPERTY( int searchMatchPosition READ searchMatchPosition NOTIFY searchChanged )
  Q_PROPERTY( bool searchScanning READ isSearchScanning NOTIFY searchChanged )
  Q_PROPERTY( bool searchValid READ isSearchValid NOTIFY searchChanged )
  Q_PROPERTY( QColor searchMatchColor READ searchMatchColor WRITE setSearchMatchColor NOTIFY searchMatchColorChanged )
  /**
   * The open chat's line about its own messages waiting to be sent
   * (SmartWaitingLine over Core::waitingMessagesIn()): count, reason
   * ("networkDown", "outOfSight", "offline", or "" for no line), names (at
   * most two), others, offlineSince (one offline recipient's last
   * connection, else invalid). The sentence is the screen's; the facts and
   * the choice of one reason are not.
   */
  Q_PROPERTY( QVariantMap waitingLine READ waitingLine NOTIFY waitingLineChanged )

public:
  enum Role
  {
    TextRole = Qt::UserRole + 1,
    TimestampRole,
    IsOwnMessageRole,
    DeliveryStateRole,
    SenderIdRole,
    SenderDisplayNameRole,
    SenderColorHexRole,
    IsAutoResponseRole,
    IsTemporaryRole,
    MessageUuidRole,
    HasAttachmentRole,
    AttachmentFileNameRole,
    AttachmentFileSizeRole,
    AttachmentMimeTypeRole,
    AttachmentIsVoiceMessageRole,
    AttachmentDurationMsRole,
    AttachmentContentHashRole,
    TransferStateRole,
    TransferBytesTransferredRole,
    TransferTotalBytesRole,
    SenderIsLegacyRole,           /**< The message's sender is a BeeBEEP 5.x peer, reached through the bridge now or the last time: a failed download from it is not asked again (the bridge forgets an offer once downloaded). */
    TransferHeldByNameRole,       /**< Paused by the person at the other end, one recipient only: their name; empty otherwise, and a group's aggregate has none. */
    TransferRejectReasonRole,     /**< Rejected: the reason the reject named (FileTransferControlPayload::Reason as an int) -- on the Send side the recipient's, when there is exactly one (a private chat's, or every rejecting member naming the same one); on the Receive side this installation's own when it rejected on its own (no disk space, a refused file type); -1 otherwise. The bubble words it. */
    TransferRejectedByNameRole,   /**< Send side, Rejected by exactly one recipient: their name, for words such as "on Massimo's computer"; empty otherwise. */
    TransferSaveFailedFolderRole, /**< Failed on the Receive side because the download folder refused the arrived file: that folder, in the system's own separators; empty otherwise. The bubble words it. */
    TransferSourceChangedRole,    /**< Send side: at least one recipient's row ended because the person's original was edited after the offer (FileTransferControlPayload::Reason::SourceChanged): the bubble offers "Send the changed file". */
    LocalPathRole,
    IsSelectedRole,
    IsReplyRole,
    ReplyToMessageUuidRole,
    ReplyToSenderNameRole,
    ReplyToSenderColorRole,
    ReplyToTextExcerptRole,       /**< What the quote block shows: the original's text excerpt, or -- for a voice note or a file, whose excerpt is empty -- ChatMessagePreview::quotedAttachmentText() of its replyToAttachment() snapshot. */
    ReplyToAttachmentIconRole,    /**< The glyph beside that quote: "mic", "file", or empty (ChatMessagePreview::quotedAttachmentIconName()). */
    IsForwardedRole,
    ForwardedFromDisplayNameRole,
    IsImportantRole,
    IsPinnedRole,
    DayKeyRole,
    IsFirstMessageOfDayRole,
    ReactionsRole,    /**< A QVariantList of `{ emoji, count, isOwn }` maps, one per distinct emoji, oldest-first-reacted emoji first -- aggregated here in C++, never in QML; empty for a message nobody reacted to. */
    OwnReactionRole,  /**< The local user's own reaction on this message, or an empty string -- the highlighted pill entry / accent-bordered chip. */
    AttachmentWaveformRole,  /**< A voice note's bars as a QVariantList of ints (0-255), what VoiceWaveform.qml draws; empty when the sender shipped none. */
    SenderAvatarVersionRole, /**< The sender's avatar lastModified() in ms (0 for none) -- AvatarImage.qml's cache-busting avatarVersion for the voice bubble's avatar, live like SenderDisplayNameRole. */
    IsVoicePlayedRole,       /**< ChatMessage::isVoicePlayed() -- the voice bubble's mic badge color, see markVoicePlayed(). */
    InvitationRole,          /**< A group invitation's fields and derived state as a QVariantMap (invitationState()); empty for any other message. */
    InvitationAnswerLineRole, /**< An answer to an invitation as its one system line (ChatMessagePreview::standInText()); empty for any other message. */
    SystemLineRole,           /**< A line BeeBEEP itself wrote (ChatMessage::isSystemLine()) as styled text: HTML-escaped, a web address made a link; empty for any other message. */
    PluginInvitationRole,     /**< A plugin session invitation's fields and derived state as a QVariantMap (pluginInvitationFields()); empty for any other message. */
    PluginInvitationAnswerLineRole, /**< An answer to a plugin session invitation as its one line (ChatMessagePreview::pluginInvitationAnswerText()); empty for any other message. */
    PluginRowHiddenRole,      /**< True for a plugin invitation the rc policy suppresses and for this side's own answer to one -- the row draws as nothing at all; false for any other message. */
    DeliveredCountRole,       /**< How many recipients have this message, Delivered or Read (the local user never counted): the room's own message says it beside its time. Live, with DeliveryStateRole. */
    ReplyToUnavailableRole,   /**< A reply whose quotation could not be built (no author, no text, no attachment: the quoted uuid alone) -- the quote says "Message not available" instead of an empty block. */
    RichTextRole,             /**< The text of a message that needs styling, as rich text (richText()): HTML-escaped, each web address a link in linkColor(), each "@Name" of a group message bold in mentionColor(), a mention of the local user also on mentionMeBackgroundColor(), and -- while the message is among the search's matches -- the words found on searchMatchColor(); empty for any other message, which keeps the plain path (TextRole). */
    MentionsMeRole,           /**< ChatMessage::mentionsMe(): the message calls the local user. */
    IsEditedRole,             /**< ChatMessage::isEdited(): its sender changed its text -- the bubble says "edited" beside the time. */
    IsDeletedRole,            /**< ChatMessage::isDeleted(): deleted for everyone by its sender -- the bubble is the placeholder. */
    ReplyToDeletedRole,       /**< ChatMessage::isReplyToDeleted(): the message this reply quotes was deleted for everyone -- the quote says so. */
    PluginMissedAttemptRole,  /**< A missed attempt's fields, its line and Call back's data as a QVariantMap (pluginMissedAttemptFields()); empty for any other message. */
    AttachmentThumbnailUrlRole, /**< A picture attachment's `image://attachment/<hex>` once its thumbnail is in the AttachmentThumbnailCache -- what the bubble shows, whatever became of the file; empty until then, when none could be found or made, and for any other attachment. */
    AttachmentOpenPathRole,     /**< The file a click on the attachment opens (attachmentOpenPath()); empty when no such file exists any more -- the bubble says so instead of opening nothing. */
    AttachmentInVaultRole,      /**< A text, code or screenshot this side made and sent, with no file: opened in the app from the vault (attachmentVaultKind()) -- CodeViewerScreen, or AlbumScreen as an album of one. */
    AttachmentLastPathRole,     /**< Where the attachment's file was last known, whether or not it is still there (attachmentLastPath()) -- what "The file is no longer available" names. */
    AttachmentLastFolderRole,   /**< The folder of AttachmentLastPathRole while that folder still exists, empty otherwise -- what the dialog's "Show folder" opens. */
    IsCurrentSearchMatchRole, /**< The message is the search's current match -- the bubble's border. */
    PollRole,                 /**< A poll's answers, counts, voters and state as a QVariantMap (pollFields()) -- what PollCard.qml draws; empty for any other message. */
    DefaultChatPreviewRole,   /**< BEEP's preview of a message kept whole in its sender's private chat, as a QVariantMap: `kind`, `line` (ChatMessagePreview::defaultChatPreviewText()), `messageUuid`, `senderId`; empty for any other row. */
    SentToEveryoneRole,       /**< True for a message its sender sent to BEEP, kept here in the private chat with them (ChatMessage::isSentToEveryone()). */
    CodeRole,                 /**< A code message's block as a QVariantMap (codeFields()) -- what CodeBlock.qml draws; empty for any other message. */
    AttachmentReducedForBluetoothRole, /**< ChatMessageAttachment::reducedForBluetooth: a photo its sender reduced to fit Bluetooth -- the bubble says so under it, on both sides. */
    AlbumIdRole,              /**< The album this photo or video is shown in: its oldest member's uuid; null when the row is in none (recomputeAlbums()). Also set on a hidden member (AlbumHiddenRole). */
    AlbumIndexRole,           /**< The row's place in its album, 0 for the oldest (the order picked); -1 when in none, or hidden. */
    AlbumSizeRole,            /**< How many photos and videos its album holds; 0 when in none. */
    AlbumItemsRole,           /**< On an album's first member only: its first c_albumTilesShown members as QVariantMaps (albumItems()) -- the grid's tiles; empty on every other row. */
    AlbumDeliveryStateRole,   /**< On an album's first member only: the least advanced ChatMessage::ReceiptState of its members, Failed first -- the album's one tick; -1 on every other row. */
    AlbumTimestampRole,       /**< On an album's first member only: its newest member's timestamp -- the album's one time; invalid on every other row. */
    AlbumHiddenRole,          /**< A photo or video deleted for everyone (ChatMessage::wasPhotoOrVideo()) in a run with one left: drawn as nothing, as WhatsApp -- the album shows one fewer, two with one deleted are a plain photo. */
    AlbumReducedForBluetoothRole, /**< On an album's first member only: whether any member was reduced to fit Bluetooth -- the album's one "Reduced for Bluetooth" line under its grid, as its one time and one tick; false on every other row. */
    PresentationRole,         /**< How the bubble presents the message, a Presentation value (presentationOf()): the one place that decides it. */
    EmojiCountRole,           /**< Behind PresentationRole's LargeEmoji: how many emoji, 1 to EmojiOnlyText::c_maxCounted -- which size; 0 for any other presentation. */
    SenderOriginRole,         /**< Who wrote a row no user did: "stranger" (a person over Bluetooth, a session key), "venue" (a business, an authorised key); "" for a row with a user sender (ChatMessage::publicSender()). */
    SenderFingerprintRole,    /**< A stranger's or a venue's key as its short fingerprint, only when its name alone could mislead -- it is empty, or a user here has that display name (publicSenderFingerprintShown()); "" otherwise. */
    IsCallForHelpRole,        /**< A call for help (ChatMessage::isCallForHelp()): shown apart, a stranger's or a contact's. */
    IsSenderTimeUncheckedRole, /**< A venue's authorisation whose time could not be judged, the clock not trusted when it came. */
  };

  /**
   * @brief How a message is presented: the one place that decides it, read by the bubble through PresentationRole.
   *
   * **One role, not one flag per look**: a large emoji and, later, a
   * sticker both drop the bubble's background, and each new look is one
   * more value here, never one more role the bubble combines.
   * Values are local, never on the wire or stored; QML mirrors them.
   */
  enum class Presentation
  {
    Normal = 0,     /**< The text in its bubble. */
    LargeEmoji = 1  /**< A text made only of emoji, larger, with no bubble behind it (EmojiCountRole says how large). */
  };

  /** @brief How many photos or videos in a row, one sender, make an album; one stays a plain photo (as WhatsApp). */
  static constexpr int c_albumMinSize = 2;

  /** @brief How many tiles an album's grid shows: 2 x 2, "+N" over the last when there are more. */
  static constexpr int c_albumTilesShown = 4;

  /** @brief The lines a code block shows in the chat; the viewer shows the rest. */
  static constexpr int c_codeBlockLines = 12;

  /**
   * @brief Constructs the model with no chat open yet.
   * @param client What the model reads and changes of Core through; must outlive this model.
   * @param parent Optional QObject parent.
   */
  explicit ChatMessageListModel( CoreClient& client, QObject* parent = nullptr );

  /**
   * @brief Gives the model the cache its picture thumbnails go into -- the one AttachmentImageProvider serves.
   *
   * **The model keeps every picture's thumbnail**: for each picture row
   * it asks Core for the stored one (Core::requestAttachmentThumbnail());
   * when none is stored, it makes one from the file -- off the GUI thread,
   * AttachmentThumbnailMaker -- as soon as a complete file is known (the
   * sender's at once, the receiver's once Completed, an older row's while
   * its file is still there) and stores it (Core::storeAttachmentThumbnail()).
   * Without a cache (nullptr, the default) no thumbnail is asked or made
   * and AttachmentThumbnailUrlRole stays empty.
   * @param cache Must outlive this model; nullptr turns it off.
   */
  void setAttachmentThumbnailCache( AttachmentThumbnailCache* cache );

  /**
   * @brief The catalog that says which text is made only of emoji; without one (nullptr, the default) every message is Presentation::Normal.
   * @param catalog Must outlive this model; nullptr turns large emoji off.
   */
  void setEmojiCatalog( const EmojiCatalog* catalog );

  /**
   * @brief Whether a message made only of emoji is presented larger: the person's "Large emoji" switch (EmojiController::largeEmoji()).
   *
   * Every row's presentation is repainted at once when it changes.
   */
  void setLargeEmoji( bool large );

  [[nodiscard]] inline VNumber chatId() const noexcept;

  /**
   * @brief Returns the currently open chat's own unread-message count.
   *
   * Backs the "N messages to read" jump chip --
   * reuses
   * `Core::unreadCounts()`/`unreadCountChanged()`
   * verbatim, the exact same resident
   * cache/signal `ChatListModel`'s own per-row
   * badge already reads
   * (`ChatListDelegate.qml`), no new counting
   * logic. Seeded on every genuine
   * `setChatId()` switch, kept live from then
   * on by a `Core::unreadCountChanged()`
   * connection filtered to the currently open
   * chat -- see the constructor.
   */
  [[nodiscard]] inline int unreadCount() const noexcept;

  /**
   * @brief The open chat's count of unread messages that mention the local user -- Core::unreadMentionCounts(), kept live like unreadCount().
   *
   * Backs the conversation's "@" chip: shown while it is above 0.
   */
  [[nodiscard]] inline int unreadMentionCount() const noexcept;

  /**
   * @brief Returns the row index of the oldest currently-loaded unread message that mentions the local user, or -1 if none.
   *
   * The "@" chip's jump, as indexOfOldestUnreadMessage() is the unread
   * chip's -- with the same limit: a mention older than the page loaded is
   * not found (-1), no older page being asked for.
   */
  [[nodiscard]] Q_INVOKABLE int indexOfOldestUnreadMention() const;

  /** @brief The colour of a "@Name" in RichTextRole -- set from the theme by ConversationScreen.qml. */
  [[nodiscard]] inline QColor mentionColor() const noexcept;
  /** @brief Sets mentionColor(); every row's RichTextRole is told. */
  void setMentionColor( const QColor& color );

  /** @brief The background of a mention of the local user in RichTextRole -- set from the theme by ConversationScreen.qml. */
  [[nodiscard]] inline QColor mentionMeBackgroundColor() const noexcept;
  /** @brief Sets mentionMeBackgroundColor(); every row's RichTextRole is told. */
  void setMentionMeBackgroundColor( const QColor& color );

  /** @brief The colour of a web address made a link in RichTextRole -- set from the theme by ConversationScreen.qml. */
  [[nodiscard]] inline QColor linkColor() const noexcept;
  /** @brief Sets linkColor(); every row's RichTextRole is told. */
  void setLinkColor( const QColor& color );

  // Search inside the open chat

  /** @brief What the search banner holds, as typed. */
  [[nodiscard]] inline const QString& searchText() const noexcept;

  /**
   * @brief Sets the search banner's text: the search in progress is cancelled, and a valid text is searched after a pause.
   *
   * Every change cancels what the old text asked for (Core::cancelChatSearch())
   * and forgets its matches. Once the text is valid (ChatTextSearch: three
   * characters at least), c_searchPauseMs after the last change the search
   * starts: **at once** on the rows loaded, newest first, by
   * ChatHistorySearch::matches() and the senders Core says match -- the
   * newest found becomes the current match and searchMatchLoaded() carries
   * its row; **then** Core::requestChatSearch() reads the stored history
   * older than the oldest loaded row, whose batches append to the matches.
   * **Deliberately a pause**: each key would otherwise start a read of the
   * whole history, cancelled by the next.
   * @param text The banner's text; empty closes the search.
   */
  void setSearchText( const QString& text );

  /** @brief How many matches are known: the loaded rows' and every batch the history read has sent so far. */
  [[nodiscard]] inline int searchMatchCount() const noexcept;

  /** @brief The current match's place among them, 1 for the newest; 0 when there is none. */
  [[nodiscard]] inline int searchMatchPosition() const noexcept;

  /** @brief Whether more matches may still come: the pause before a search, or the stored history still being read. */
  [[nodiscard]] inline bool isSearchScanning() const noexcept;

  /** @brief Whether the text is long enough to be searched (ChatTextSearch::isValid()) -- below that the banner says nothing. */
  [[nodiscard]] bool isSearchValid() const;

  /**
   * @brief Moves to the next older (older true) or newer match and shows it: searchMatchLoaded() carries its row.
   *
   * No wrapping: at the oldest or the newest known match nothing moves.
   * A match not loaded is loaded with everything newer than it --
   * Core::requestChatHistoryUntil(), one round trip, the page landing at
   * the old end like a scrolled one; when an older page is already in
   * flight its answer is waited for first. -1 when the message is not
   * there after all (deleted meanwhile) or the page fails.
   */
  Q_INVOKABLE void goToSearchMatch( bool older );

  /** @brief The fill behind a word the search found, in RichTextRole -- set from the theme by ConversationScreen.qml. */
  [[nodiscard]] inline QColor searchMatchColor() const noexcept;
  /** @brief Sets searchMatchColor(); every row's RichTextRole is told. */
  void setSearchMatchColor( const QColor& color );

  /**
   * @brief Returns the row index of the oldest currently-loaded, received-and-unread message, or -1 if none.
   *
   * Backs the "N messages to read" banner's own tap-to-jump
   * action -- QML calls this, then `ListView::positionViewAtIndex()`
   * on the result, mirroring markMessagesReadBetween()'s own split
   * (QML owns the `ListView` call, this model owns deciding which
   * row). "Oldest" means the highest row index -- this model's own
   * newest-first convention (index 0 = newest). Own messages are
   * skipped (never unread, see markMessagesReadBetween()'s own
   * reasoning). **A -1 result does not mean unreadCount() is 0** --
   * it can also mean the oldest unread message hasn't been paged
   * into m_messages yet; loadUntilOldestUnread() is the jump that
   * reads older pages until it is.
   */
  [[nodiscard]] Q_INVOKABLE int indexOfOldestUnreadMessage() const;

  /** @brief Whether every unread message of the chat is loaded and no older than row: with the newest one on screen and row the oldest, all are in view. */
  [[nodiscard]] Q_INVOKABLE bool isEveryUnreadUpTo( int row ) const;

  /**
   * @brief Loads older pages until the oldest unread message is among the rows, then announces its row -- the "N messages to read" chip's jump.
   *
   * The unread rows loaded are counted against unreadCount(): while fewer
   * are here than Core counts, the oldest unread is further back and an
   * older page is asked for (fetchMore()), page after page. Once they
   * match, the start of the conversation is reached, or a page fails,
   * oldestUnreadMessageLoaded() carries indexOfOldestUnreadMessage() --
   * at once when nothing has to be loaded. QML then positions the view;
   * the row is this model's to find, the scroll the view's to do.
   */
  Q_INVOKABLE void loadUntilOldestUnread();

  /**
   * @brief Brings message_uuid among the rows, loading the page that reaches it when it is older than what is loaded, then announces its row -- BEEP's "More..." on the chat it opens, a tap on a reply's quote or on the pinned-message bar.
   *
   * **The search's own seek**: the same page asked of the database
   * (Core::requestChatHistoryUntil()), the same wait for a page already
   * in flight; messageShown() carries the row, -1 when the message is
   * not in this chat any more. A search's next match waits for it.
   */
  Q_INVOKABLE void showMessage( const QUuid& message_uuid );

  /**
   * @brief Sends code to the open chat -- the code screen's Send (Core::sendCode()), answered by sendFinished( "code", ... ).
   *
   * The refusal words: "textOnly" (BEEP takes none), "refused". Nothing
   * goes while sendPending().
   */
  Q_INVOKABLE void sendCode( const QString& code, const QString& language );

  /**
   * @brief Replaces the text of the own code message message_uuid -- the code screen's Save (Core::editChatMessage(), judged there as any edit; the kind and the language stay).
   *
   * Answered at once by sendFinished( "edit", ... ): empty when asked,
   * "refused" for a blank text.
   */
  Q_INVOKABLE void editCode( const QString& message_uuid, const QString& code );

  /**
   * @brief Whether an older page can be asked for: the first page is in, the start of the conversation is not reached, and an oldest stored row exists to page from.
   *
   * QAbstractItemModel's own contract, for the invalid parent only (a flat
   * list). True while a page is in flight too: it says there is more, not
   * that a request would start now.
   */
  [[nodiscard]] bool canFetchMore( const QModelIndex& parent ) const override;

  /**
   * @brief Asks for the page older than the oldest loaded row -- Core::requestChatHistory() with that row's id as the cursor, c_historyPageSize rows.
   *
   * One older request at a time (m_pendingOlderRequestId, apart from the
   * first page's id, so a chat switch mid-page is still told apart); a
   * second call while one is in flight does nothing, unless the one in
   * flight has failed (olderMessagesFailed(): the retry). The page is
   * appended at the old end when it arrives, never a reset, so the view
   * keeps what it shows; a page shorter than asked marks the start reached.
   * A page with no answer in c_olderPageTimeoutMs is reported failed; a
   * late answer still lands.
   */
  void fetchMore( const QModelIndex& parent ) override;

  /** @brief fetchMore() for QML, which has no QModelIndex to pass -- the view at its top, and the "Try again" of a failed page. */
  Q_INVOKABLE void loadOlderMessages();

  /** @brief canFetchMore() for the invalid parent, as a property. */
  [[nodiscard]] bool canLoadOlderMessages() const;

  /** @brief Whether an older page is in flight -- the busy indicator above the oldest row. */
  [[nodiscard]] inline bool isLoadingOlderMessages() const noexcept;

  /** @brief Whether the last older page asked for got no answer in time -- the retry line above the oldest row. Cleared by the next request. */
  [[nodiscard]] inline bool olderMessagesFailed() const noexcept;

  /** @brief Whether nothing older than the oldest loaded row exists: a page came back shorter than asked -- "Start of the conversation". */
  [[nodiscard]] inline bool hasReachedStart() const noexcept;

  /** @brief The test's own: how long fetchMore() waits for a page before reporting it failed (c_olderPageTimeoutMs otherwise, ten seconds a test cannot wait). */
  void setOlderPageTimeoutMs( int msecs );

  /**
   * @brief Switches to a different chat: clears current rows and requests a fresh history page. A no-op if new_chat_id already equals the current chatId().
   *
   * No longer marks anything Read as a side effect -- the old unconditional
   * Core::markChatRead() call here is gone, superseded by per-message
   * visibility tracking (QML-side) and an explicit "mark all as read"
   * action. Re-entering an already-open chat (e.g. ConversationScreen.qml
   * re-mounting for the same chat) is therefore a genuine no-op now --
   * there is nothing left here that still needed to run on every re-entry
   * the way markChatRead() once did. Any history reply for a request issued
   * before a genuine chat switch is discarded on arrival (its request id no
   * longer matches m_pendingHistoryRequestId).
   */
  void setChatId( VNumber new_chat_id );

  /** @brief How Call back's verdicts are asked of Core: CoreClient::askInviteVerdicts() for the uuids, then on this thread. */
  using VerdictAsk = std::function<void( const QList<QUuid>& user_uuids, std::function<void( const PluginInviteVerdicts& )> then )>;
  /** @brief The test seam: the verdicts' ask (answers in any order); by default CoreClient's. */
  void setVerdictAsk( VerdictAsk ask );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  /**
   * @brief Sends text to the currently open chat via Core::sendChatMessage().
   *
   * On the model rather than a separate controller: the model already
   * owns "which chat is this" state, and the action is intrinsically tied
   * to it. No optimistic append needed -- sendChatMessage() itself emits
   * chatMessageAdded(), which flows through upsertMessage() the same as
   * any incoming message would.
   *
   * **Reply-to**: if replyActive() is true, this send carries whatever
   * startReply() set up as its reply-to reference, then clears it --
   * sending while that banner is up sends a reply referencing that
   * message. No separate parameter for this on purpose: the banner itself
   * *is* the reply-mode flag, QML never needs to track or pass it
   * alongside the text.
   *
   * **Asked of Core, answered by sendFinished( "message", refusal )**:
   * the row arrives first, by chatMessageAdded(), in the same turn.
   * Nothing goes while sendPending(): Enter pressed twice before the
   * answer sends once. While editing, the text replaces the edited
   * message's and sendFinished( "edit", ... ) comes at once.
   *
   * **The draft goes with it**: the chat's draft is cleared on the answer
   * (Core::setChatDraft() with no text), not left to the composer
   * emptying a moment later -- only when the message was sent. **A
   * refusal keeps everything**: the draft, the reply, and the composer's
   * text, which the composer clears only on an empty answer, so the
   * writer can send it again (the room refuses a message with nobody in
   * it to receive it).
   * @param text The text to send.
   * @param mention_hints The user ids picked in the composer's "@" list: in a group they tell apart two members with one name (Core::sendChatMessage()); the text decides who is mentioned.
   */
  Q_INVOKABLE void sendMessage( const QString& text, const QVariantList& mention_hints = QVariantList() );

  /**
   * @brief Sends the preset message preset_id to the currently open chat, as a message of its own -- the composer's picker.
   *
   * Core::sendPresetMessage(), judged as Send: the same refusal words as
   * sendMessage(). **Nothing of the composer is touched**: not its text,
   * not the draft, not a reply being written -- a preset is not what the
   * user was writing, and the picker inserts instead while a reply or an
   * edit is open.
   * Answered by sendFinished( "preset", ... ), sendMessage()'s words,
   * "refused" also for an unknown preset.
   * @param preset_id The preset message's id (PresetMessageListModel).
   */
  Q_INVOKABLE void sendPresetMessage( VNumber preset_id );

  /**
   * @brief Who the composer's "@" list offers in the open chat for query, the text typed after the "@": "@all" first, then the members by name.
   *
   * A group's only: empty for a private chat and the room, where an "@"
   * stays text. The local user is never offered. A member matches when
   * their name, or a word of it, starts with query, ignoring case; "@all"
   * matches its own word and its translation ("@tut" finds it in
   * Italian), and is always inserted as the one untranslated word.
   * @param query What follows the "@" up to the caret; empty offers everyone.
   * @return One map per row: `userId` (0 for "@all"), `name` (what the pick inserts after the "@"), `isEveryone`.
   */
  [[nodiscard]] Q_INVOKABLE QVariantList mentionCandidates( const QString& query ) const;

  /**
   * @brief The draft of the chat just opened -- what ConversationScreen.qml puts back into its composer when it loads.
   *
   * Its reply target is given back by the model itself once the history
   * arrives (onChatHistoryLoaded()), if that message is among the loaded
   * rows; dropped silently otherwise.
   */
  [[nodiscard]] Q_INVOKABLE QString draftText() const;

  /**
   * @brief Records the composer's text of chat_id as its draft -- ConversationScreen.qml's onTextChanged.
   *
   * **The chat is named, not assumed to be chatId()**: a screen being
   * replaced may still report a change after the next one retargeted this
   * model, and its text must not land in the new chat. For the open chat
   * the reply goes with the text (the one in progress, or the draft's own
   * while the history that restores it is still loading); for another
   * chat its draft's reply target is kept as it was.
   * @param chat_id The chat whose composer changed.
   * @param text The composer's whole text; blank clears the draft.
   */
  Q_INVOKABLE void saveDraft( VNumber chat_id, const QString& text );

  /** @brief Writes chat_id's draft now rather than after the debounce -- ConversationScreen.qml calls it as the screen goes, Core::flushChatDraft(). */
  Q_INVOKABLE void flushDraft( VNumber chat_id );

  /**
   * @brief Marks Read, through Core::markMessageRead(), the received messages of the rows in view not read yet.
   *
   * QML says which rows are in view (`ListView` geometry); which of them need marking, and asking Core for each, is here.
   * **Deliberately both ends**: a row below the view -- arrived while the person reads higher up, or passed over by a jump --
   * was not seen, and marking it would tell its sender "Read". What stays unread so is anywhere in the chat, not only its
   * oldest part: whoever counts goes row by row. A negative oldest or an empty model does nothing; an index past the rows is
   * brought back to them.
   * @param newest_visible_index Lowest row index in view (0 is the newest message).
   * @param oldest_visible_index Highest row index in view.
   */
  Q_INVOKABLE void markMessagesReadBetween( int newest_visible_index, int oldest_visible_index );

  /**
   * @brief The view moves under the person's hand and shows these rows now: they, and the ones between them and the rows it showed at the call before, were passed.
   *
   * What one scrolls past counts as read, as in WhatsApp and Telegram; marked when the view rests, markPassedMessagesRead().
   * **Held by uuid**: a message that arrives meanwhile, or an older page, moves every row. An index out of the rows changes nothing.
   * @param newest_visible_index Lowest row index in view (0 is the newest message).
   * @param oldest_visible_index Highest row index in view.
   */
  Q_INVOKABLE void noteRowsPassed( int newest_visible_index, int oldest_visible_index );

  /** @brief A movement begins or has ended: the rows in view next are not joined to the last ones, a jump may be between them. */
  Q_INVOKABLE void endPassing();

  /** @brief Marks Read, one by one as markMessagesReadBetween(), what was passed since the last call, and forgets it. */
  Q_INVOKABLE void markPassedMessagesRead();

  /** @brief Forgets what was passed, marking nothing: the chat is not looked at any more. */
  Q_INVOKABLE void forgetPassedMessages();

  /**
   * @brief Marks every currently-unread message in the open chat as Read, via Core::markChatRead().
   *
   * The explicit "mark all as read" action -- the user-triggered
   * counterpart to markMessagesReadBetween()'s own scroll-driven
   * marking, for whatever a visibility pass hasn't reached yet (or
   * never will, e.g. a chat left scrolled up). A thin passthrough, same
   * shape as sendMessage(): the model already owns "which chat is
   * this", `Core::markChatRead()` itself already no-ops safely on
   * `ID_INVALID`/`ID_LOCAL_USER`, and the real effect (messages
   * flipping to Read, `unreadCountChanged()`) surfaces asynchronously
   * through the same `Core` signals this model already listens to --
   * nothing further to do here once the call is made.
   */
  Q_INVOKABLE void markAllRead();

  /**
   * @brief Returns one message's own display text/sender plus a per-recipient delivery/read breakdown, for MessageInfoScreen.qml.
   *
   * Reads existing Core data: ChatMessage::recipientInfo() already
   * tracks everything needed per recipient, this just resolves each
   * recipientId's own display name/color live against
   * UserManager::findUser() (same "never cached" choice
   * SenderDisplayNameRole/SenderColorHexRole already make, see this
   * class's own doc comment) and packages it as a QVariantMap for QML,
   * the same shape ChatListModel::groupAsMap() already establishes.
   * `recipients` is sorted by display name for a stable read --
   * ChatMessage::recipients() itself is a VNumberSet (QSet-backed, no
   * defined iteration order). Returns an empty map if message_uuid
   * isn't among the currently loaded rows (only one page of history is
   * ever loaded, see indexOfOldestUnreadMessage()'s own doc comment on
   * that same limitation) -- QML must treat that the same way it
   * already treats groupAsMap()'s own empty-map case.
   * @param message_uuid The message to describe.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap messageInfo( const QUuid& message_uuid ) const;

  /** @brief The open chat's waiting line -- see the waitingLine property. */
  [[nodiscard]] QVariantMap waitingLine() const;

  /** @brief "Send again" on an own message not delivered: Core::sendChatMessageAgain(); the bubble's state follows its receipts. */
  Q_INVOKABLE void sendMessageAgain( const QUuid& message_uuid );

  /** @brief The names of the recipients message_uuid was not delivered to (Failed), by name -- what "Not delivered" says. Empty for a row not loaded. */
  [[nodiscard]] Q_INVOKABLE QStringList notDeliveredNames( const QUuid& message_uuid ) const;

  /** @brief Whether multi-select mode is currently active -- true whenever selectedCount() > 0. Backs ConversationScreen.qml's own bottom action bar visibility. */
  [[nodiscard]] inline bool isSelectionActive() const noexcept;

  /** @brief How many messages are currently selected -- 0 when selectionActive() is false. */
  [[nodiscard]] inline int selectedCount() const noexcept;

  /**
   * @brief Enters multi-select mode (if not already active) seeded with one message already selected.
   *
   * MessageBubble.qml's own context menu "Select" item calls this with
   * whichever message the menu was opened on, so that message starts
   * already checked. A no-op if message_uuid is already selected (nothing
   * left to seed). Mutually exclusive with an in-progress reply -- cancels
   * one before starting the other, see startReply()'s own doc comment.
   */
  Q_INVOKABLE void enterSelectionMode( const QUuid& message_uuid );

  /**
   * @brief Flips one message's own selected state; auto-exits selection mode if this drops selectedCount() to 0.
   *
   * The auto-exit follows the common multi-select convention: it avoids
   * a `selectionActive` bottom bar left showing "0 selected" after
   * deselecting the last row.
   */
  Q_INVOKABLE void toggleMessageSelected( const QUuid& message_uuid );

  /** @brief Exits multi-select mode outright, deselecting everything -- ConversationScreen.qml's own bottom bar close button. */
  Q_INVOKABLE void clearSelection();

  /**
   * @brief Every currently-selected message's own text, oldest-first.
   *
   * Feeds `ConversationScreen.qml`'s own `copyMessages()` (already
   * array-shaped for this, see its own doc comment) for the bottom bar's
   * Copia action -- oldest-first regardless of selection order, so a copy
   * of several messages reads back in the same order they appear in the
   * chat, top to bottom (m_messages itself is newest-first, index 0 =
   * newest, hence iterated back-to-front here).
   *
   * **Deliberately skips a message without text** (a voice note or a
   * file): an empty entry would paste as a blank line, and a selection of
   * attachments only would otherwise copy "" over the clipboard. Empty
   * when nothing selected has text.
   */
  [[nodiscard]] Q_INVOKABLE QStringList selectedMessageTexts() const;

  /**
   * @brief What Copy puts on the clipboard for a loaded message: its text -- or, for a poll closed with its record, the record as text.
   *
   * The question and "Final results", then each answer numbered with its
   * count and its voters' names as they were at the closing, then who did
   * not vote: a result pasted elsewhere reads whole. Names as recorded,
   * the local user's too, never "You": the text leaves this device.
   * @param message_uuid The message.
   * @return Empty for a row not loaded.
   */
  [[nodiscard]] Q_INVOKABLE QString copyTextOf( const QUuid& message_uuid ) const;

  [[nodiscard]] inline bool isSendPending() const noexcept;

  /** @brief Whether a reply is currently being composed -- see startReply()/sendMessage()'s own doc comments. Backs ConversationScreen.qml's own reply banner visibility. */
  [[nodiscard]] inline bool isReplyActive() const noexcept;

  /** @brief The reply banner's own quoted-text preview -- a short, truncated snapshot of the message startReply() was last called with. Empty when replyActive() is false. */
  [[nodiscard]] QString replyPreviewText() const;

  /** @brief The reply banner's glyph beside replyPreviewText(): "mic" when quoting a voice note, "file" for a file, empty otherwise -- same as ReplyToAttachmentIconRole. */
  [[nodiscard]] QString replyPreviewIconName() const;

  /** @brief The reply banner's own "replying to <name>" line -- resolved live against UserManager::findUser(), same "never cached" choice SenderDisplayNameRole makes. Empty when replyActive() is false. */
  [[nodiscard]] QString replyPreviewSenderName() const;

  /** @brief The reply banner's own sender-name color, same live UserManager::findUser() lookup as replyPreviewSenderName() -- so the banner's name reads in that sender's own assigned color, not a fixed accent color. Empty when replyActive() is false. */
  [[nodiscard]] QString replyPreviewSenderColor() const;

  /**
   * @brief Enters reply mode, quoting message_uuid -- MessageBubble.qml's own swipe-right gesture and "Reply" context-menu item both call this.
   *
   * A silent no-op if message_uuid isn't among the currently loaded rows
   * (same "only one page of history is ever loaded" limitation
   * messageInfo()'s own doc comment already documents) -- there is nothing
   * to quote in that case. Replaces any reply already in progress rather
   * than stacking; only ever one reply banner at a time. Mutually
   * exclusive with multi-select mode -- clears any in-progress selection
   * first, see enterSelectionMode()'s own doc comment.
   * @param message_uuid The message to reply to.
   */
  Q_INVOKABLE void startReply( const QUuid& message_uuid );

  /** @brief Cancels an in-progress reply without sending anything -- ConversationScreen.qml's own reply banner close button. A silent no-op if replyActive() is already false. */
  Q_INVOKABLE void cancelReply();

  /**
   * @brief The reply and the edit under way, for the composer of the same chat in another window; opaque to QML, taken by takeComposerState().
   *
   * The whole of each, never their uuids alone: the other window's history
   * loads after its composer is there, and may stop short of the message.
   */
  [[nodiscard]] Q_INVOKABLE QVariant composerState() const;

  /** @brief Goes on with another model's composerState() in place of the draft's own reply; anything else changes nothing. */
  Q_INVOKABLE void takeComposerState( const QVariant& composer_state );

  /** @brief Whether the local user may edit message_uuid now -- Core::editRefusalFor() on the loaded row; false for a row not loaded. MessageActionsPopup.qml offers Edit by it. */
  [[nodiscard]] Q_INVOKABLE bool canEditMessage( const QUuid& message_uuid ) const;

  /** @brief Whether the local user may delete message_uuid for everyone now -- Core::deleteRefusalFor() on the loaded row; false for a row not loaded. */
  [[nodiscard]] Q_INVOKABLE bool canDeleteMessageForEveryone( const QUuid& message_uuid ) const;

  /**
   * @brief Enters edit mode on an own message: the composer's next send replaces its text instead of sending a new message.
   *
   * Mutually exclusive with a reply and with the selection, as a reply is
   * with the selection. Refused (empty return, nothing changed) when
   * canEditMessage() is false.
   * @param message_uuid The own message to edit.
   * @return The message's current text, for the composer to start from; empty when refused.
   */
  Q_INVOKABLE QString startEdit( const QUuid& message_uuid );

  /** @brief Leaves edit mode without changing anything -- the edit banner's Cancel. A silent no-op when not editing. */
  Q_INVOKABLE void cancelEdit();

  /** @brief Whether the composer is editing an own message -- startEdit(); backs ConversationScreen.qml's edit banner. */
  [[nodiscard]] inline bool isEditActive() const noexcept;

  /** @brief The edit banner's preview of the message being edited, as it was when the edit started; empty when not editing. */
  [[nodiscard]] QString editPreviewText() const;

  /** @brief Deletes one own message for everyone -- Core::deleteChatMessageForEveryone(); the row turns into the placeholder when Core's chatMessageDeleted() comes back. */
  Q_INVOKABLE void deleteMessageForEveryone( const QUuid& message_uuid );

  /**
   * @brief Sends a poll to the currently open chat -- Core::sendPoll(), what PollCreateScreen.qml's Send does.
   * @param question The question.
   * @param answers The answers, in order; the empty ones (the growing list's last field) left out.
   * @param multiple_answers True when a voter may choose more than one.
   *
   * Answered by sendFinished( "poll", ... ): empty when sent, otherwise
   * SmartPollRules' word for why not ("notHere", "tooLong", "tooFew",
   * "sameAnswers"...).
   */
  Q_INVOKABLE void sendPoll( const QString& question, const QStringList& answers, bool multiple_answers );

  /**
   * @brief The tap on one of a poll's answers: the local user's choice with that answer turned on or off -- **the toggle rule lives here, once**.
   *
   * On a single-answer poll another answer replaces the choice and the one
   * chosen takes the vote back; on a multiple-answer poll the answer is
   * added or removed. Core::votePoll() judges it; the row repaints when
   * chatPollVoteChanged() comes back. Nothing for a row not loaded.
   * @param message_uuid The poll's message.
   * @param answer_index The answer tapped, from 0.
   */
  Q_INVOKABLE void togglePollAnswer( const QUuid& message_uuid, int answer_index );

  /** @brief Whether the local user may close the poll message_uuid now -- SmartPollRules::closeRefusal() on the loaded row: its author, while it is open. */
  [[nodiscard]] Q_INVOKABLE bool canClosePoll( const QUuid& message_uuid ) const;

  /** @brief Closes an own poll -- Core::closePoll(); the card turns to "Final results" when chatPollClosed() comes back. */
  Q_INVOKABLE void closePoll( const QUuid& message_uuid );

  /**
   * @brief Who chose what on a loaded poll, answer by answer -- PollVotesScreen.qml's list.
   * @param message_uuid The poll's message.
   * @return One map per answer: `text`, `count`, `voters` (each `userId`, `name` -- "You" for the local user --, `avatarName`, `color`, `avatarVersion`, `isOwn`, the earliest vote first); empty for a row not loaded or no poll. Counted as Core::countedPoll() counts it: among its electorate while open.
   */
  [[nodiscard]] Q_INVOKABLE QVariantList pollVotes( const QUuid& message_uuid ) const;

  /**
   * @brief Who may vote on a loaded poll and has not -- PollVotesScreen.qml's "Not voted yet".
   * @param message_uuid The poll's message.
   * @return `closed` (the poll's state), `known` (false only for a poll closed before its record: nobody to list) and `voters` (each as pollVotes()' voters, the local user first as "You", then by name): the electorate members with no vote while it is open, the record's absentees once closed. Empty for a row not loaded or no poll.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap pollNotVoted( const QUuid& message_uuid ) const;

  /** @brief Whether every selected message may be deleted for everyone now -- what the selection's Delete offers "for everyone" by. False with nothing selected. */
  [[nodiscard]] Q_INVOKABLE bool canDeleteSelectedMessagesForEveryone() const;

  /** @brief Deletes every selected message for everyone (deleteMessageForEveryone() per uuid) and exits selection mode. */
  Q_INVOKABLE void deleteSelectedMessagesForEveryone();

  /**
   * @brief Returns the row index of message_uuid among the currently loaded rows, or -1 if it isn't (currently) one of them.
   *
   * QML calls this, then `ListView::positionViewAtIndex()` on a
   * non-negative result, the same split `indexOfOldestUnreadMessage()`
   * already establishes. A -1 result is an honest "not currently
   * loaded", never a jump to the wrong place: showMessage() then brings
   * the message in.
   * @param message_uuid The message to locate.
   */
  [[nodiscard]] Q_INVOKABLE int indexOfMessage( const QUuid& message_uuid ) const;

  /**
   * @brief The same ISO-8601 date string DayKeyRole exposes per-row, looked up by row index -- ConversationScreen.qml's own floating "sticky" day pill while actively scrolling.
   *
   * WhatsApp/Telegram's own convention this is modeled on: a temporary
   * pill naming whichever day is currently scrolled through, shown only
   * while the gesture is in progress and faded out shortly after it
   * settles. QML already computes the topmost-visible row index via
   * `ListView::indexAt()` for read tracking (`markVisibleMessagesRead()`);
   * this is the same "row index in, day string out" shape as
   * `dayKeyForRow` would otherwise need to be duplicated from
   * `DayKeyRole`'s own `data()` case, just invokable by row rather than
   * `QModelIndex`.
   * @param row A currently-loaded row index.
   * @return The row's own date as `"yyyy-MM-dd"`, or an empty string if row is out of range.
   */
  [[nodiscard]] Q_INVOKABLE QString dayKeyForRow( int row ) const;

  /**
   * @brief Every currently-selected message's own {text, senderId, senderName, textKind, language}, oldest-first -- ForwardScreen.qml's own input for multi-select Inoltra.
   *
   * Forwarding several messages at once sends each as its own
   * independently-attributed forward (a different selected message can
   * have a different original sender), so this carries per-message
   * sender identity rather than flattening to plain text the way
   * selectedMessageTexts() does for Copia. senderName is resolved live,
   * same "never cached" choice SenderDisplayNameRole already makes.
   * Oldest-first for the same reason selectedMessageTexts() is.
   */
  [[nodiscard]] Q_INVOKABLE QVariantList selectedMessagesForForward() const;

  /**
   * @brief What FileTransferController::forwardMessages() needs of one message: the single-message Forward's and, through selectedMessagesForForward(), the selection's.
   * @param message_uuid The message.
   * @return "text"/"senderId"/"senderName", "textKind"/"language" for a code (**a forwarded code stays code**), and "attachmentMessageUuid"/"isVoiceMessage" for a file or a voice note; empty for a message not loaded.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap forwardEntryFor( const QUuid& message_uuid ) const;

  /**
   * @brief Flips one message's own personal star and persists it -- the message menu's own "Important" item.
   *
   * A silent no-op if message_uuid isn't among the currently loaded rows
   * (same limitation every other per-uuid lookup here already has).
   * Updates this model's own resident copy and repaints IsImportantRole
   * immediately, then asks Core to record it
   * (Core::setMessageStarred(), one column written) -- the
   * chatMessageStarredChanged() that comes back changes nothing here.
   * @param message_uuid The message to star/unstar.
   */
  Q_INVOKABLE void toggleMessageImportant( const QUuid& message_uuid );

  /**
   * @brief Marks a received voice note as played and persists it -- called by MessageBubble.qml the first time its playback starts.
   *
   * Same resident-copy-then-Core shape as toggleMessageImportant()
   * (Core::markVoicePlayed()), but one-way and idempotent: a silent no-op
   * for a row that isn't loaded, isn't a voice note, is the local user's
   * own note (its badge never reflects a played state, so nothing worth a
   * database write), or is already played.
   * @param message_uuid The voice note's message uuid.
   */
  Q_INVOKABLE void markVoicePlayed( const QUuid& message_uuid );

  /**
   * @brief Removes one message from this model's own rows and from this installation's own beebeep.db -- "delete for me".
   *
   * A silent no-op if message_uuid isn't among the currently loaded rows.
   * Removes the row first (a real beginRemoveRows()/endRemoveRows()), then
   * asks Core to delete it durably via deleteMessageForMe() -- fire-and-
   * forget, same shape as persistLocalMessageEdit(), nothing fed back.
   * @param message_uuid The message to delete.
   */
  Q_INVOKABLE void deleteMessage( const QUuid& message_uuid );

  /**
   * @brief Hides the stranger who wrote message_uuid, a BEEP over Bluetooth, until they change key: "Hide this sender for now".
   *
   * The rows already here stay, as WhatsApp's block leaves the chat; their
   * next BEEPs are dropped. A no-op for a row not from a stranger.
   * @param message_uuid A loaded row whose senderOrigin is "stranger".
   */
  Q_INVOKABLE void hideSenderOf( const QUuid& message_uuid );

  /**
   * @brief Blocks the business that wrote message_uuid, an announcement over Bluetooth: "Block this business".
   *
   * Kept until Settings > Privacy unblocks it; the rows already here stay.
   * A no-op for a row not from a business.
   * @param message_uuid A loaded row whose senderOrigin is "venue".
   */
  Q_INVOKABLE void blockBusinessOf( const QUuid& message_uuid );

  /**
   * @brief Asks for the text of a text or code this side sent as a file, from the vault: answered by vaultTextReady().
   * @param message_uuid A row whose AttachmentInVaultRole is true and whose kind is a text or a code.
   */
  Q_INVOKABLE void fetchVaultText( const QUuid& message_uuid );

  /**
   * @brief Writes a screenshot this side sent from the vault to file_url, the write off this thread: answered by vaultAttachmentSaved().
   * @param message_uuid A row whose AttachmentInVaultRole is true and whose kind is a screenshot.
   * @param file_url Where the person chose to save it.
   */
  Q_INVOKABLE void saveVaultAttachment( const QUuid& message_uuid, const QUrl& file_url );

  /** @brief Every member of the album album_id, oldest first, as AlbumItemsRole gives its first tiles -- what the album screen lists; a lone picture's own id gives that picture, an album of one. */
  [[nodiscard]] Q_INVOKABLE QVariantList albumAllItems( const QUuid& album_id ) const { return albumItems( album_id, -1 ); }

  /**
   * @brief What the album album_id holds, by kind, as WhatsApp says it: "7 photos", "5 videos", "6 photos and 1 video".
   *
   * **One place** for the album screen's subtitle and the grid's spoken
   * names ("Album, %1", "Show all %1"). Empty for no album.
   */
  [[nodiscard]] Q_INVOKABLE QString albumCountText( const QUuid& album_id ) const;

  /** @brief Tests only: runs recomputeAlbums() over the loaded rows -- what its cost is measured with. */
  void recomputeAlbumsForTest() { recomputeAlbums(); }

  /** @brief Tests only: a change of the rows is waiting for recomputeAlbums(), which runs once this turn of the event loop ends. */
  [[nodiscard]] bool albumsPendingForTest() const { return m_albumTimer.isActive(); }

  /**
   * @brief Deletes every currently-selected message (deleteMessage() per uuid) and exits selection mode -- the selection bar's own Elimina, after its own Dialog.Yes|Dialog.No confirmation.
   */
  Q_INVOKABLE void deleteSelectedMessages();

  /** @brief Whether the currently open chat has any message pinned. Backs ConversationScreen.qml's own pinned-message bar visibility. */
  [[nodiscard]] bool hasPinnedMessage() const;

  /** @brief The currently open chat's own pinned message uuid, or a null QUuid if none. */
  [[nodiscard]] QUuid pinnedMessageUuid() const;

  /**
   * @brief A short, truncated preview of the currently pinned message's own text, for the pinned-message bar.
   *
   * A voice note or a file, whose text is empty, previews as
   * ChatMessagePreview::quotedAttachmentText() instead -- the same line
   * the reply banner shows for it (replyPreviewText()).
   *
   * Empty if nothing is pinned, or if the pinned message isn't among the
   * currently loaded rows (only one page of history is ever loaded --
   * same honest limitation messageInfo()/indexOfMessage() already
   * document; the bar itself still shows in that case, just without a
   * text preview, since hasPinnedMessage() doesn't require the row to be
   * loaded).
   */
  [[nodiscard]] QString pinnedMessagePreviewText() const;

  /** @brief The Icon.qml name that goes with pinnedMessagePreviewText(): "mic" for a voice note, "file" for a file, empty for a text message or when there's no preview (ChatMessagePreview::quotedAttachmentIconName()). */
  [[nodiscard]] QString pinnedMessagePreviewIconName() const;

  /**
   * @brief Pins message_uuid in the currently open chat if it isn't already the pinned one, or unpins it if it is -- MessageBubble.qml's own context-menu "Pin"/"Unpin" toggle.
   * @param message_uuid The message to pin/unpin.
   */
  Q_INVOKABLE void toggleMessagePinned( const QUuid& message_uuid );

  /**
   * @brief Sets, replaces, or removes the local user's own reaction on message_uuid -- the reaction pill's and the chips' own tap.
   *
   * A thin passthrough to Core::sendChatMessageReaction(): **the toggle
   * rule lives there, once** (asking for the emoji already in place
   * removes it), so this model never decides anything of its own and
   * needs no resident-copy edit either -- the row repaints when Core's
   * chatMessageReactionChanged() comes back after the database lookup,
   * unlike toggleMessageImportant()'s own edit-locally-then-persist shape.
   * @param message_uuid The message to react to.
   * @param emoji The reaction; an empty string removes the local user's own reaction outright.
   */
  Q_INVOKABLE void toggleReaction( const QUuid& message_uuid, const QString& emoji );

  /** @brief Unpins the currently open chat's own pinned message, if any -- the pinned-message bar's own close button. */
  Q_INVOKABLE void unpinCurrentMessage();

  /**
   * @brief Announces to the currently open chat's own members that the local user started (or stopped) typing -- a thin passthrough to Core::sendTypingIndicator(), same shape sendMessage()/forwardMessages() already are.
   *
   * Called by ConversationScreen.qml's own compose-side timers, never
   * directly on every keystroke. Core::sendTypingIndicator() itself
   * already no-ops silently for the Default chat/an unresolvable
   * chat_id, nothing further to guard here.
   * @param is_typing True to announce typing started/is still ongoing; false to announce it stopped.
   */
  Q_INVOKABLE void sendTypingIndicator( bool is_typing );

  /**
   * @brief Announces that the local user started (or stopped) recording a voice note in the currently open chat -- sendTypingIndicator()'s sibling, sending ChatActivity::RecordingVoice/Idle.
   *
   * Called by ConversationScreen.qml while a recording runs, and stopped
   * the moment it does -- never during the preview before sending.
   * @param is_recording True to announce recording started/is still ongoing; false to announce it stopped.
   */
  Q_INVOKABLE void sendRecordingIndicator( bool is_recording );

  /**
   * @brief Accepts or declines the invitation message_uuid of the open chat -- Core::answerGroupInvitation() with the block the bubble shows, asked of Core.
   *
   * A refusal (expired, a member already, no signing identity) repaints
   * the row when Core's answer comes, so its buttons give way to the state.
   * @return False when there is no such invitation row; true when the answer was asked.
   */
  Q_INVOKABLE bool answerInvitation( const QUuid& message_uuid, bool accept );

  /**
   * @brief Accepts or declines the plugin session invitation message_uuid of the open chat -- PluginHost::answerInvitation() with the block the card shows, posted to Core.
   *
   * **Judged on Core's side**, on its own record (pending, expired by its
   * clock, over), never on the published copy; the row changes nothing
   * itself and repaints from the publication that follows, or at once when
   * Core says the invitation was over. While the answer is on its way the
   * row's `answering` is true -- the card's buttons wait -- so two taps send
   * one answer. It clears with Core's answer, a reload of the chat, or the
   * session's end: a button never stays disabled.
   */
  Q_INVOKABLE void answerPluginInvitation( const QUuid& message_uuid, bool accept );

  /**
   * @brief Every currently-typing sender's own display name, oldest-start-first, in the currently open chat -- empty if nobody is.
   *
   * A live read of Core::currentlyTypingUsersInChat( chatId() ), each id
   * resolved against UserManager::findUser() (same "never cached" choice
   * SenderDisplayNameRole/replyPreviewSenderName already make) -- never
   * cached here either, since Core already keeps the resident, tick-expired
   * state and that lookup is a plain hash walk, not a database/network
   * round trip. Backs ConversationScreen.qml's own header typing banner:
   * empty means hidden, one name means "<name> is typing...", two means
   * "<name> and <name> are typing...", three or more collapse to a plain
   * count -- QML owns that phrasing/pluralization choice (`%n`, per the
   * project's own QML convention), this just supplies the raw ordered
   * names. Always named, private 1-to-1 chat included (there is at most one
   * entry there regardless, the chat's own other participant).
   */
  [[nodiscard]] QStringList typingSenderDisplayNames() const;

  /** @brief Every sender currently recording a voice note in the open chat, oldest-start-first -- typingSenderDisplayNames()'s counterpart for ChatActivity::RecordingVoice; a sender is in exactly one of the two lists. */
  [[nodiscard]] QStringList recordingSenderDisplayNames() const;

  /**
   * @brief The senders typing in the open chat, in typingSenderDisplayNames()'s order, each as the avatar draws them.
   *
   * One map per sender, `{ userId, displayName, colorHex, avatarVersion }`
   * -- the roles a received bubble's sender has -- for the bubble with the
   * three dots at the end of the conversation, which shows who is typing in
   * a group. Typing only: a voice note being recorded has no such bubble.
   */
  [[nodiscard]] QVariantList typingSenders() const;

signals:
  void chatIdChanged();
  /** @brief fetchVaultText()'s answer: the text, decoded from UTF-8; ok false (and text empty) when the vault has nothing of it. */
  void vaultTextReady( const QUuid& message_uuid, const QString& text, bool ok );
  /** @brief saveVaultAttachment()'s answer: ok once the file is written whole. */
  void vaultAttachmentSaved( const QUuid& message_uuid, bool ok );
  void unreadCountChanged();
  void unreadMentionCountChanged();
  void mentionColorsChanged();
  void linkColorChanged();
  /** @brief searchText(), searchMatchCount(), searchMatchPosition(), searchScanning() or searchValid() moved. */
  void searchChanged();
  /** @brief The current match is shown: row is its row now, for the view to position on; -1 when it could not be loaded. */
  void searchMatchLoaded( int row );
  /** @brief showMessage() is done: row is the message's row now, for the view to position on; -1 when it is not in this chat. */
  void messageShown( int row );
  void searchMatchColorChanged();
  /** @brief canLoadOlderMessages(), loadingOlderMessages(), olderMessagesFailed() or reachedStart() moved. */
  void olderMessagesChanged();
  /** @brief waitingLine() changed: the open chat's waiting messages, a recipient's state or our network moved. */
  void waitingLineChanged();
  /** @brief loadUntilOldestUnread() is done: row is indexOfOldestUnreadMessage() now (-1 when none is loaded even so). */
  void oldestUnreadMessageLoaded( int row );
  void selectionChanged();
  void replyChanged();
  void editChanged();
  void sendPendingChanged();
  /**
   * @brief A message the person sent -- a text, a file, a voice note, a poll -- is among the open chat's rows, for the first time: the view goes to it.
   *
   * **Deliberately not for what they did not send to be read there**: an automatic reply, or the answer to an invitation, whose card they are looking at.
   */
  void ownMessageAdded();
  /**
   * @brief A send of the open chat answered: what was sent ("message", "preset", "code", "poll", "edit") and why it was refused, empty when it went.
   *
   * Emitted for the chat that sent it alone: an answer that comes after
   * another chat was opened changes nothing of the composer.
   */
  void sendFinished( const QString& what, const QString& refusal );
  /**
   * @brief An own message of the open chat was edited or deleted for everyone, and some of its recipients use BeeBEEP 5: on their side it stays as it was.
   * @param names Their display names, joined for a sentence.
   * @param count How many they are.
   * @param is_delete True for a deletion.
   */
  void changeMissedLegacyPeers( const QString& names, int count, bool is_delete );
  void pinnedMessageChanged();
  void typingIndicatorChanged();

private:
  /** @brief The name a reply shows for the author it quotes: a quoted stranger's from the quoted row while it is loaded, the stand-in of a uuid nobody known has, else ChatMessagePreview::senderName(). */
  [[nodiscard]] QString replyToSenderName( const ChatMessage& message ) const;

  /**
   * @brief The quoted or original sender's id: sender_id when it is one, else whoever holds sender_uuid now, else ID_INVALID.
   *
   * **Resolved at every read, never minted**: a reply or a forward from
   * a peer may name a uuid nobody here knows, and keeps it without a row;
   * a person met later under it is drawn by name from then on.
   */
  [[nodiscard]] VNumber quotedSenderId( VNumber sender_id, const QUuid& sender_uuid ) const;

  /**
   * @brief A public sender's short fingerprint when its name alone could mislead: no name, or a user here goes by it (any case); empty otherwise.
   *
   * **Deliberately every user here, not only Contacts**: a stranger writing
   * as "Alessandra" is a lie to whoever knows an Alessandra, met or not.
   */
  [[nodiscard]] QString publicSenderFingerprintShown( const ChatMessage& message ) const;

  /** @brief forwardEntryFor() of a message at hand. */
  [[nodiscard]] QVariantMap forwardEntryOf( const ChatMessage& message ) const;
  /** @brief Why Core refused a send, as sendMessage()'s word: the room's own refusal, else "refused"; empty for nullopt, a send that went. */
  [[nodiscard]] static QString refusalWord( std::optional<DefaultChatRefusal> refusal );
  /** @brief Marks a send asked of Core: false, and nothing changes, while another is pending. */
  [[nodiscard]] bool beginSend();
  /** @brief Ends the pending send: sendFinished() when chat_id is still the open chat. */
  void finishSend( VNumber chat_id, const QString& what, const QString& refusal );
  /** @brief Why the local user may not edit (is_delete false) or delete for everyone message now, SmartMessageChange's rule over the published state; Refusal::None when it may. */
  [[nodiscard]] SmartMessageChange::Refusal changeRefusal( const ChatMessage& message, bool is_delete ) const;
  /** @brief Asks Core what waits in the open chat; applyWaitingLine() takes the answer. */
  void refreshWaitingLine();
  /** @brief Recomputes the waiting line from what waits in chat_id, when it is still the open chat; emits waitingLineChanged() when it differs. */
  void applyWaitingLine( VNumber chat_id, const WaitingMessages& waiting );
  /**
   * @brief Starts new_chat_id afresh: the rows, the composer, a search, a selection, a reply, the paging, the history asked for again.
   *
   * setChatId()'s body once the chat being left has its draft written,
   * and what Core::chatCleared() does to the open chat; chatIdChanged()
   * only when the chat is another.
   */
  void resetForChat( VNumber new_chat_id );
  /**
   * @struct PeerTransferState
   * @brief One recipient's (or the sole sender's) own live transfer state for one attachment message.
   *
   * Deliberately not FileTransferRecord itself -- this model only ever
   * needs the handful of fields the bubble actually renders, refreshed
   * independently by three different Core signals (see the class comment
   * on why bytesTransferred/totalBytes are looked up fresh on every
   * data() call rather than cached on the row).
   */
  struct PeerTransferState
  {
    FileTransferState state{ FileTransferState::None };
    FileSizeType bytesTransferred{ 0 };
    FileSizeType totalBytes{ 0 };
    QString localPath;
    QString sourcePath; /**< Send side: the original the person chose (FileTransferRecord::sourcePath), what a click opens first. */
    qint64 savedModifiedMsecs{ 0 }; /**< Receive side: FileTransferRecord::savedModifiedMsecs, 0 when not known. */
    QString savedFileId; /**< Receive side: FileTransferRecord::savedFileId, empty when not known. */
    std::optional<VaultKind> vaultKind; /**< FileTransferRecord::vaultKind: made by BeeBEEP and kept in the vault. */
    FileTransferHold heldBy{ FileTransferHold::None };
    std::optional<FileTransferControlPayload::Reason> rejectReason; /**< Why it was rejected: the recipient's reason on the Send side, this installation's own on the Receive side (FileTransferRecord::rejectReason). */
    QString saveFailedFolder; /**< Receive side, while Failed: the download folder that refused the file (CoreClient::fileTransferSaveFailed()); empty otherwise. */
  };

  void onChatHistoryLoaded( const QUuid& request_id, const QList<ChatMessage>& messages );

  /**
   * @brief Lands an older page at the old end of m_messages -- fetchMore()'s answer.
   *
   * Rows already here (a live arrival during the request) are skipped by
   * uuid. The page's rows are all older than the cursor, so they go after
   * the last row in one insertion; a live arrival older still, already at
   * the end, makes them find their place one by one by timestamp instead.
   * Never a reset: the view's position is what this exists to keep.
   */
  void onOlderPageLoaded( const QList<ChatMessage>& page );

  /** @brief c_olderPageTimeoutMs passed with the older page unanswered: the failure line shows; a seek for the oldest unread ends with what is loaded. */
  void onOlderPageTimedOut();

  /** @brief The id of the oldest loaded row the database holds (a system line or a message not yet saved has none), or ID_INVALID. */
  [[nodiscard]] VNumber olderPageCursor() const;

  /** @brief How many received-and-unread rows are loaded -- what loadUntilOldestUnread() compares to unreadCount(). */
  [[nodiscard]] int loadedUnreadCount() const;

  /** @brief Ends a loadUntilOldestUnread() with the row found so far. */
  void finishSeekingOldestUnread();

  /**
   * @brief Seeds m_transferPeerStates from a history page's persisted transfer rows -- Core::chatHistoryFileTransfersLoaded()'s own listener.
   *
   * **Never overwrites a peer state already known**: one that arrived live
   * while the request was in flight is at least as new as the database
   * snapshot -- except for catchUp()'s page, whose known states are the
   * ones the hold left behind: there only a live update since the picture
   * is kept. Ignored for any request other than the pending pages'.
   */
  void onChatHistoryFileTransfersLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records );

  /** @brief catchUp()'s transfers asked again, one message at a time (fileTransferListLoaded()): each peer's state replaced unless a live update since the picture is newer. */
  void onCatchUpTransfersLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records );

  /** @brief After a hold: every transfer known here and not over, and every attachment row with none known, asked again. */
  void askTransfersAgain();

  /** @brief Whether a database answer may replace this peer's state: always, unless catchUp()'s answers are owed and a live update reached it since. */
  [[nodiscard]] bool catchUpMayReplace( const QUuid& message_id, const QUuid& peer_uuid ) const;

  /** @brief The display names of the open chat's senders currently doing activity, oldest-start-first. */
  [[nodiscard]] QStringList senderDisplayNamesDoing( ChatActivity activity ) const;

  /** @brief The bubble-facing fields of one FileTransferRecord. */
  [[nodiscard]] static PeerTransferState peerTransferStateFromRecord( const FileTransferRecord& record );
  void upsertMessage( const ChatMessage& message );

  /** @brief A message of the open chat Core has: placed or updated (upsertMessage()), then what its arrival moves -- the search, the invitations, the call-back verdicts. */
  void takeMessage( const ChatMessage& message );

  /**
   * @brief After a hold: the open chat's counts and every row's people read again from the state, and its newest messages asked for -- as many as the rows held, at least a page, at most c_catchUpFillCapRows -- to be merged by uuid (onCatchUpPageLoaded()).
   *
   * **Deliberately never a reset**: a reset takes the conversation away from where the person reads.
   */
  void catchUp();

  /**
   * @brief The page catchUp() asked for: each message placed or updated, the older rows above it left as they are.
   *
   * **No gap, ever**: when more arrived in the hold than a page holds,
   * the newest page does not reach the rows already shown. Then one more
   * page is asked, older than it, of at most c_catchUpFillCapRows (500):
   * when it reaches the rows shown the conversation is whole, wherever
   * the person reads. **Above the cap the rows shown are let go** -- the
   * conversation stays whole from the newest down, and "older" pages the
   * rest on demand -- so the GUI thread never takes thousands of rows at
   * once after a night-long lock. The accepted cost: a person scrolled up
   * loses their place.
   *
   * **A row held is merged, never replaced** (mergeCaughtUp()): the page
   * is the database's at the time it was read, and a change that reached
   * the row live since the picture may be newer.
   */
  void onCatchUpPageLoaded( const QList<ChatMessage>& messages );

  /**
   * @brief Folds into the row held what of from only moves forward: each recipient's receipt (never back, updateRecipientState()) and a newer edit (the sender's stamp, last writer wins).
   *
   * **Deliberately nothing else**: the receipts, our own read marks and
   * the edits are the hold's dropped signals (Pictured); every other
   * change of a message is replayed after the picture (Kept), and a
   * toggle -- a star, a vote -- has no order a merge could trust.
   */
  void mergeCaughtUp( int row, const ChatMessage& from );
  void refreshMessagesFromSender( VNumber sender_id );

  [[nodiscard]] int rowForMessageId( const QUuid& message_id ) const;
  void notifyTransferRowChanged( const QUuid& message_id );
  void upsertPeerTransferState( const QUuid& message_id, const QUuid& peer_uuid, const PeerTransferState& state );

  /** @brief Emits dataChanged() for message_uuid's own IsSelectedRole, if it currently has a loaded row -- a silent no-op otherwise (mirrors notifyTransferRowChanged()'s own shape). */
  void notifySelectionRowChanged( const QUuid& message_uuid );

  /**
   * @brief Applies one change to the resident row of message_uuid and repaints the roles it moves -- every change Core announces without the message (a receipt, the local read, a withdrawal, a reaction, the star, the voice played).
   *
   * **The row is patched, never replaced**: the signal carries what
   * changed, and the resident copy keeps everything else it holds. A no-op
   * for a chat other than the open one or a row not currently loaded (the
   * next history load reads the database, which already has the change).
   */
  void patchMessage( VNumber chat_id, const QUuid& message_uuid, const std::function<void( ChatMessage& )>& change, const QList<int>& roles );

  /** @brief Builds ReactionsRole's own value for message -- see that role's doc comment. */
  [[nodiscard]] static QVariantList aggregatedReactions( const ChatMessage& message );

  /**
   * @brief Builds InvitationRole's value for an invitation row: its fields, whether the inviter is our Contact, and where it stands.
   *
   * **Derived here, never stored and never in QML**. Ours (the
   * inviter's): the pending record's state. Another's (ours to
   * answer): "member" (the group is held and names us), "joining"
   * (our acceptance of this very invitation waits), "noLongerValid"
   * (the inviter said so), "declined"/"accepted" (our own answer
   * row), "expired" (our clock), else "pending". Answer rows are
   * newer than their invitation, so they are loaded whenever it is.
   */
  /**
   * @brief RichTextRole's rich text for message: its web addresses, its mentions and the words the search found in it; empty when it has none.
   *
   * **Deliberately rich text, not Text.StyledText**: a mention of the local
   * user and a found word are on a tinted background, which the styled
   * subset cannot draw. The text is cut where any range starts or ends and
   * escaped piece by piece, so a peer's markup stays text; a mention range
   * sharing its start with an earlier one (one "@Luca" calling two people)
   * is drawn once. **A found word inside a mention keeps the mention's
   * weight, not its colour**: on searchMatchColor() it is drawn in the
   * text's own colour, since the accent on that fill falls below a
   * readable contrast -- the find wins the background. **A web address
   * (ChatWebAddress) is a link** around whatever style its pieces have,
   * underlined in linkColor(), opening the address it stands for: the text
   * shown is the text sent, never rewritten.
   */
  [[nodiscard]] QString richText( const ChatMessage& message ) const;

  /**
   * @brief How many emoji message is presented large with, 0 when it is presented as text (PresentationRole, EmojiCountRole).
   *
   * Only a plain text of emoji alone (EmojiOnlyText::count()): never a
   * reply, an edited or deleted message, one with a mention, an attachment,
   * a system line, a poll, a code block, an invitation or a plugin's row --
   * and never with the switch off or no catalog. A forwarded one stays
   * large (Telegram). **A search match does not change it**: the found
   * emoji keeps its size, its border says it is the match.
   */
  [[nodiscard]] int largeEmojiCount( const ChatMessage& message ) const;

  /** @brief The pause ended: the loaded rows searched at once, then the stored history asked for -- see setSearchText(). */
  void startSearch();

  /** @brief Forgets the matches and cancels the history read; the rows they tinted are repainted. */
  void resetSearch();

  /** @brief A batch of the history read: appended to the matches; the first match ever becomes the current one. */
  void onChatSearchFound( const QUuid& request_id, const QList<QUuid>& message_uuids );

  /** @brief The history read has ended: nothing more will be found. */
  void onChatSearchFinished( const QUuid& request_id );

  /** @brief A message new to this chat while a search is in force: a match goes to the newest end, the current one stays the same message (the new one is current only when none was), the view unmoved. */
  void noteArrivalForSearch( const ChatMessage& message );

  /** @brief Moves the current match to match_index (into m_searchMatches) and shows it, repainting the two rows the border moves between. */
  void setCurrentSearchMatch( int match_index );

  /** @brief Announces the current match's row, or asks for the page that reaches it -- see goToSearchMatch(). */
  void showCurrentSearchMatch();

  /** @brief Asks Core for the page that reaches m_searchSeekUuid, as the older page in flight. */
  void requestSearchMatchPage();

  /** @brief Ends a seek with row, the match's or -1. */
  void finishSearchSeek( int row );

  /** @brief Repaints RichTextRole (and the border) on every loaded row among message_uuids. */
  void notifySearchRowsChanged( const QList<QUuid>& message_uuids );

  [[nodiscard]] QVariantMap invitationFields( const ChatMessage& message ) const;

  /**
   * @brief A poll's fields as PollRole carries them: `answers` (each `text`, `count`, `percent` of the voters, `chosen`, and up to three `voters` -- `userId`, `name`, `color`, `avatarVersion` -- the earliest first), `multipleAnswers`, `voterCount`, `closed`, `mayClose`, `isOwn`, `awaitsMyVote` (open, the local user in its electorate, no vote of theirs).
   *
   * Counted as Core::countedPoll() counts it, among its electorate: a
   * member out of the chat is out of its counts while away.
   * @param message A message carrying a poll.
   */
  [[nodiscard]] QVariantMap pollFields( const ChatMessage& message ) const;

  /**
   * @brief A code message's fields as CodeRole carries them: `language`, `lineCount`, `previewText` (the first c_codeBlockLines lines), `hiddenLineCount`, and `previewRichText` -- the preview escaped, the search's words tinted -- only while the search found words in it.
   *
   * **The lines, not the characters**: a block is read line by line, and
   * a newline that ends the code opens no line of its own.
   */
  [[nodiscard]] QVariantMap codeFields( const ChatMessage& message ) const;

  /** @brief One voter as the card and the votes screen show them. */
  [[nodiscard]] QVariantMap pollVoterFields( VNumber user_id ) const;

  /**
   * @brief One person of a closed poll's record, as pollVoterFields() shapes them: the name they had at the closing, initials and colour, never today's picture.
   * @param user_id The voter's local id, or ID_INVALID for an absentee (found by user_uuid, never minted).
   * @param user_uuid The absentee's uuid; null for a voter.
   * @param name The name in the record.
   */
  [[nodiscard]] QVariantMap pollRecordFields( VNumber user_id, const QUuid& user_uuid, const QString& name ) const;

  /** @brief A poll's voter as shown: from the record once the poll is closed with one, else live (pollVoterFields()). */
  [[nodiscard]] QVariantMap pollShownVoterFields( const ChatPoll& poll, VNumber user_id ) const;

  /** @brief Builds InvitationAnswerLineRole's value: ChatMessagePreview::invitationAnswerText() with the group's name from the group held, else from the invitation row it answers. */
  [[nodiscard]] QString invitationAnswerLine( const ChatMessage& message ) const;

  /** @brief Repaints InvitationRole/InvitationAnswerLineRole on every loaded invitation or answer row -- their state lives in Core, and moves without their message moving. */
  void refreshInvitationRows();

  /** @brief Repaints PollRole on every loaded poll row -- its electorate follows the chat's members, which change without the message changing. */
  void refreshPollRows();

  /**
   * @brief Builds PluginInvitationRole's value for a plugin session invitation row: its fields, whether the plugin is here, and where it stands.
   *
   * Everything is read from the published plugins domain (CoreStatePlugins), never from Core. The state is derived
   * from the session's record when this side still holds one (the inviter's invite of that
   * user, our own answer on the invited side, the session started, suspended or over), else from the answer rows in
   * the chat -- of two answer rows of one session, the oldest; an accepted one is over, for no start comes without a record -- else from the expiry by Core's clock: "pending" (the buttons), "accepted", "declined", "busy",
   * "unavailable", "expired", "replaced", "started", "suspended", "over". A received one the rc policy suppresses
   * (PluginHost::isInvitationSuppressed(), an older bubble) is `hidden`. `canOpen` is the card's way back to a session
   * this side takes part in: "started" with a screen of its own (Open), or "suspended" (Resume); never for a mode that
   * rings, nor for someone else's session seen in a group.
   *
   * **A mode that rings** (`rings`, PluginMode::rings, from this side's own plugin) adds "missed" for the invitee
   * only, and only as a fallback: the row of a ring that was never taken is the missed attempt BeeBEEP wrote, and
   * the invitation collapses beside it (pluginRowHidden()); "missed" is what is left when none was written (the
   * application closed while it rang). The inviter's own unanswered ring stays "expired" -- the caller never
   * missed anything.
   */
  [[nodiscard]] QVariantMap pluginInvitationFields( const ChatMessage& message ) const;

  /** @brief Builds PluginInvitationAnswerLineRole's value: ChatMessagePreview::pluginInvitationAnswerText() with the names from the invitation row it answers, else from the host's record; empty when pluginRowHidden(). */
  [[nodiscard]] QString pluginInvitationAnswerLine( const ChatMessage& message ) const;

  /**
   * @brief PluginRowHiddenRole: a received invitation PluginHost::isInvitationSuppressed() says so of, and our own Unavailable answer to an invitation this side never showed (its row absent or suppressed, no record).
   *
   * **Never two rows for one attempt**: a received invitation and our own
   * answer to it (BeeBEEP's Busy) collapse when the chat holds the missed
   * attempt for the same session -- that row says it. An answer to a ring
   * collapses too: the ring's card says "Declined", "Busy".
   */
  [[nodiscard]] bool pluginRowHidden( const ChatMessage& message ) const;

  /** @brief True when a missed-attempt row for session_id is loaded in this chat. */
  [[nodiscard]] bool hasMissedAttemptRow( const QUuid& session_id ) const;

  /**
   * @brief Builds PluginMissedAttemptRole's value: the block's fields, the other side, the line, the mode's icon, and what Call back needs.
   *
   * `line` is ChatMessagePreview::pluginMissedAttemptText(); `reason` the
   * block's word (PluginMissedAttempt::reasonName()); `canCallBack` true
   * when the plugin and mode are here and the policy would let the same
   * mode reach that contact now (invitable, or the pager's missed attempt).
   */
  [[nodiscard]] QVariantMap pluginMissedAttemptFields( const ChatMessage& message ) const;
  /** @brief True when invitation is to a game: its own word, or with none (an older sender) the plugin's here. */
  [[nodiscard]] bool isInvitationToAGame( const PluginInvitation& invitation ) const;
  /** @brief Who keeps the games off here: "person" (their switch, or the default), "administrator" (a domain too), empty while they are on. */
  [[nodiscard]] QString gamesOffHere() const;
  /**
   * @brief Whether Call back may ring other in plugin_id's mode_id now: the mode here, the contact invitable or away (the pager).
   *
   * **Core's verdict, asked**: askCallBackVerdicts() keeps the newest answer;
   * before the first one no row offers Call back, and the rows repaint when
   * it comes -- a turn after the chat opened.
   */
  [[nodiscard]] bool canCallBack( const QString& plugin_id, const QString& mode_id, const User& other ) const;
  /**
   * @brief Asks Core whether each other side of the loaded ring and missed-attempt rows may be called back: CoreClient::askInviteVerdicts().
   *
   * **Only the newest ask counts**: each one takes a new generation, and an
   * answer of an older one -- a chat left meanwhile, a fact changed again --
   * is dropped unread.
   */
  void askCallBackVerdicts();
  /** @brief What the plugin rows read moved (a CoreClient relay, after its publication): the rows repaint and the verdicts are asked again. */
  void onPluginFactsChanged();
  /** @brief The answers in flight forgotten: their buttons back. */
  void clearAnswering();
  /** @brief False for a row multi-select must not take (a missed attempt); true for any other, or one not loaded. */
  [[nodiscard]] bool isSelectable( const QUuid& message_uuid ) const;

  /** @brief Repaints the plugin roles on every loaded plugin invitation, answer or missed-attempt row -- their state is the published plugins domain. */
  void refreshPluginInvitationRows();

  /**
   * @brief Truncates text to a short reply-quote excerpt, appending an ellipsis if it was actually cut.
   *
   * Shared by startReply() (the compose-time banner preview) and
   * sendMessage() (the excerpt actually baked into the outgoing
   * ChatMessage/wire payload) -- one excerpt, used identically
   * both places, rather than two independently-chosen truncation
   * points that could disagree. 140 bytes of UTF-8, the ellipsis
   * included: a choice made here, not dictated by anything --
   * comfortably more than a one-line quote needs to stay
   * recognizable, short enough that a reply to a long message never
   * weighs on the payload. **Cut on a visible character**
   * (TextRules::truncateAtByte()), never inside an emoji or between a
   * letter and its accent: the excerpt travels, and half a character
   * would show as a replacement glyph on both sides.
   */
  [[nodiscard]] static QString truncatedExcerpt( const QString& text );

  /**
   * @brief Picks one aggregate FileTransferState across every known peer for a message -- a UI-layer concern with no counterpart in the file-transfer backend.
   *
   * A 1:1 chat only ever has one entry, so this is a no-op passthrough
   * there. For a group send, the entry with the lowest rank wins -- an
   * in-progress/attention-needing state always wins over Completed, so
   * the aggregate only reads Completed once every recipient does.
   */
  [[nodiscard]] static FileTransferState aggregateTransferState( const QHash<QUuid, PeerTransferState>& peer_states );

  CoreClient& m_client;
  VerdictAsk m_verdictAsk;                  /**< setVerdictAsk(); empty: CoreClient::askInviteVerdicts(). */
  PluginInviteVerdicts m_callBackVerdicts;  /**< Core's newest answer of askCallBackVerdicts(): by plugin and mode, by user uuid. */
  quint64 m_callBackGeneration{ 0 };        /**< The newest verdicts ask: an older answer is dropped. */
  QSet<QUuid> m_answeringSessions;         /**< Plugin invitations answered and not answered back by Core yet: their buttons wait. */
  bool m_sendPending{ false }; /**< See sendPending(). */
  VNumber m_chatId{ ID_INVALID };
  QVariantMap m_waitingLine; /**< What waitingLine() last said, so waitingLineChanged() is emitted only on a change. */
  QUuid m_pendingHistoryRequestId;
  QUuid m_pendingCatchUpRequestId; /**< The newest page catchUp() asked for after a hold; null when none is in flight. */
  int m_catchUpPageSize = 0; /**< How many catchUp() asked for: the rows it held, at least a page, at most c_catchUpFillCapRows. */
  QUuid m_catchUpReachUuid;        /**< The newest row shown when the hold ended: what the catch-up's pages must reach. */
  bool m_catchUpFilling{ false };  /**< The page in flight is the fill between the newest page and the rows shown. */
  QList<ChatMessage> m_messages;

  /**
   * @struct AlbumPlace
   * @brief A row's place in an album: the album's id (its oldest member's uuid), the row's index from the oldest, the album's size, and whether it is a member deleted for everyone, drawn as nothing.
   */
  struct AlbumPlace
  {
    QUuid albumId;
    int index{ -1 };
    int size{ 0 };
    bool hidden{ false };

    [[nodiscard]] bool operator==( const AlbumPlace& other ) const noexcept = default;
  };

  /** Each row in an album, by message uuid, as recomputeAlbums() last found it. */
  QHash<QUuid, AlbumPlace> m_albumPlaces;

  /** Each album's members, oldest first, by album id. */
  QHash<QUuid, QList<QUuid>> m_albumMembers;

  /** Set while this model emits its own album roles: onOwnDataChanged() then ignores them. */
  bool m_emittingAlbumRoles{ false };

  /** Runs recomputeAlbums() once the rows stop changing in this turn of the event loop (zero interval, single shot). */
  QTimer m_albumTimer;

  /** The first page landed: fetchMore() has a cursor only then. */
  bool m_firstPageLoaded{ false };
  /** The older page in flight, see fetchMore(); null when none is. */
  QUuid m_pendingOlderRequestId;
  bool m_reachedStart{ false };
  bool m_olderMessagesFailed{ false };
  /** A loadUntilOldestUnread() in progress: each page landed asks for the next until the count matches. */
  bool m_seekingOldestUnread{ false };
  QTimer m_olderPageTimer;
  /** The rows the older page in flight was asked for: shorter means the start is reached; 0 for a page that reaches a match, whose size only the database knows. */
  int m_pendingOlderPageSize{ 0 };
  /** The match the older page in flight was asked to reach; null for an ordinary page. */
  QUuid m_pendingOlderUntilUuid;

  /** The open chat's own unread-message count -- see unreadCount()'s own doc comment. */
  int m_unreadCount{ 0 };

  /** See unreadMentionCount(). */
  int m_unreadMentionCount{ 0 };

  /** The unread messages passed since the view's last rest -- see noteRowsPassed(). */
  QSet<QUuid> m_passedUuids;

  /** The two ends of the view at the last noteRowsPassed() of this movement; null before the first. */
  QUuid m_passedNewestUuid;
  QUuid m_passedOldestUuid;

  /** See mentionColor() and mentionMeBackgroundColor(); the light theme's accent until the screen sets them. */
  QColor m_mentionColor{ 0x02, 0x77, 0xBD };
  QColor m_mentionMeBackgroundColor{ 0xE3, 0xF2, 0xFB };
  /** See linkColor(); the light theme's accent until the screen sets it. */
  QColor m_linkColor{ 0x02, 0x77, 0xBD };

  // The search inside the open chat -- see setSearchText().
  QString m_searchText;
  /** The search in force: set when the pause ends, invalid while there is none. */
  ChatTextSearch m_search;
  /** The users whose name m_search finds (Core::chatSearchSenderIds()). */
  VNumberSet m_searchSenderIds;
  /** The matches known, newest first: the loaded rows', then each batch of the history read, older and older. */
  QList<QUuid> m_searchMatches;
  /** m_searchMatches as a set: no match twice, and RichTextRole's question. */
  QSet<QUuid> m_searchMatchSet;
  /** The current match, an index into m_searchMatches; -1 for none. */
  int m_searchCurrent{ -1 };
  /** The pause running or the history being read. */
  bool m_searchScanning{ false };
  /** The history read in progress (Core::requestChatSearch()); null when none. */
  QUuid m_searchRequestId;
  /** The match being loaded, waited for in an older page; null when none. */
  QUuid m_searchSeekUuid;
  /** The seek in flight is showMessage()'s, not the search's: messageShown() ends it. */
  bool m_seekShowsMessage = false;
  QTimer m_searchPauseTimer;
  /** See searchMatchColor(); the light theme's until the screen sets it. */
  QColor m_searchMatchColor{ 0xFF, 0xD5, 0x4F };

  /**
   * Keyed by messageId, then peerUuid -- populated regardless of whether a
   * matching row currently exists in m_messages (Core::finishSendingFile()
   * emits fileTransferRecordChanged() for every recipient *before*
   * chatMessageAdded() itself, see CoreFileTransfer.cpp -- caching by id
   * rather than attaching to a row sidesteps that ordering entirely).
   * Never pruned when a chat switch clears m_messages -- cheap, and Core
   * itself keeps no resident per-message repository either.
   */
  QHash<QUuid, QHash<QUuid, PeerTransferState>> m_transferPeerStates;
  QSet<QUuid> m_catchUpTransferRequestIds; /**< askTransfersAgain()'s answers still owed. */
  QSet<std::pair<QUuid, QUuid>> m_transfersLiveSinceCatchUp; /**< (messageId, peerUuid) of each transfer a live update reached while catchUp()'s answers were owed; emptied at the next catchUp(). */

  /** Where a picture's thumbnail is while not in the cache yet; a hash in no state here and not in the cache was never asked. */
  enum class ThumbnailStatus
  {
    Fetching, ///< Asked of beecache.db (Core::requestAttachmentThumbnail()).
    Making,   ///< None stored: being made from a file, off the GUI thread.
    Absent    ///< None stored and no complete file known (yet): made once one is.
  };

  /** @brief A row whose attachment is a picture (not a voice note, not deleted) -- the rows a thumbnail is kept for. */
  [[nodiscard]] static bool isPictureAttachment( const ChatMessage& message );


  /** @brief A row an album may hold: a photo or a video (ChatMessage::hasPhotoOrVideo()), not deleted, not a system line. */
  [[nodiscard]] static bool isAlbumMedia( const ChatMessage& message );

  /**
   * @brief Finds every album among the loaded rows again, and tells the views of each row whose place changed.
   *
   * An album is a run of at least c_albumMinSize consecutive rows, each
   * an album medium (isAlbumMedia()) from the same sender, on the same
   * local day, sent within c_albumMaxGapSecs of the one before: anything
   * else between two -- a text, another sender, a day separator -- ends
   * the run. A photo or video of the run's sender deleted for everyone
   * (ChatMessage::wasPhotoOrVideo()) stays in the run wherever it is,
   * hidden (AlbumHiddenRole) while one is left, as WhatsApp; a deleted
   * text ends the run and keeps its line.
   * **Deliberately grouped on display only, as WhatsApp**: each photo
   * stays its own message, answered, forwarded or deleted alone. **One
   * place**: scheduled by onOwnRowsChanged() and onOwnDataChanged() after
   * every change of the rows, whoever made it, and run once per turn of
   * the event loop (m_albumTimer) -- a page or a catch-up of hundreds of
   * rows costs one pass over the loaded rows, not one per row.
   */
  void recomputeAlbums();

  /** @brief The model's own rowsInserted/rowsRemoved/modelReset: the albums are found again, once this turn of the event loop ends. */
  void onOwnRowsChanged();

  /**
   * @brief The model's own dataChanged: what can change an album's membership finds the albums again; any other change of a member refreshes its album's first row (AlbumItemsRole, AlbumDeliveryStateRole, AlbumTimestampRole).
   * @param top_left The first row changed.
   * @param bottom_right The last row changed.
   * @param roles The roles changed; empty for all.
   */
  void onOwnDataChanged( const QModelIndex& top_left, const QModelIndex& bottom_right, const QList<int>& roles );

  /** @brief The first limit members of the album album_id (all when limit is negative) as QVariantMaps: `messageUuid`, `fileName`, `senderName`, `thumbnailUrl`, `isVideo` (ChatMessage::isVideo()), `transferState`, `bytesTransferred`, `totalBytes`, `openPath`, `isOwn`, `isSelected`, `timestamp`, `deliveryState` (its own ChatMessage::overallState()). */
  [[nodiscard]] QVariantList albumItems( const QUuid& album_id, int limit ) const;


  /**
   * @brief The file a click on message's attachment opens -- decided here only (AttachmentOpenPathRole).
   *
   * Send: the original the person chose when it is still a file. Receive: the download, once
   * Completed and still a file -- never a partial one. Empty otherwise,
   * and for a voice note (played from the vault, never opened).
   */
  [[nodiscard]] QString attachmentOpenPath( const ChatMessage& message ) const;

  /**
   * @brief What a click on message's attachment opens in the app from the vault (AttachmentInVaultRole): its kind, else nullopt.
   *
   * Only one's own message with no file to open, sent as a text, a code
   * or a screenshot: a reduced or converted picture opens its original,
   * a voice note plays.
   */
  [[nodiscard]] std::optional<VaultKind> attachmentVaultKind( const ChatMessage& message ) const;

  /** @brief The members of album_id: an album's, else album_id alone when it is a loaded picture's own message -- an album of one. */
  [[nodiscard]] QList<QUuid> albumMembersOf( const QUuid& album_id ) const;

  /** @brief CoreClient's answer to a vault read: the texts and the saves waiting for message_uuid. */
  void onVaultAttachmentReady( const QUuid& message_uuid, VaultKind kind, const QByteArray& bytes, bool ok );

  /**
   * @brief Where message's attachment file was last known, there or not (AttachmentLastPathRole).
   *
   * Send: the original the person chose, else the path it was sent from
   * (a row older than the original's record). Receive: the download, once
   * Completed. Empty otherwise, and for a voice note. **For the eye
   * only**: with the platform's own separators, as the person would
   * type it in a file manager.
   */
  [[nodiscard]] QString attachmentLastPath( const ChatMessage& message ) const;

  /** @brief Moves message's picture thumbnail one step on: asks the stored one, or makes one from a complete file once a fetch found none. */
  void ensureThumbnail( const ChatMessage& message );

  /** @brief Core::attachmentThumbnailReady()'s listener: a stored thumbnail into the cache, or, none stored, the making from a file. */
  void onAttachmentThumbnailReady( const QByteArray& content_hash, const QByteArray& thumbnail_bytes, bool ok );

  /** @brief Makes content_hash's thumbnail from file_path off the GUI thread; on success caches it, stores it through Core and repaints its rows. */
  void makeThumbnailFromFile( const QByteArray& content_hash, const QString& file_path );

  /** @brief Repaints AttachmentThumbnailUrlRole on every loaded row carrying content_hash. */
  void notifyThumbnailRows( const QByteArray& content_hash );

  AttachmentThumbnailCache* mp_thumbnailCache{ nullptr };
  const EmojiCatalog* mp_emojiCatalog{ nullptr };
  bool m_largeEmoji{ true };
  QHash<QByteArray, ThumbnailStatus> m_thumbnailStatus;
  /** The file each hash's thumbnail was last made from: a file that does not decode is not decoded again at every repaint. */
  QHash<QByteArray, QString> m_thumbnailTriedPaths;
  QSet<QUuid> m_vaultTextReads;       ///< fetchVaultText()'s messages waiting for the vault.
  QHash<QUuid, QUrl> m_vaultSaves;    ///< saveVaultAttachment()'s messages waiting for the vault, with where each goes.

  /** Multi-select mode's own selected-message set -- see isSelectionActive()/selectedCount()'s own doc comments. Local UI state only, never persisted, never touches Core. */
  QSet<QUuid> m_selectedMessageUuids;

  /** composerState()'s own shape: a reply's fields and an edit's, each null when there is none. */
  struct ComposerState
  {
    QUuid replyToMessageUuid;
    VNumber replyToSenderId{ ID_INVALID };
    QString replyToTextExcerpt;
    ChatMessageAttachment replyToAttachment;
    QUuid editingMessageUuid;
    QString editingOriginalText;
  };

  /** Reply mode's own in-progress state -- see isReplyActive()/startReply()'s own doc comments. Null/ID_INVALID/empty together when no reply is in progress, the same "all three together" convention ChatMessage's own reply-to fields already use. */
  QUuid m_replyToMessageUuid;
  VNumber m_replyToSenderId{ ID_INVALID };
  QString m_replyToTextExcerpt;
  ChatMessageAttachment m_replyToAttachment; /**< The quoted message's attachment snapshot (fileName/isVoiceMessage/durationMs), empty when it had none -- see ChatMessage::replyToAttachment(). */

  /** Edit mode's own state -- see startEdit(): the message being edited and its text when the edit started; null/empty together when not editing. */
  QUuid m_editingMessageUuid;
  QString m_editingOriginalText;

  /** The open chat's composer text as saveDraft() last reported it -- what a reply started or cancelled re-saves with its new target. */
  QString m_composerText;

  /** The draft's reply target, read by setChatId() and given back by onChatHistoryLoaded() once the history is in; null once given back, cancelled or replaced. */
  QUuid m_draftReplyToUuid;

  /** @brief Re-saves the open chat's draft with the reply now in progress, when the composer holds any text. */
  void saveDraftReplyChange();

};

inline VNumber ChatMessageListModel::chatId() const noexcept { return m_chatId; }
inline int ChatMessageListModel::unreadCount() const noexcept { return m_unreadCount; }
inline int ChatMessageListModel::unreadMentionCount() const noexcept { return m_unreadMentionCount; }
inline QColor ChatMessageListModel::mentionColor() const noexcept { return m_mentionColor; }
inline QColor ChatMessageListModel::mentionMeBackgroundColor() const noexcept { return m_mentionMeBackgroundColor; }
inline QColor ChatMessageListModel::linkColor() const noexcept { return m_linkColor; }
inline bool ChatMessageListModel::isSelectionActive() const noexcept { return !m_selectedMessageUuids.isEmpty(); }
inline int ChatMessageListModel::selectedCount() const noexcept { return static_cast<int>( m_selectedMessageUuids.size() ); }
inline bool ChatMessageListModel::isReplyActive() const noexcept { return !m_replyToMessageUuid.isNull(); }
inline bool ChatMessageListModel::isEditActive() const noexcept { return !m_editingMessageUuid.isNull(); }
inline bool ChatMessageListModel::isSendPending() const noexcept { return m_sendPending; }
inline bool ChatMessageListModel::isLoadingOlderMessages() const noexcept { return !m_pendingOlderRequestId.isNull() && !m_olderMessagesFailed; }
inline bool ChatMessageListModel::olderMessagesFailed() const noexcept { return m_olderMessagesFailed; }
inline bool ChatMessageListModel::hasReachedStart() const noexcept { return m_reachedStart; }
inline const QString& ChatMessageListModel::searchText() const noexcept { return m_searchText; }
inline int ChatMessageListModel::searchMatchCount() const noexcept { return static_cast<int>( m_searchMatches.size() ); }
inline int ChatMessageListModel::searchMatchPosition() const noexcept { return m_searchCurrent + 1; }
inline bool ChatMessageListModel::isSearchScanning() const noexcept { return m_searchScanning; }
inline QColor ChatMessageListModel::searchMatchColor() const noexcept { return m_searchMatchColor; }

#endif // MM_CHATMESSAGELISTMODEL_H
