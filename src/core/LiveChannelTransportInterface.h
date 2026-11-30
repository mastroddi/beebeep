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


#ifndef MM_LIVECHANNELTRANSPORTINTERFACE_H
#define MM_LIVECHANNELTRANSPORTINTERFACE_H

#include "NetworkAddress.h"

#include <QByteArray>
#include <QList>

#include <functional>

/**
 * @class LiveChannelTransportInterface
 * @brief The datagram socket under a LiveChannel: bind, send, hand every datagram to one receiver.
 *
 * The seam of the "Gotchas already paid for once" rule: QUdpSocket is a
 * concrete class, so the channel talks to this small interface -- one real
 * adapter (UdpLiveChannelTransport), one in-memory fake in the tests that
 * delivers on the next event-loop turn, never synchronously.
 */
class LiveChannelTransportInterface
{
public:
  /** @brief Called with every datagram received: the bytes and where they came from. */
  using Receiver = std::function<void( const QByteArray& datagram, const NetworkAddress& from )>;

  virtual ~LiveChannelTransportInterface() = default;

  /**
   * @brief Binds on preferred_port, or on an ephemeral port when that one cannot be bound (0 asks for ephemeral at once).
   * @return The port bound; 0 when nothing could be bound.
   */
  virtual quint16 bind( quint16 preferred_port ) = 0;

  /** @brief Every address a peer may reach this socket at, with the bound port: no loopback, no link-local, at most max_count. */
  [[nodiscard]] virtual QList<NetworkAddress> localEndpoints( int max_count ) const = 0;

  /** @brief Sends one datagram; false when the socket refused it at once (nothing is known about its fate otherwise). */
  virtual bool send( const QByteArray& datagram, const NetworkAddress& to ) = 0;

  /** @brief Who hears the received datagrams; set once, before bind(). */
  virtual void setReceiver( Receiver receiver ) = 0;

  /** @brief Stops receiving and releases the port. */
  virtual void close() = 0;
};

#endif // MM_LIVECHANNELTRANSPORTINTERFACE_H
