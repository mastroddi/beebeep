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


#ifndef MM_PLUGINOUTBOXENTRY_H
#define MM_PLUGINOUTBOXENTRY_H

#include <QByteArray>
#include <QJsonObject>
#include <QMetaType>
#include <QUuid>

/**
 * @brief One DeliveryClass::Durable PluginData waiting for its receipt: the row of the plugin_outbox table.
 *
 * The pending-message persistence BeeBEEP has is tied to ChatMessage rows
 * (the recipient states inside the message's JSON, acked by a
 * ChatMessageReceipt keyed by the message uuid), so a Durable plugin
 * message has a row of its own: written before the first try, re-posted at
 * start and on the tick while unacked, deleted on the peer's Ack. Keyed by
 * (session, recipient, sequence). A plain data holder: bare fields.
 */
struct PluginOutboxEntry
{
  QUuid sessionId;
  QUuid recipientId;
  quint32 sequence{ 0 };
  QByteArray messageBytes;   /**< The whole Message::Type::PluginData data(): the kind byte and the payload, sent as they are. */
  qint64 createdAtMsecs{ 0 }; /**< Epoch milliseconds, for the row's age in a listing; never compared across peers. */

  [[nodiscard]] bool isValid() const noexcept { return !sessionId.isNull() && !recipientId.isNull() && sequence > 0; }
  [[nodiscard]] bool operator==( const PluginOutboxEntry& other ) const = default;

  /** @brief The JSON persisted inside the row's encrypted payload. */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /** @brief Reads what toJsonObject() wrote; invalid when a key field is missing. */
  [[nodiscard]] static PluginOutboxEntry fromJsonObject( const QJsonObject& json );
};

Q_DECLARE_METATYPE( PluginOutboxEntry )

#endif // MM_PLUGINOUTBOXENTRY_H
