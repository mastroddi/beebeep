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

#ifndef MM_BONJOURBACKEND_H
#define MM_BONJOURBACKEND_H

#include "BonjourBackendInterface.h"

#include <QObject>

#include <memory>

/**
 * @class BonjourBackend
 * @brief The real BonjourBackendInterface for the platform being built, one implementation file per platform, selected by CMake.
 *
 * - BonjourBackend_dnssd.cpp -- macOS and iOS: `dns_sd.h`, the system's
 *   own mDNSResponder API (no SDK to ship). Each operation's socket is
 *   watched by a QSocketNotifier, so replies arrive on the thread this
 *   object lives on.
 * - BonjourBackend_other.cpp -- every other platform for now: no backend,
 *   every request refused (Android `NsdManager`, Windows
 *   `DnsServiceRegister`/`DnsServiceBrowse` and Avahi are not built yet).
 *
 * **Deliberately a pimpl**: the header stays free of platform types.
 * A QObject so the notifiers and timers it creates move with it to
 * NetworkManager's thread.
 */
class BonjourBackend : public QObject, public BonjourBackendInterface
{
  Q_OBJECT

public:
  explicit BonjourBackend( QObject* parent = nullptr );
  ~BonjourBackend() override;

  BonjourBackend( const BonjourBackend& ) = delete;
  BonjourBackend& operator=( const BonjourBackend& ) = delete;

  void setObserver( BonjourObserverInterface* observer ) override;
  bool registerService( const QString& instance_name, quint16 port, const QByteArray& txt_record ) override;
  void unregisterService() override;
  bool startBrowsing() override;
  void stopBrowsing() override;
  void setPreferIPv6( bool prefer_ipv6 ) override;

private:
  struct Private;
  std::unique_ptr<Private> mp;
};

#endif // MM_BONJOURBACKEND_H
