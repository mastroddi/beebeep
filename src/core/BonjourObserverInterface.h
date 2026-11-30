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

#ifndef MM_BONJOUROBSERVERINTERFACE_H
#define MM_BONJOUROBSERVERINTERFACE_H

#include <QByteArray>
#include <QHostAddress>
#include <QString>

/**
 * @class BonjourObserverInterface
 * @brief What a BonjourBackendInterface reports back -- implemented by BonjourDiscoverer.
 */
class BonjourObserverInterface
{
public:
  /** @brief The two requests that run for as long as Bonjour is on, as opposed to a resolution, which ends by itself. */
  enum class Request
  {
    Registration,
    Browsing
  };

  virtual ~BonjourObserverInterface() = default;

  /** @brief The service registered, under instance_name -- which the system may have renamed to resolve a conflict on the LAN. */
  virtual void onServiceRegistered( const QString& instance_name ) = 0;

  /**
   * @brief A browsed `_beebeep._tcp` instance resolved to an IPv4 address -- once per address, and again whenever it reappears.
   * @param instance_name The instance's own name, as browsed.
   * @param host_address One IPv4 address of the host publishing it.
   * @param port The port in the SRV record, already in host byte order.
   * @param txt_record The raw TXT record (see BonjourTxtRecord), empty for an old 5.x peer.
   */
  virtual void onServiceResolved( const QString& instance_name, const QHostAddress& host_address, quint16 port, const QByteArray& txt_record ) = 0;

  /**
   * @brief The system ended request: its connection to the DNS-SD daemon broke.
   *
   * iOS drops that connection while the application is suspended, and a
   * daemon restarted anywhere does the same. The backend has already
   * released the request; nothing of it runs again until it is asked
   * again (registerService(), startBrowsing()).
   * @param request The request ended.
   * @param policy_denied True when the system refused it by policy (`kDNSServiceErr_PolicyDenied`): on macOS 15 and
   *        later, and on iOS, the person refused the Local Network permission -- the one certain sign of it.
   */
  virtual void onRequestFailed( Request request, bool policy_denied ) = 0;
};

#endif // MM_BONJOUROBSERVERINTERFACE_H
