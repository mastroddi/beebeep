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

#ifndef MM_CHATMESSAGEPREVIEW_H
#define MM_CHATMESSAGEPREVIEW_H

#include "CoreTypes.h"
#include "GroupInvitationAnswer.h"
#include "PluginInvitationAnswer.h"
#include "PluginMissedAttempt.h"

#include <QString>

struct PluginSession;

class ChatMessage;
class ChatPreviewSource;
struct ChatMessageAttachment;

/**
 * @namespace ChatMessagePreview
 * @brief The one-line text standing in for a message without text -- the chat list's preview and the desktop notification.
 *
 * **Deliberately shared**: ChatListModel and NotificationController both
 * summarize the same message, and a voice note must read the same in
 * both ("Voice message (00:04)", mm:ss like MessageBubble.qml's own
 * player), not as a generic file.
 */
namespace ChatMessagePreview
{

/**
 * @brief "Voice message (mm:ss)" for a voice note ("Voice message" when its duration is unknown), "Sent a file" for any other attachment.
 * @param attachment The message's attachment; its isVoiceMessage/durationMs decide the wording.
 */
[[nodiscard]] QString attachmentText( const ChatMessageAttachment& attachment );

/**
 * @brief What a reply quotes for a message without text: "Voice message (mm:ss)" for a voice note, the file name for any other attachment, empty for none.
 *
 * Unlike attachmentText(), a quoted file shows its name -- the quote sits
 * next to a file glyph (quotedAttachmentIconName()), so "Sent a file"
 * would say less than the name itself.
 * @param attachment A ChatMessage::replyToAttachment() snapshot, or the quoted message's own attachment.
 */
[[nodiscard]] QString quotedAttachmentText( const ChatMessageAttachment& attachment );

/** @brief The Icon.qml name that goes with quotedAttachmentText(): "mic" for a voice note, "file" for any other attachment, empty for none. */
[[nodiscard]] QString quotedAttachmentIconName( const ChatMessageAttachment& attachment );

/** @brief "Invitation to <group>" -- an invitation's one line where its text is empty. */
[[nodiscard]] QString invitationText( const QString& group_name );

/**
 * @brief The one line an answer to a group invitation reads as: the conversation's system line, the chat list's preview and the notification alike.
 *
 * "You accepted / declined the invitation to <group>" for our own answer,
 * "<name> accepted / declined the invitation to <group>" for another's,
 * "The invitation to <group> is no longer valid" for the inviter's
 * "no longer valid", whoever sent it. Our own acceptance sent by itself
 * (Core::acceptsGroupInvitationsFromContacts()) reads "<inviter> added you
 * to <group>": nobody was asked.
 * @param answer The answer block.
 * @param is_own True when the local user sent it.
 * @param sender_name The sender's display name (unused for our own).
 * @param group_name The group's name; empty gives the line without it ("You declined the invitation").
 * @param automatic True when the answer is an automatic reply (ChatMessage::isAutoResponse()).
 * @param inviter_name The inviter's display name, for our own automatic acceptance.
 */
[[nodiscard]] QString invitationAnswerText( GroupInvitationAnswer::Answer answer, bool is_own, const QString& sender_name, const QString& group_name,
                                            bool automatic = false, const QString& inviter_name = QString() );

/** @brief "Invitation to <plugin> (<mode>)" -- a plugin session invitation's one line; without the mode's name when it is empty. */
[[nodiscard]] QString pluginInvitationText( const QString& plugin_name, const QString& mode_name );

/**
 * @brief The one line an answer to a plugin session invitation reads as: the conversation's line, the chat list's preview and the notification alike.
 *
 * "You accepted / declined the invitation to <plugin> (<mode>)" for our
 * own answer, "<name> accepted / declined ..." for another's; busy reads
 * "<name> is already in a session" ("You are already in a session"), unavailable
 * "<name> does not have <plugin>" ("You do not have <plugin>"). Of a game, unavailable may also mean that the games are turned
 * off there: "The invitation to <plugin> could not be accepted", whoever answered -- the invitation's own row says why.
 * @param answer The answer block.
 * @param is_own True when the local user sent it.
 * @param sender_name The sender's display name (unused for our own).
 * @param plugin_name The plugin's name; empty gives the line without it.
 * @param mode_name The mode's name, shown in parentheses when not empty.
 * @param is_game The plugin is known to be a game.
 */
[[nodiscard]] QString pluginInvitationAnswerText( PluginInvitationAnswer::Answer answer, bool is_own, const QString& sender_name, const QString& plugin_name, const QString& mode_name,
                                                  bool is_game );

/**
 * @brief What became of a missed attempt, as its call badge says it under the mode: "Missed", "Not reachable".
 *
 * Received (sent by the inviter, or written here): "Missed", "Missed: you
 * were away" for Unreachable, "Missed: you were busy" for Busy. Our own
 * (the pager's, sent): "Not reachable".
 * @param reason The attempt's reason; nullopt (unknown here) gives "Missed".
 * @param is_own True when the local user sent it.
 */
[[nodiscard]] QString missedAttemptOutcomeText( std::optional<PluginMissedAttempt::Reason> reason, bool is_own );

/**
 * @brief The one line a missed attempt reads as: the conversation's line, the chat list's preview and the notification alike.
 *
 * The badge's own words on one line, "<mode> · <outcome>"
 * (missedAttemptOutcomeText()): "Voice call · Missed", "Voice call ·
 * Missed: you were busy", "Voice call · Not reachable". **Deliberately no
 * name**: the chat's row, the conversation and the notification's title
 * already say who. **Never "a call"**: every mode that rings shares it,
 * named by the mode (the plugin's name when the mode has none).
 * @param reason The attempt's reason; nullopt (unknown here) gives the generic line.
 * @param is_own True when the local user sent it.
 * @param plugin_name The plugin's name, used when mode_name is empty.
 * @param mode_name The mode's name.
 */
[[nodiscard]] QString pluginMissedAttemptText( std::optional<PluginMissedAttempt::Reason> reason, bool is_own, const QString& plugin_name, const QString& mode_name );

/** @brief The line a non-contact's call, screen share or game invitation leaves (PluginMissedAttempt::Reason::NotAContact), by the mode's kind: "%1 tried to call you". */
[[nodiscard]] QString notAContactLineText( const std::optional<PluginManifest>& manifest, const PluginMissedAttempt& attempt, const QString& sender_name, const QString& mode_name );

/** @brief Under that line: why nothing rang; for a screen share or a game while sender_name is not a contact yet (ask_again), what to do -- nothing is joined from a line. */
[[nodiscard]] QString notAContactWhyText( const std::optional<PluginManifest>& manifest, const PluginMissedAttempt& attempt, const QString& sender_name, bool ask_again );

/**
 * @brief Where a ring that was taken stands, as its card says it: "In progress", "Ended 4m,12s", "Ended" (no length known), "Interrupted"; empty when it was never taken here.
 *
 * **The record first, the row after**: while the host holds the session its
 * record says it; once it is gone (a restart) the invitation row's own
 * ChatMessage::callLengthMsecs() does -- a length, or "Interrupted" for a
 * call BeeBEEP stopped during.
 * @param session The host's record of the ring's session, invalid once gone.
 * @param stored The invitation row's callLengthMsecs().
 */
[[nodiscard]] QString takenRingText( const PluginSession& session, std::optional<qint64> stored = std::nullopt );

/**
 * @brief The placeholder of a message deleted for everyone: "You deleted this message" for the sender, "This message was deleted" for the others.
 * @param is_own True when the local user deleted it.
 */
[[nodiscard]] QString deletedText( bool is_own );

/** @brief A poll's one line: its sign, then the question -- the chat list's preview, the notification and a reply's quote. */
[[nodiscard]] QString pollText( const QString& question );

/**
 * @brief A code message's one line: "Code: " and its first line that is not blank, trimmed -- the chat list's preview, the notification and a reply's quote.
 *
 * **Never the code itself**: ten lines of source in a toast or a quote
 * say less than the word and the line that opens it. "Code" alone when
 * every line is blank.
 */
[[nodiscard]] QString codeText( const QString& code );

/**
 * @brief BEEP's preview row of a message it does not take, as one line: its text's first characters, "Code: ..." for a code, "Sent a file", "Voice message (mm:ss)".
 * @param preview_row A row whose ChatMessage::isDefaultChatPreview() is true.
 */
[[nodiscard]] QString defaultChatPreviewText( const ChatMessage& preview_row );

/**
 * @brief The one line a message stands for where its own text will not do: a deleted message, an invitation, an answer to one, a poll, a code, an attachment; empty otherwise.
 *
 * **An invitation and an answer always read as themselves**, even with a
 * text of their own: "Join us" alone in the chat list would not say it is
 * an invitation. The group's name comes from the group held, else the
 * invitation itself; an answer's sender from the users.
 * @param message The message to stand for; its own text is used only when none of the cases above applies.
 * @param source Where the users, the groups and the plugins are read: Core itself, or the state it published.
 */
[[nodiscard]] QString standInText( const ChatMessage& message, const ChatPreviewSource& source );

/**
 * @brief The name a message shows for user_id, its sender or a quotation's author: the user's display name, or "Unknown" when the row is gone.
 *
 * **The last resort only**: a message keeps its sender's local id, never
 * their uuid, so a row that is gone (a damaged database) cannot give back
 * a name; the inactive-user sweep hides anyone with messages instead of
 * erasing them, so this should never show.
 */
[[nodiscard]] QString senderName( const ChatPreviewSource& source, VNumber user_id );

/**
 * @brief The name message shows for its sender: a stranger's or a venue's as its packet carried it (ChatMessage::publicSender()), its key's short fingerprint when it carried none, else senderName( source, senderId() ).
 *
 * **The one place a row's sender becomes a name**: a row from
 * ID_PUBLIC_SENDER has no user to look up.
 */
[[nodiscard]] QString senderName( const ChatPreviewSource& source, const ChatMessage& message );

}

#endif // MM_CHATMESSAGEPREVIEW_H
