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

#ifndef MM_BONJOURBACKENDINTERFACE_H
#define MM_BONJOURBACKENDINTERFACE_H

#include <QByteArray>
#include <QString>

class BonjourObserverInterface;

/**
 * @class BonjourBackendInterface
 * @brief The DNS-SD operations BonjourDiscoverer needs: publish one `_beebeep._tcp` service, browse and resolve the others.
 *
 * Same seam as BluetoothCentralBackendInterface: one real adapter per
 * platform (BonjourBackend), an in-memory fake for tests, since the
 * system's DNS-SD daemon is neither available nor deterministic in a unit
 * test. Everything asynchronous is reported through the observer on a
 * later event loop turn, never from inside the call that started it.
 */
class BonjourBackendInterface
{
public:
  virtual ~BonjourBackendInterface() = default;

  /** @brief Registers who is told about registrations and resolved services. Not owned; must outlive the backend or be cleared first. */
  virtual void setObserver( BonjourObserverInterface* observer ) = 0;

  /**
   * @brief Publishes `_beebeep._tcp` on port under instance_name with txt_record.
   * @return False on an immediate failure, or on a platform without a backend; true once the request is under way (onServiceRegistered() follows).
   */
  virtual bool registerService( const QString& instance_name, quint16 port, const QByteArray& txt_record ) = 0;

  /** @brief Withdraws the published service; a no-op if none is. */
  virtual void unregisterService() = 0;

  /** @brief Starts browsing `_beebeep._tcp` and resolving every instance found; false on an immediate failure or without a backend. */
  virtual bool startBrowsing() = 0;

  /** @brief Stops browsing and drops every resolve still in flight; a no-op if not browsing. */
  virtual void stopBrowsing() = 0;

  /**
   * @brief Sets which address family a found instance is resolved to first: IPv6 when prefer_ipv6, IPv4 otherwise (`[Network] PreferIPv6`).
   *
   * The other family is looked up only when the preferred one has no
   * address. Used from the next resolution on; false until called.
   */
  virtual void setPreferIPv6( bool prefer_ipv6 ) = 0;
};

#endif // MM_BONJOURBACKENDINTERFACE_H
