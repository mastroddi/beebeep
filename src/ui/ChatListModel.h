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

#ifndef MM_CHATLISTMODEL_H
#define MM_CHATLISTMODEL_H

#include "ChatLastReaction.h"
#include "ChatMessageReceiptSummary.h"
#include "CoreTypes.h"

#include <QAbstractListModel>
#include <QCollator>
#include <QDateTime>
#include <QList>
#include <QUrl>
#include <QVariantMap>

class ChatMessage;
class CoreClient;
class ShownRowValues;
class User;

/**
 * @class ChatListModel
 * @brief QML-facing synthesized list of every chat the local user can open.
 *
 * A "chat" here is presentation-layer synthesis, not a Core aggregate --
 * so no Core class owns the list. Row 0 is always the Default chat
 * (GroupManager::defaultGroup(), whose name() is already "Chat with
 * Everyone" -- no special-casing needed), followed by every CustomGroup
 * and, **only once a message has actually been exchanged with them or a
 * draft is written to them**, every known remote user: the Default chat
 * and every CustomGroup are always listed, a private 1:1 chat gets a row
 * the moment its first message (either direction) or a draft exists and
 * never before -- a known peer you have never talked to belongs on the
 * Users tab, not here. Its draft cleared with still no message, the row
 * goes again. Backed by the published chatIdsWithMessages(), seeded from
 * the database at startup and kept live incrementally, and chatDraft().
 *
 * **Reads Core through CoreClient alone**: every read is the published
 * state, every change a post, and the answers a screen waits for (the new
 * group's id, an invitation's refusal, the members out of sight of each
 * other) come back as signals of their own, each naming what it answers.
 *
 * **Deliberately coarser-grained than UserListModel**: rather than
 * diffing independent source signals (userConnected/userUpdated/
 * groupUpdated/savedDataLoaded) into one row list, any of them triggers a
 * full rebuild (beginResetModel()/rebuild/endResetModel()). Defensible
 * for a small, low-churn list -- not an oversight. savedDataLoaded()
 * specifically exists because the database's own startup seed almost
 * always lands *after* this model's own constructor already ran its first
 * rebuild() -- see Core::savedDataLoaded()'s own doc comment.
 *
 * **Ordering**: the Default chat, when shown at all, is always row 0.
 * Every CustomGroup and private chat below it is one merged,
 * WhatsApp-style list sorted by lastMessageTimestamp descending (most
 * recent first), then by title (rowPrecedes()) -- not the old
 * two-separate-alphabetical-blocks ordering. **A row whose activity got
 * newer moves to its place among the others**, not to the top: one
 * publication can bring several chats' messages, in any order, and the
 * list ends sorted however they come (moveToPlaceAndRepaint()).
 */
class ChatListModel : public QAbstractListModel
{
  Q_OBJECT

