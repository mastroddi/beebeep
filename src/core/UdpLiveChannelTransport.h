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


#ifndef MM_UDPLIVECHANNELTRANSPORT_H
#define MM_UDPLIVECHANNELTRANSPORT_H

#include "LiveChannelTransportInterface.h"

#include <QObject>

class QUdpSocket;

/**
 * @class UdpLiveChannelTransport
 * @brief LiveChannelTransportInterface over a real QUdpSocket, dual stack.
 *
 * One socket per live session: the fixed [Plugins] liveChannelPort
 * first, an ephemeral port when it is taken (a second instance on one
 * machine). Lives on Core's thread with the channel that owns it.
 */
class UdpLiveChannelTransport : public QObject, public LiveChannelTransportInterface
{
  Q_OBJECT
public:
  explicit UdpLiveChannelTransport( QObject* parent = nullptr );
  ~UdpLiveChannelTransport() override;

  quint16 bind( quint16 preferred_port ) override;
  [[nodiscard]] QList<NetworkAddress> localEndpoints( int max_count ) const override;
  bool send( const QByteArray& datagram, const NetworkAddress& to ) override;
  void setReceiver( Receiver receiver ) override;
  void close() override;

private slots:
  void onReadyRead();

private:
  QUdpSocket* mp_socket; /**< Child of this object. */
  Receiver m_receiver;
};

#endif // MM_UDPLIVECHANNELTRANSPORT_H
