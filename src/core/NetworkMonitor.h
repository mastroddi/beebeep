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

#ifndef MM_NETWORKMONITOR_H
#define MM_NETWORKMONITOR_H

#include <QObject>

/**
 * @class NetworkMonitor
 * @brief Reports whether a usable network interface is currently available, on every platform.
 *
 * A thin wrapper around QNetworkInformation, Qt's own cross-platform
 * reachability abstraction (real backends exist for Windows, macOS, iOS,
 * Android, and Linux via NetworkManager or GLib) -- deliberately not the
 * legacy codebase's own manual QNetworkInterface enumeration plus interface
 * blacklist: this is purely signal-driven (QNetworkInformation::reachabilityChanged),
 * not tick-polled, which matters on mobile where polling costs battery for
 * no benefit.
 *
 * "Online" here is not QNetworkInformation::Reachability::Online: BeeBEEP
 * only ever needs LAN reachability for its own broadcast discovery, never
 * actual internet access, so Local and Site count as online too -- only
 * Disconnected/Unknown mean no usable interface at all.
 *
 * If no backend loads at all on a given machine (e.g. a Linux box with
 * neither NetworkManager nor GLib's network monitor available), reachability()
 * simply reports Unknown forever and this class stays silently inert --
 * not an error to handle specially.
 *
 * **Deliberately not QNetworkInformation on Android**
 * (NetworkMonitor_android.cpp): Qt's Android backend keeps one state for
 * every network with internet, so the loss of any of them reads as
 * offline -- after airplane mode, the mobile data falling to the
 * background said "offline" with Wi-Fi up, for good. There the Java class
 * BeeNetworkWatcher follows the default network instead
 * (registerDefaultNetworkCallback): online while Android has one,
 * validated or not, still signal-driven. Elsewhere NetworkMonitor_qt.cpp.
 */
class NetworkMonitor : public QObject
{
  Q_OBJECT

public:
  explicit NetworkMonitor( QObject* parent = nullptr );
  ~NetworkMonitor() override;

  /** @brief Reports whether a usable (at least LAN-reachable) network interface is currently available. */
  [[nodiscard]] bool isOnline() const;

signals:
  /** @brief Emitted whenever usable network availability actually changes. */
  void onlineStateChanged( bool is_online );

private slots:
  void onReachabilityChanged();

private:
  bool m_wasOnline = false;
  bool m_isUsable = false; /**< NetworkMonitor_qt.cpp: what QNetworkInformation last said, carried by its signal; unused on Android. */
};

#endif // MM_NETWORKMONITOR_H