  Q_PROPERTY( int totalUnreadCount READ totalUnreadCount NOTIFY totalUnreadCountChanged )
  Q_PROPERTY( int listUnreadCount READ listUnreadCount NOTIFY totalUnreadCountChanged )
  Q_PROPERTY( int defaultChatUnreadCount READ defaultChatUnreadCount NOTIFY totalUnreadCountChanged )
  Q_PROPERTY( bool hasDefaultChat READ hasDefaultChat NOTIFY hasDefaultChatChanged )
  Q_PROPERTY( bool defaultChatAside READ isDefaultChatAside WRITE setDefaultChatAside NOTIFY totalUnreadCountChanged )
  Q_PROPERTY( int archivedUnreadCount READ archivedUnreadCount NOTIFY totalUnreadCountChanged )
  Q_PROPERTY( int archivedChatCount READ archivedChatCount NOTIFY archivedChatCountChanged )
  /** True while some chat has own messages waiting to be sent -- ChatsScreen.qml shows its "Waiting" pill only then. */
  Q_PROPERTY( bool anyWaiting READ anyWaiting NOTIFY anyWaitingChanged )

public:
  enum Role
  {
    ChatIdRole = Qt::UserRole + 1,
    TitleRole,
    ColorHexRole,
    AvatarVersionRole,
    UnreadCountRole,
    LastMessageTextRole,
    LastMessageTimestampRole,
    IsDefaultChatRole,
    IsGroupRole,                  /**< The Default chat or a CustomGroup -- ChatsScreen.qml's "Groups" filter pill. */
    LastMessageIsOwnRole,         /**< The last message was sent by the local user -- the row shows its receipt ticks instead of a sender prefix. */
    LastMessageReceiptStateRole,  /**< ChatMessage::overallState() of the last message as an int (ReceiptState's own values); only meaningful when lastMessageIsOwn. */
    LastMessageHasAttachmentRole, /**< The last message carries a file -- the row shows a file glyph before the preview. */
    LastActivityIsReactionRole,   /**< The preview line is a reaction ("<Name> reacted with 👍"), newer than the chat's last message. lastMessageIsOwn/lastMessageHasAttachment are then always false (no ticks, no file glyph). */
    LastMessageIsVoiceMessageRole, /**< The last message is a voice note -- the row shows a mic glyph instead of the file one, and the preview reads "Voice message (mm:ss)" (ChatMessagePreview). */
    IsLegacyRole,                 /**< A private chat with a peer reached through the BeeBEEP 5.x bridge, now or the last time (Core::isLegacyPeer()) -- the row's "5.x" tag. Always false for a group, and in a build without the bridge. */
    IsMutedRole,                  /**< Core::isChatMuted(): the row's muted glyph. Read from the published state, patched in place on chatMutedChanged(). */
    LegacyVersionRole,            /**< Core::legacyPeerVersion() for a private chat: the version its 5.x peer announced on its current bridge connection, empty when none is known now -- the "5.x" tag's tooltip names it. */
    HasDraftRole,                 /**< Core::chatDraft() is not empty: the row reads "Draft:" and the draft's first line in place of the last message, while the chat is not the one being seen. Read live, patched in place on Core::chatDraftChanged(); never moves the row. */
    DraftTextRole,                /**< The draft's first line that is not blank, as typed; empty when there is no draft. */
    UnreadMentionCountRole,       /**< Core::unreadMentionCounts(): the unread messages that mention the local user (a group's only) -- the row's "@" beside its badge. Read live, patched in place on Core::unreadMentionCountChanged(). */
    IsArchivedRole,               /**< Core::isChatArchived(): the row belongs under "Archive", not in the chat list -- the two proxies of Main.cpp split on it. Read live, patched in place on Core::chatArchivedChanged(). */
    IsArchivedByHandRole,         /**< Core::isChatArchivedByHand(): the local user archived it, so Unarchive can bring it back; false for a hidden peer's chat archived by the rule alone. */
    IsAsideRole,                  /**< The row has its place outside the chat list: it is archived, or it is the Default chat while that has an icon of its own (defaultChatAside). The list shows it only to a search. */
    PresenceRole,                 /**< A private chat's peer as ShownPresence::keyOf() names it: "" (nothing shown), "busy", "inCall" or "other"; always "" for a group. Cached with the row, repainted at userUpdated(). */
    WaitingCountRole,             /**< Core::waitingMessageCount(): own messages of this chat still waiting to be sent -- the row's clock and number where the tick is, and the "Waiting" filter pill. Read live, patched in place on Core::waitingMessagesChanged(); never moves the row. */
    IsOnlineRole,                 /**< A private chat's peer is linked now: the mark on the avatar's corner; always false for a group. Cached with the row, repainted at userConnected() and userDisconnected(). */
    StateCaughtUpRole,            /**< No value and no name for QML: told once over every row after a picture, so whoever reads the state beyond the rows (a screen's onDataChanged) reads it again, while no delegate repaints. */
  };

