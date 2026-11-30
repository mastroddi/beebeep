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

#ifndef MM_LEGACYINBOUNDSNIFFER_H
#define MM_LEGACYINBOUNDSNIFFER_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QTimer>

/**
 * @class LegacyInboundSniffer
 * @brief Decides whether an accepted inbound TCP connection speaks the old BeeBEEP 5.x protocol, before any QTcpSocket owns its descriptor.
 *
 * NetworkManager hands every accepted descriptor here when the legacy bridge
 * is enabled. The first bytes are copied with `recv( MSG_PEEK )`, which
 * leaves them in the kernel buffer for whoever takes the descriptor next, and
 * judged by LegacyConnectionSocket::sniffInboundHandshake(). classified()
 * then says which side gets the descriptor. Both a native and an old dialer
 * speak first, so waiting for their first bytes costs nothing.
 *
 * **Deliberately polled, not watched with a QSocketNotifier**: the descriptor
 * is handed to a QTcpSocket right after, which installs its own notifier, and
 * on Windows a socket can only have one event registration at a time. Polling
 * the available byte count every c_pollIntervalMsecs never registers anything
 * on the descriptor, so there is nothing to tear down before the handover on
 * any platform, and never blocks (FIONREAD first, then a peek of at most what
 * is there). A handshake pays at most one poll interval of latency.
 *
 * A connection that sends nothing within the timeout (c_timeoutMsecs), or closes, or
 * fails to peek is classified native: the native path already handles a
 * silent or dead peer.
 */
class LegacyInboundSniffer : public QObject
{
  Q_OBJECT
public:
  static constexpr int c_pollIntervalMsecs = 20;
  static constexpr int c_timeoutMsecs = 5000;

  explicit LegacyInboundSniffer( QObject* parent = nullptr );
  ~LegacyInboundSniffer() override;

  /** @brief How long a connection may stay silent before it is handed to the native path; c_timeoutMsecs unless changed (tests). */
  inline void setTimeoutMsecs( int timeout_msecs ) noexcept { m_timeoutMsecs = timeout_msecs; }

  /**
   * @brief Starts judging socket_descriptor; classified() follows, possibly from within this call.
   * @param socket_descriptor A connection just accepted, owned by no socket yet: held here until classified() hands it on, or closed by cancelAll().
   * @param peer_host The address it came from (peerAddressOf(), normalized): counted by pendingFrom() while it waits.
   */
  void classify( qintptr socket_descriptor, const QHostAddress& peer_host = QHostAddress() );

  /** @brief Closes every descriptor still being judged, without emitting classified() for them. */
  void cancelAll();

  /** @return How many descriptors are still being judged. */
  [[nodiscard]] inline int pendingCount() const noexcept { return static_cast<int>( m_pending.size() ); }

  /** @return How many of them came from peer_host. */
  [[nodiscard]] int pendingFrom( const QHostAddress& peer_host ) const;

  /** @brief The address and port socket_descriptor is connected to, read from the system before any QTcpSocket owns it; null when it cannot be read. */
  [[nodiscard]] static QPair<QHostAddress, quint16> peerAddressOf( qintptr socket_descriptor );

  /** @brief Closes a descriptor nobody adopted: one refused before it was judged. */
  static void closeDescriptor( qintptr socket_descriptor ) noexcept;

  /**
   * @brief Copies up to max_bytes from the head of socket_descriptor's receive buffer without consuming them.
   * @return The bytes available right now, possibly empty; never blocks.
   */
  [[nodiscard]] static QByteArray peekAvailable( qintptr socket_descriptor, int max_bytes );

signals:
  /** @brief socket_descriptor is now the receiver's to adopt: a LegacyConnection if is_legacy, a native Connection otherwise. */
  void classified( qintptr socket_descriptor, bool is_legacy );

private slots:
  void onPollTimeout();

private:
  /** @return True once socket_descriptor is decided (and classified() emitted). */
  bool evaluate( qintptr socket_descriptor, const QElapsedTimer& waiting_since );

  /**
   * @struct Pending
   * @brief One descriptor being judged: since when, and from where.
   */
  struct Pending
  {
    QElapsedTimer waitingSince;
    QHostAddress peerHost;
  };

  int m_timeoutMsecs{ c_timeoutMsecs };
  QHash<qintptr, Pending> m_pending;
  QTimer m_pollTimer;
};

#endif // MM_LEGACYINBOUNDSNIFFER_H
