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


#ifndef MM_PLUGINDATAPAYLOAD_H
#define MM_PLUGINDATAPAYLOAD_H

#include "DeliveryClass.h"

#include <QByteArray>
#include <QMetaType>
#include <QUuid>

/**
 * @class PluginDataPayload
 * @brief The opaque half of Message::Type::PluginData: a plugin's own bytes inside one session, with what the host needs to route and deliver them.
 *
 * Framed by packPluginData() under PluginDataKind::Data. BeeBEEP never
 * reads bytes(): it delivers them to the session named by sessionId(), in
 * sequence order per sender, as hard as deliveryClass() asks -- and that
 * is all it knows. The sequence is per session and per sender (a relayed
 * path may duplicate or reorder); a gap is told to the plugin only through
 * the numbers it is handed, since its own protocol repairs itself.
 *
 * **deadlineMsecs() is relative to the send, never a wall clock** (a
 * peer's clock may be wrong): meaningful for DeliveryClass::Bounded only,
 * zero otherwise.
 *
 * **A delivery class past the sentinel is decoded as-is**, like
 * PluginSessionControlPayload's action: hasKnownDeliveryClass() says
 * whether this build knows it, and the reader refuses, not the payload.
 */
class PluginDataPayload
{
public:
  /** @brief Constructs an empty payload: null session, sequence 0, Durable, no deadline, no bytes. */
  PluginDataPayload() = default;

  /**
   * @brief Constructs a payload for one session.
   * @param session_id The session the bytes belong to.
   * @param sequence The sender's sequence number in that session, starting at 1.
   * @param delivery_class How hard to deliver it.
   * @param deadline_msecs For Bounded only: how long from the send the bytes are still worth delivering.
   * @param bytes The plugin's own bytes, opaque to BeeBEEP.
   */
  PluginDataPayload( const QUuid& session_id, quint32 sequence, DeliveryClass delivery_class, quint32 deadline_msecs, const QByteArray& bytes );

  /** @brief The session the bytes belong to. */
  [[nodiscard]] inline const QUuid& sessionId() const noexcept;

  /** @brief The sender's sequence number in that session. */
  [[nodiscard]] inline quint32 sequence() const noexcept;

  /** @brief The delivery class, as this build's enum; meaningful only when hasKnownDeliveryClass(). */
  [[nodiscard]] inline DeliveryClass deliveryClass() const noexcept;

  /** @brief The delivery class's raw wire value, whatever it is. */
  [[nodiscard]] inline quint8 rawDeliveryClass() const noexcept;

  /** @brief True when rawDeliveryClass() is one of this build's DeliveryClass values. */
  [[nodiscard]] inline bool hasKnownDeliveryClass() const noexcept;

  /** @brief For Bounded: milliseconds from the send after which the bytes are worthless; 0 for the other classes. */
  [[nodiscard]] inline quint32 deadlineMsecs() const noexcept;

  /** @brief The plugin's own bytes. */
  [[nodiscard]] inline const QByteArray& bytes() const noexcept;

  /**
   * @brief Serializes this payload into its binary network format (the payload's bytes only: packPluginData() adds the kind).
   * @return Versioned binary representation.
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, from unpackPluginData().
   * @param ok Optional output flag, false only if the buffer is truncated or below the oldest readable version.
   * @return The reconstructed payload; default-constructed on failure.
   */
  [[nodiscard]] static PluginDataPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_sessionId;
  quint32 m_sequence{ 0 };
  quint8 m_rawDeliveryClass{ static_cast<quint8>( DeliveryClass::Durable ) };
  quint32 m_deadlineMsecs{ 0 };
  QByteArray m_bytes;
};

inline const QUuid& PluginDataPayload::sessionId() const noexcept { return m_sessionId; }
inline quint32 PluginDataPayload::sequence() const noexcept { return m_sequence; }
inline DeliveryClass PluginDataPayload::deliveryClass() const noexcept { return static_cast<DeliveryClass>( m_rawDeliveryClass ); }
inline quint8 PluginDataPayload::rawDeliveryClass() const noexcept { return m_rawDeliveryClass; }
inline bool PluginDataPayload::hasKnownDeliveryClass() const noexcept { return m_rawDeliveryClass < static_cast<quint8>( DeliveryClass::NumDeliveryClasses ); }
inline quint32 PluginDataPayload::deadlineMsecs() const noexcept { return m_deadlineMsecs; }
inline const QByteArray& PluginDataPayload::bytes() const noexcept { return m_bytes; }

Q_DECLARE_METATYPE( PluginDataPayload )

#endif // MM_PLUGINDATAPAYLOAD_H