  /**
   * @brief Constructs the model, builds the initial rows, and subscribes to the client's chat signals.
   * @param client Core's state and requests; must outlive this model.
   * @param parent Optional QObject parent.
   */
  explicit ChatListModel( CoreClient& client, QObject* parent = nullptr );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  /**
   * @brief Creates a new custom group with its rules -- see Core::createCustomGroup(); groupCreated() brings its id.
   *
   * Lives here, not on AppController, matching ChatMessageListModel::
   * sendMessage()'s own precedent of putting an action next to the chat
   * state it naturally belongs with -- the new row appears on its own via
   * the existing groupUpdated() -> rebuild() connection, nothing further
   * needed here. **The rules in the same turn**: the group is never
   * published with rules other than the ones asked.
   * @param name The group's name; one TextRules::validateName() refuses creates nothing (groupCreated() with ID_INVALID).
   * @param color Optional explicit hex color (CreateGroupScreen.qml's own color swatch); empty auto-assigns one, same as Core::createCustomGroup()'s own default.
   * @param add_mode "off", "contactsOnline" or "allContacts"; an unknown name creates nothing (groupCreated() with ID_INVALID).
   * @param remove_after_days 0 for never.
   */
  Q_INVOKABLE void createGroup( const QString& name, const QString& color, const QString& add_mode, int remove_after_days );

  /** @brief Adds user_id to group_id's membership -- see Core::addUserToGroup(). */
  Q_INVOKABLE void addUserToGroup( VNumber group_id, VNumber user_id );

  /**
   * @brief Brings user_id into group_id the way it joins: invites one of our Contacts with text, adds a 5.x peer directly.
   *
   * **Core decides which, not the user** (Core::inviteOrAddToGroup()):
   * a 5.x peer cannot accept anything, so AddGroupMemberScreen.qml
   * offers one action, "Invite", for both. **Says why, from Core's one
   * reason** (GroupRefusal): the screen shows the sentence under its
   * field and stays. Worded only the reasons that can reach that
   * screen -- it lists only addable Contacts not in the group and not
   * invited, live, so what is left is losing the admin role while it is
   * open and a text over the chat text's limit; any other refusal reads
   * "Could not invite <name>.". GroupRefusalWords' texts stay the
   * console's: these are the GUI's own, translated. **A peer met
   * directly becomes a Contact first** (CoreClient::inviteOrAddToGroup()),
   * the "All" list's rows that say "Becomes your contact", and only when
   * nothing else would refuse the invitation. groupInvitationAnswered()
   * brings the answer.
   */
  Q_INVOKABLE void inviteToGroup( VNumber group_id, VNumber user_id, const QString& text );

  /** @brief Withdraws a pending invitation of group_id -- see Core::withdrawGroupInvitation(). */
  Q_INVOKABLE void withdrawGroupInvitation( VNumber group_id, const QString& invitation_id );

  /** @brief Renames and/or recolors a group -- see Core::updateGroupIdentity(). */
  Q_INVOKABLE void updateGroupIdentity( VNumber group_id, const QString& name, const QString& color_hex );

  /**
   * @brief Sets png_bytes, the crop screen's square, as a group's new avatar -- see Core::updateGroupAvatar().
   *
   * Bytes, never a file, as AppController::updateAvatar(). Empty changes
   * nothing, with a warning.
   */
  Q_INVOKABLE void updateGroupAvatar( VNumber group_id, const QByteArray& png_bytes );

  /** @brief Removes the local user from group_id -- see Core::leaveGroup(). Never admin-gated; a no-op if group_id isn't a CustomGroup the local user is a member of. */
  Q_INVOKABLE void leaveGroup( VNumber group_id );

  /** @brief Removes user_id from group_id's membership -- see Core::removeUserFromGroup(). */
  Q_INVOKABLE void removeUserFromGroup( VNumber group_id, VNumber user_id );

  /** @brief Promotes or demotes user_id as an admin of group_id -- see Core::setGroupAdmin(). */
  Q_INVOKABLE void setGroupAdmin( VNumber group_id, VNumber user_id, bool is_admin );

  /** @brief Claims admin of group_id, a group with no admin at all -- see Core::claimGroupAdmin(). */
  Q_INVOKABLE void claimGroupAdmin( VNumber group_id );

  /** @brief Sets group_id's rules -- see Core::setGroupRules(): add_mode "off", "contactsOnline" or "allContacts", remove_after_days 0 for never. An unknown mode changes nothing. */
  Q_INVOKABLE void setGroupRules( VNumber group_id, const QString& add_mode, int remove_after_days );

