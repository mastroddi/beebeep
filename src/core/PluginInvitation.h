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


#ifndef MM_PLUGININVITATION_H
#define MM_PLUGININVITATION_H

#include "PluginManifest.h"

#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QUuid>

#include <optional>

/**
 * @struct PluginInvitation
 * @brief The block a ChatMessage carries to invite its recipient into a plugin session.
 *
 * Plain data holder. A null sessionId is its own "no invitation" marker,
 * as GroupInvitation's null groupUuid: **the block's presence is the
 * message's kind**. The inviter is the message's sender; the text is
 * empty, the UI renders the card.
 *
 * **Deliberately a chat message, not a session control**: a
 * correspondence invite goes to a contact that is offline now and its
 * answer may come hours later, and only the chat pipeline's persisted
 * outbox, delivery ack, notification and history survive the sender's
 * restart -- as the group invitation's block already does.
 *
 * **The names and the store link travel with it** so that a peer without
 * the plugin renders the readable fallback from the block alone. **Never
 * a participant list**: a seat count only -- whoever declines is never
 * disclosed, and the final list comes with the session's Start.
 *
 * **The category travels too**: an invitee without the plugin cannot
 * know otherwise whether what it was invited to is a game, and the
 * administrator's category switch wants a disabled category's
 * invitation answered unavailable with nothing shown. Absent from a
 * format-12 sender: such an invitation is shown as the readable
 * fallback unless plugins are disabled altogether.
 */
struct PluginInvitation
{
  QUuid sessionId;          /**< The session this invitation is for; null for "no invitation". */
  QString pluginId;         /**< The plugin's stable id (PluginManifest::id). */
  quint32 pluginVersion{ 0 }; /**< The inviter's version of it. */
  QString pluginName;       /**< What the invitee reads, whether or not it has the plugin. */
  QString modeId;           /**< The mode's id (PluginMode::id). */
  QString modeName;         /**< What the invitee reads ("Correspondence", "Blitz"). */
  QString storeUrl;         /**< Where a peer without the plugin can get it; empty for none. */
  quint32 seats{ 2 };       /**< How many will play, the inviter included -- never who. */
  QDateTime expiresAt;      /**< After this (the inviter's clock) the invitation is void. */
  std::optional<PluginManifest::Category> category; /**< The plugin's category as the inviter's manifest declares it; nullopt from a sender that did not say. */
  bool continuesSession{ false }; /**< The host offers to continue the session sessionId, already running there, to a participant that lost it (its page or its device ended): accepting rejoins it, never a new game. */

  [[nodiscard]] bool isValid() const noexcept { return !sessionId.isNull() && !pluginId.isEmpty(); }
  [[nodiscard]] bool operator==( const PluginInvitation& other ) const = default;

  /** @brief The block as a ChatMessage's JSON row and the console show it (expiresAt as epoch ms, 0 for none). */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /** @brief A block from toJsonObject()'s shape; an absent field stays at its default. */
  [[nodiscard]] static PluginInvitation fromJsonObject( const QJsonObject& json );
};

Q_DECLARE_METATYPE( PluginInvitation )

#endif // MM_PLUGININVITATION_H
