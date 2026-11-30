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

#ifndef MM_CONNECTIONTESTREQUESTPAYLOAD_H
#define MM_CONNECTIONTESTREQUESTPAYLOAD_H

#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @class ConnectionTestRequestPayload
 * @brief A connection test's question to the BeeBEEP that answered its dial: "is the address I dialed yours, how do you see me, can you reach me back?"
 *
 * Sent by the requester right after the test's own dial reached a
 * handshake (Core::startConnectionTest()), and answered with a
 * ConnectionTestReplyPayload carrying the same test id.
 *
 * **No listen port of the requester's**: the answerer dials back only the
 * listening port the requester's Hello declared, the one the handshake
 * proved. A second copy here could only be trusted by mistake.
 *
 * **The link id names the link the test dialed** (both ends know it since
 * the Hello): the answerer reads the requester's address on that link, the
 * one the test is about, and falls back to the peer's primary link when
 * that one is already gone (a duplicate closed).
 */
class ConnectionTestRequestPayload
{
public:
  /** @brief Constructs an empty request; isValid() is false. */
  ConnectionTestRequestPayload() = default;
  /**
   * @brief Constructs a request.
   * @param test_id The test's own id, echoed by the reply.
   * @param dialed_host The address the requester dialed, as text (never a host name: the name was looked up first).
   * @param dialed_port The TCP port the requester dialed.
   * @param link_id The id of the link the test dialed; 0 when the test found the peer already linked.
   */
  ConnectionTestRequestPayload( const QUuid& test_id, const QString& dialed_host, quint16 dialed_port, quint64 link_id );

  /** @brief True when the request names a test. */
  [[nodiscard]] inline bool isValid() const noexcept;
  [[nodiscard]] inline const QUuid& testId() const noexcept;
  [[nodiscard]] inline const QString& dialedHost() const noexcept;
  [[nodiscard]] inline quint16 dialedPort() const noexcept;
  [[nodiscard]] inline quint64 linkId() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated or names no test; a newer version's trailing fields are ignored.
   * @return Reconstructed ConnectionTestRequestPayload; default-constructed on failure.
   */
  [[nodiscard]] static ConnectionTestRequestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_testId;
  QString m_dialedHost;
  quint16 m_dialedPort{ 0 };
  quint64 m_linkId{ 0 };
};

// Inline Functions
inline bool ConnectionTestRequestPayload::isValid() const noexcept { return !m_testId.isNull(); }
inline const QUuid& ConnectionTestRequestPayload::testId() const noexcept { return m_testId; }
inline const QString& ConnectionTestRequestPayload::dialedHost() const noexcept { return m_dialedHost; }
inline quint16 ConnectionTestRequestPayload::dialedPort() const noexcept { return m_dialedPort; }
inline quint64 ConnectionTestRequestPayload::linkId() const noexcept { return m_linkId; }

Q_DECLARE_METATYPE( ConnectionTestRequestPayload )

#endif // MM_CONNECTIONTESTREQUESTPAYLOAD_H