  /**
   * @brief Asks which members of group_id do not see each other; groupMembersOutOfSightAnswered() brings the pairs.
   *
   * For the admin's note on GroupDetailScreen.qml. **Deliberately an
   * ask, not a groupAsMap() field**: Core computes it pair by pair from
   * each member's declared circles, and tells no change of it when two
   * peers' circles change between themselves, so the published state
   * cannot carry it. Each pair and the list come in groupAsMap()'s order
   * of members.
   */
  Q_INVOKABLE void requestGroupMembersOutOfSight( VNumber group_id );

  /**
   * @brief Asks who group_id refuses by our circles; groupSightBlockersAnswered() brings them.
   *
   * For the Invite page, which greys each with its reason rather than
   * refusing after the tap. An ask, as requestGroupMembersOutOfSight() is.
   */
  Q_INVOKABLE void requestGroupSightBlockers( VNumber group_id );

  /**
   * @brief The full field set for one group, for GroupDetailScreen.qml -- deliberately not extra list-model roles.
   *
   * Same "one full record for one screen" reasoning as UserListModel::
   * userAsMap() -- ChatListDelegate's own list rows never display a
   * member list.
   *
   * **Deliberately excludes Group::PrivateGroup.** Core::resolveChatParticipants()
   * lazily materializes one the first time a private 1:1 chat is actually
   * used (see its own doc comment) -- a real GroupManager::findGroup() hit
   * from then on, but purely internal bookkeeping (relay routing's own
   * group_uuid), never a "group chat" a screen should render as one. Every
   * QML caller (ConversationScreen.qml's own isCustomGroup/isGroupChat,
   * MessageBubble.qml's per-sender-name header) uses "this map came back
   * non-empty" as its only signal that group_id is a real CustomGroup/
   * Default chat -- without this exclusion, a private chat with a peer
   * this installation has actually messaged at least once would
   * incorrectly satisfy that check the moment its own PrivateGroup exists,
   * misrouting its conversation header to GroupDetailScreen and showing a
   * spurious sender-name label on every one of that peer's own bubbles.
   * Found via a real two-instance manual test, not a unit test -- neither
   * side's own fixture ever exercises resolveChatParticipants() enough to
   * materialize the PrivateGroup first.
   *
   * **The members in one order on every device and every run**: you
   * first, then the others by display name (NameCollator: the app's
   * language, case ignored, numbers by value), their uuid between equal
   * names. adminIds follow the same order. **Deliberately the admins
   * are not moved up**: a member row marks an admin by its label, as
   * WhatsApp's group info does. pendingInvitations come oldest first,
   * then by name, then by uuid.
   * @param group_id The group to look up.
   * @return An empty map if group_id is not currently known, or is known only as a PrivateGroup.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap groupAsMap( VNumber group_id ) const;

  /**
   * @brief The header fields (title/colorHex/avatarVersion) for whichever row chat_id currently has, group or private chat alike -- unlike groupAsMap(), works for a private chat too.
   *
   * For Shell.qml's own click-through when a desktop notification/tray
   * click names a chat_id with no screen already open for it --
   * ConversationScreen.qml needs these three fields up front, the same
   * ones ChatsScreen.qml/ContactsScreen.qml already pass it straight
   * off this model's own roles.
   * @return An empty map if chat_id has no row at all right now.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap chatAsMap( VNumber chat_id ) const;

  /**
   * @brief Sum of the unreadCount of every row not archived -- what waits in all, outside the window (AppBadge) and on an open chat's Back.
   *
   * Computed on demand, not cached -- the row list is small enough that
   * summing it is cheaper than keeping a second number in sync.
   * **An archived chat's unread count is left out**: the chat stays
   * archived when a message arrives, and its count shows on the Archive
   * row instead (archivedUnreadCount()).
   */
  [[nodiscard]] int totalUnreadCount() const;

  /** @brief totalUnreadCount() without the Default chat's while that is aside, its icon saying its own -- the Chats tab's badge. */
  [[nodiscard]] int listUnreadCount() const;

  /** @brief The Default chat's unread messages -- its icon's badge; 0 with no row for it. */
  [[nodiscard]] int defaultChatUnreadCount() const;

  /** @brief True while the Default chat has a row. */
  [[nodiscard]] bool hasDefaultChat() const;

