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

#ifndef MM_CONNECTIONTESTREPLYPAYLOAD_H
#define MM_CONNECTIONTESTREPLYPAYLOAD_H

#include "ConnectionTestWayBack.h"

#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @class ConnectionTestReplyPayload
 * @brief The answer to a ConnectionTestRequestPayload: what the BeeBEEP the test reached says of the dial and of the way back.
 *
 * Whether the address and the port the requester dialed are its own (a
 * port forward, a NAT or a VPN in between shows when they are not), the
 * requester's address as it sees it, its version, and how its own dial
 * back to the requester went (ConnectionTestWayBack, with its time).
 *
 * **A plain answer, never a judgment**: what the facts mean for the person
 * who asked is SmartConnectionTestDiagnosis' to say, on the requester's
 * side.
 */
class ConnectionTestReplyPayload
{
public:
  /** @brief Constructs an empty reply; isValid() is false. */
  ConnectionTestReplyPayload() = default;
  /**
   * @brief Constructs a reply to the test named test_id.
   * @param test_id The test id the request carried.
   */
  explicit ConnectionTestReplyPayload( const QUuid& test_id );

  /** @brief True when the reply names a test. */
  [[nodiscard]] inline bool isValid() const noexcept;
  [[nodiscard]] inline const QUuid& testId() const noexcept;

  /** @brief Whether the host the requester dialed is one of the answerer's own addresses. */
  [[nodiscard]] inline bool isDialedHostOwn() const noexcept;
  inline void setDialedHostOwn( bool is_own ) noexcept;
  /** @brief Whether the port the requester dialed is the answerer's listening port. */
  [[nodiscard]] inline bool isDialedPortListener() const noexcept;
  inline void setDialedPortListener( bool is_listener ) noexcept;
  /** @brief The answerer's listening port. */
  [[nodiscard]] inline quint16 listenPort() const noexcept;
  inline void setListenPort( quint16 listen_port ) noexcept;
  /** @brief The requester's host as the answerer sees it, as text; empty when it could not tell. */
  [[nodiscard]] inline const QString& observedHost() const noexcept;
  inline void setObservedHost( const QString& observed_host );
  /** @brief The requester's listening port as its Hello declared it -- the port the way back dialed. */
  [[nodiscard]] inline quint16 observedListenPort() const noexcept;
  inline void setObservedListenPort( quint16 observed_listen_port ) noexcept;
  /** @brief The answerer's application version, e.g. "6.0.0". */
  [[nodiscard]] inline const QString& appVersion() const noexcept;
  inline void setAppVersion( const QString& app_version );
  /** @brief How the answerer's dial back to the requester went. */
  [[nodiscard]] inline ConnectionTestWayBack wayBack() const noexcept;
  inline void setWayBack( ConnectionTestWayBack way_back ) noexcept;
  /** @brief How long the way back took to end, in milliseconds; -1 when it was not tried. */
  [[nodiscard]] inline qint32 wayBackMsecs() const noexcept;
  inline void setWayBackMsecs( qint32 way_back_msecs ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   *
   * A way back this build does not know reads as NotTried.
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated or names no test; a newer version's trailing fields are ignored.
   * @return Reconstructed ConnectionTestReplyPayload; default-constructed on failure.
   */
  [[nodiscard]] static ConnectionTestReplyPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_testId;
  bool m_isDialedHostOwn{ false };
  bool m_isDialedPortListener{ false };
  quint16 m_listenPort{ 0 };
  QString m_observedHost;
  quint16 m_observedListenPort{ 0 };
  QString m_appVersion;
  ConnectionTestWayBack m_wayBack{ ConnectionTestWayBack::NotTried };
  qint32 m_wayBackMsecs{ -1 };
};

// Inline Functions
inline bool ConnectionTestReplyPayload::isValid() const noexcept { return !m_testId.isNull(); }
inline const QUuid& ConnectionTestReplyPayload::testId() const noexcept { return m_testId; }
inline bool ConnectionTestReplyPayload::isDialedHostOwn() const noexcept { return m_isDialedHostOwn; }
inline void ConnectionTestReplyPayload::setDialedHostOwn( bool is_own ) noexcept { m_isDialedHostOwn = is_own; }
inline bool ConnectionTestReplyPayload::isDialedPortListener() const noexcept { return m_isDialedPortListener; }
inline void ConnectionTestReplyPayload::setDialedPortListener( bool is_listener ) noexcept { m_isDialedPortListener = is_listener; }
inline quint16 ConnectionTestReplyPayload::listenPort() const noexcept { return m_listenPort; }
inline void ConnectionTestReplyPayload::setListenPort( quint16 listen_port ) noexcept { m_listenPort = listen_port; }
inline const QString& ConnectionTestReplyPayload::observedHost() const noexcept { return m_observedHost; }
inline void ConnectionTestReplyPayload::setObservedHost( const QString& observed_host ) { m_observedHost = observed_host; }
inline quint16 ConnectionTestReplyPayload::observedListenPort() const noexcept { return m_observedListenPort; }
inline void ConnectionTestReplyPayload::setObservedListenPort( quint16 observed_listen_port ) noexcept { m_observedListenPort = observed_listen_port; }
inline const QString& ConnectionTestReplyPayload::appVersion() const noexcept { return m_appVersion; }
inline void ConnectionTestReplyPayload::setAppVersion( const QString& app_version ) { m_appVersion = app_version; }
inline ConnectionTestWayBack ConnectionTestReplyPayload::wayBack() const noexcept { return m_wayBack; }
inline void ConnectionTestReplyPayload::setWayBack( ConnectionTestWayBack way_back ) noexcept { m_wayBack = way_back; }
inline qint32 ConnectionTestReplyPayload::wayBackMsecs() const noexcept { return m_wayBackMsecs; }
inline void ConnectionTestReplyPayload::setWayBackMsecs( qint32 way_back_msecs ) noexcept { m_wayBackMsecs = way_back_msecs; }

Q_DECLARE_METATYPE( ConnectionTestReplyPayload )

#endif // MM_CONNECTIONTESTREPLYPAYLOAD_H
