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

#ifndef MM_CHATMENTIONSCANNER_H
#define MM_CHATMENTIONSCANNER_H

#include "ChatMention.h"

#include <QList>
#include <QString>
#include <QUuid>

/**
 * @class ChatMentionScanner
 * @brief Finds who a group message's final text calls with "@Name": the ChatMention list its sender puts on the wire.
 *
 * Pure: no Core, no state -- the chat's members, their names as the
 * composer shows them and the composer's hints come in, the mentions come
 * out. Core::sendChatMessage() runs it for a group only.
 *
 * **Deliberately the text decides, the composer only helps**: a name
 * deleted while writing is simply not found, the composer need not track
 * every edit of its field, and the console or a bot mentions someone by
 * writing "@Name". The rules:
 * - an "@" counts at the start of the text or after a space, a
 *   punctuation mark or a symbol (an emoji), so "luca@studio.it" mentions
 *   nobody;
 * - after it, the **longest** member name that matches, ignoring case,
 *   followed by the end of the text, a space, a punctuation mark or a
 *   symbol ("@Giulia Rossi" before "@Giulia");
 * - **two members with one name**: the composer's hint (the person picked
 *   in its list) decides; without one, both are mentioned;
 * - "@all" (everyoneWord(), the same word in every language) calls every
 *   member, even where a member is called "all" too;
 * - the local user is never mentioned, nor anyone not among the members.
 */
class ChatMentionScanner
{
public:
  /** @brief One member of the chat, as the composer lists it. */
  struct Member
  {
    QUuid userUuid;
    QString name;
  };

  /** @brief "all": the word that calls everyone in the group, never translated -- the text reaches readers of other languages, and 5.x clients, unchanged. */
  [[nodiscard]] static QString everyoneWord();

  /**
   * @brief Returns the mentions text makes, in the order they appear.
   * @param text The message's final text.
   * @param members The chat's members; the local user among them is skipped.
   * @param hints The people picked in the composer's list: they decide between members sharing one name.
   * @param local_user_uuid The local user's uuid, never mentioned.
   * @return At most ChatMention::c_maxMentions mentions.
   */
  [[nodiscard]] static QList<ChatMention> scan( const QString& text, const QList<Member>& members, const QList<QUuid>& hints, const QUuid& local_user_uuid );
};

#endif // MM_CHATMENTIONSCANNER_H