  /** @brief True while the Default chat has an icon of its own in the side bar, and no row in the chat list. */
  [[nodiscard]] bool isDefaultChatAside() const noexcept;
  void setDefaultChatAside( bool aside );

  /** @brief chatAsMap() of the Default chat, empty with no row for it. */
  [[nodiscard]] Q_INVOKABLE QVariantMap defaultChatAsMap() const;

  /**
   * @brief totalUnreadCount() without chat_id's own unread -- what waits in the other chats, the number on an open chat's Back.
   *
   * Read it in a binding through totalUnreadCount() (its signal is this
   * one's too). An archived chat_id takes nothing away: its count is not
   * in the total.
   */
  [[nodiscard]] Q_INVOKABLE int unreadCountOutside( VNumber chat_id ) const;

  /**
   * @brief The unread chat after chat_id, or the first when it is none of them: what a click on the Chats tab goes to.
   *
   * Of the chats listUnreadCount() counts, in the list's order, the muted
   * ones after all the others: they called nobody. After the last, the
   * first again.
   * @param chat_id Where the person was taken last; 0 for nowhere.
   * @return ID_INVALID when nothing is unread.
   */
  [[nodiscard]] Q_INVOKABLE VNumber nextUnreadChatId( VNumber chat_id ) const;

  /** @brief Sum of the unreadCount of every archived row -- the Archive row's badge. */
  [[nodiscard]] int archivedUnreadCount() const;

  /** @brief How many rows are archived -- the Archive row shows while it or a BeeBEEP 5.x archive is there. */
  [[nodiscard]] int archivedChatCount() const;

  /** @brief True while Core::chatsWithWaitingMessages() is not empty. */
  [[nodiscard]] bool anyWaiting() const;

signals:
  /** @brief Emitted whenever totalUnreadCount() or archivedUnreadCount() could have changed -- any onUnreadCountChanged(), rebuild() or chat archived. */
  void totalUnreadCountChanged();

  /** @brief Emitted when hasDefaultChat() changed: the local user joined or left it. */
  void hasDefaultChatChanged();

  /** @brief Emitted whenever archivedChatCount() could have changed -- rebuild() or Core::chatArchivedChanged(). */
  void archivedChatCountChanged();

  /** @brief Emitted when anyWaiting() changed -- a chat's first message waiting, or the last one leaving. */
  void anyWaitingChanged();

  /** @brief createGroup()'s answer: the new group's id, ID_INVALID when Core refused it (a name it does not take, an unknown add mode). Its row is already there. */
  void groupCreated( VNumber group_id );

  /** @brief inviteToGroup()'s answer: refusal_text empty when the invitation went or the 5.x peer was added, else the sentence to show, translated. */
  void groupInvitationAnswered( VNumber group_id, VNumber user_id, const QString& refusal_text );

  /** @brief requestGroupMembersOutOfSight()'s answer: each pair a list of two member ids. */
  void groupMembersOutOfSightAnswered( VNumber group_id, const QVariantList& pairs );

  /** @brief requestGroupSightBlockers()'s answer: the refused person's id, as a string, to the blocking member's display name; empty when we refuse it ourselves. */
  void groupSightBlockersAnswered( VNumber group_id, const QVariantMap& blockers );

private:
  struct Row
  {
    VNumber chatId{ ID_INVALID };
    QString title;
    QString colorHex;
    qint64 avatarVersion{ 0 };
    int unreadCount{ 0 };
    QString lastMessageText;
    QDateTime lastMessageTimestamp;
    bool isGroup{ false };
    bool lastMessageIsOwn{ false };
    int lastMessageReceiptState{ 0 };
    bool lastMessageHasAttachment{ false };
    bool lastActivityIsReaction{ false };
    bool lastMessageIsVoiceMessage{ false };
    bool isLegacy{ false };
    QString legacyVersion;
    QString presence;
    bool isOnline{ false };
  };

  void rebuild();

  /** @brief Every row as the state has them, in the list's order, each chat's unread count the state's (0 when absent). */
  [[nodiscard]] QList<Row> rowsFromState() const;

  /** @brief Which rows a catch-up repaints, in which roles. */
  enum class Repaint
  {
    EveryRow,    /**< A person or a group changed: every row kept, in every role, as a sign to whatever follows the list. */
    ChangedRoles /**< A picture: only the roles that differ from what the views were told; nothing for a row unchanged. */
  };

  /**
   * @brief The rows brought to the state's, by chat id -- each gone row removed, each moved row moved, each new one inserted, the rest repainted as repaint says.
   *
   * **Deliberately never a reset**: a reset takes the list back to its top
   * and the focus off its row. **A picture repaints only what changed**: it
   * reads every row, and on a slow computer repainting them all outlasts
   * the hold's second and brings the next hold.
   */
  void catchUp( Repaint repaint );

  /** @brief Signals the roles of row that repaint names: all of them, or those that differ from what its views were told (nothing when none does). */
  void signalRow( int row, Repaint repaint );

  /**
   * @brief The order of the merged section: the most recent message first, then the chats with no message by name.
   *
   * Names by collator (NameCollator: case ignored, numbers by value, as
   * every list of names); **the chat id between equals**, so two chats of
   * one name and one minute never swap places from one rebuild to the next.
   */
  [[nodiscard]] static bool rowPrecedes( const Row& a, const Row& b, const QCollator& collator );

  /** @brief a's activity is strictly newer than b's: a message where b has none, or a later one. */
  [[nodiscard]] static bool isNewerActivity( const Row& a, const Row& b );

  /** @brief Whether the private chat with user_id is listed: it has a message, or a draft. */
  [[nodiscard]] bool hasPrivateRow( VNumber user_id ) const;

  /** @brief Builds a private chat's row from its user and Core's last message and reaction -- rebuild() and onChatDraftChanged() alike. */
  [[nodiscard]] Row makePrivateRow( const User& user, int unread_count ) const;

  /**
   * @brief Core::chatDraftChanged()'s own listener: repaints the row's draft roles in place.
   *
   * **Deliberately never moves a row**: the order stays the last message's
   * time, so a typed word never reshuffles the list. The one exception is a
   * private chat with no message: its first draft inserts its row, among the
   * chats with no message by name, and the draft cleared removes it.
   */
  void onChatDraftChanged( VNumber chat_id );

  /** @brief Builds one row from its chat identity plus its last message (all the message-derived fields in one place, for rebuild() and onChatMessageAdded() alike). */
  [[nodiscard]] Row makeRow( VNumber chat_id, const QString& title, const QString& color_hex, qint64 avatar_version, int unread_count, const ChatMessage& last_message, const ChatLastReaction& last_reaction, bool is_group ) const;

  /**
   * @brief Fills row's preview fields from whichever of last_message/last_reaction is the more recent event.
   *
   * A reaction newer than the chat's last message wins the preview line
   * and the recency ordering (WhatsApp's own behavior); otherwise, or
   * when there is no reaction at all, applyLastMessage() runs as before.
   * The one place both rebuild() and the two live-update paths funnel
   * through, so a removal falling back to the last message and a newer
   * message replacing a reaction preview are the same code.
   * @param row The row to fill.
   * @param last_message The chat's last message (may be invalid).
   * @param last_reaction The chat's last reaction (may be invalid).
   */
  void applyLastActivity( Row& row, const ChatMessage& last_message, const ChatLastReaction& last_reaction ) const;

  /** @brief The preview line for a reaction: "You reacted with 👍", "Reacted with 👍" (a private chat), or "<Name> reacted with 👍" (a group). */
  [[nodiscard]] QString reactionPreviewText( const ChatLastReaction& last_reaction, bool is_group ) const;

  /** @brief Core::chatMessageReactionChanged()'s own listener: re-derives the chat's preview from Core::lastMessages()/lastReactions() and moves the row up if the activity got newer. */
  void onChatMessageReactionChanged( VNumber chat_id );

  /**
   * @brief Core::chatMessageReceiptChanged()'s own listener: repaints the preview's receipt when the message is the chat's last one.
   *
   * **Patched in place, from the signal's summary**: the row never moves
   * for a receipt (its time is the message's), and nothing else of the
   * preview changed.
   */
  void onChatMessageReceiptChanged( VNumber chat_id, const QUuid& message_uuid, const ChatMessageReceiptSummary& summary );

  /**
   * @brief Shared tail of onChatMessageAdded()/onChatMessageReactionChanged(): moves row to its place in the merged section (never the pinned Default chat) and repaints its preview roles.
   *
   * Its place against the rows as they stand, above every row whose
   * activity is not strictly newer (isNewerActivity()): whatever order one
   * publication's signals come in, each places its own row, so the list
   * ends sorted by time. **Deliberately not rowPrecedes()**: between two
   * of one millisecond the chat just told goes above, as WhatsApp puts the
   * chat that just spoke on top; a rebuild orders them by name.
   */
  void moveToPlaceAndRepaint( int row, VNumber chat_id );

  /** @brief Whether chat_id is archived, by hand or as a hidden peer's chat: the published chats and users of the same turn. */
  [[nodiscard]] bool isChatArchived( VNumber chat_id ) const;

  /** @brief groupAsMap()'s order of members: you first, then by display name, the uuid between equal names. */
  [[nodiscard]] bool memberPrecedes( VNumber one_id, VNumber other_id, const QCollator& collator ) const;

  /** @brief Copies the message-derived fields of last_message onto row -- see makeRow(). */
  void applyLastMessage( Row& row, const ChatMessage& last_message ) const;

  /**
   * @brief Returns what a chat row's second line should show for message -- its own text() unless that's empty, in which case a translated placeholder for whichever attachment-less/text-less case applies.
   *
   * A file-only message (ChatMessage::hasAttachment(), no caption typed)
   * has an empty text() -- shown as a blank second line before this
   * existed, now ChatMessagePreview::attachmentText() instead ("Sent a
   * file", or "Voice message (mm:ss)" for a voice note). An invalid message (no last
   * message at all for this chat yet, e.g. a brand-new CustomGroup) is
   * the other empty-text() case; still returns an empty QString for that
   * one, ChatListDelegate.qml's own `visible: model.lastMessageText.length > 0`
   * guard already hides the whole second line for it.
   *
   * In a group chat (is_group) a message from someone else is prefixed
   * with the sender's display name ("Giulia: ..."), the way every
   * mainstream messenger disambiguates a multi-party preview; the local
   * user's own messages get no prefix -- the row shows their receipt
   * ticks instead (LastMessageIsOwnRole).
   */
  [[nodiscard]] QString lastMessagePreviewText( const ChatMessage& message, bool is_group ) const;

  /** @brief Applies unreadCountChanged() to the matching row in place -- a full rebuild() would be wasteful for something this frequent. */
  void onUnreadCountChanged( VNumber chat_id, int unread_count );

  /** @brief Repaints chat_id's row's "@" on unreadMentionCountChanged() -- the role reads the published state. */
  void onUnreadMentionCountChanged( VNumber chat_id );

  /**
   * @brief Rebuilds if message's chat has no row yet (a private chat's very first message, see rebuild()'s own comment); otherwise patches that row's own last-message preview in place.
   *
   * The in-place patch is skipped if message is older than whatever the
   * row already shows -- a message written offline is placed back in
   * time, and a message held for lack of disk space is shown again once
   * saved; comparing timestamps here is what keeps the preview from
   * regressing to stale text.
   */
  void onChatMessageAdded( const ChatMessage& message );

  [[nodiscard]] int rowForChatId( VNumber chat_id ) const;

  /** @brief Index of the first row below the pinned Default chat (0 if the Default chat isn't shown at all) -- where the merged, recency-sorted section starts. */
  [[nodiscard]] int mergedSectionStart() const;

  CoreClient& m_client;
  QList<Row> m_rows;
  bool m_defaultChatAside{ false };
  ShownRowValues* mp_shownRows{ nullptr }; /**< Owned as a child; what the views were told of each row, for catchUp(). */
  bool m_hadDefaultChat{ false }; /**< What hasDefaultChatChanged() last said, so it is said only on a change. */
  bool m_anyWaiting{ false }; /**< What anyWaitingChanged() last said, so it is said only on a change. */

};

#endif // MM_CHATLISTMODEL_H
