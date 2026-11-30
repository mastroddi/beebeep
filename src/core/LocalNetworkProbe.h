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

#ifndef MM_LOCALNETWORKPROBE_H
#define MM_LOCALNETWORKPROBE_H

#include "LocalNetworkProbeInterface.h"

#ifdef Q_OS_WIN
#include "NetworkClassifierConfig.h"

#include <QDateTime>
#include <QHash>
#include <QUuid>

#include <utility>
#endif

/**
 * @class LocalNetworkProbe
 * @brief The real LocalNetworkProbeInterface for the platform being built, one implementation file per platform, selected by CMake.
 *
 * Same split as LocalIdentity's detectOsAccount():
 * - LocalNetworkProbe_linux.cpp -- gateway MAC from `/proc/net/route` and
 *   `/proc/net/arp` (LinuxProcNetParser).
 * - LocalNetworkProbe_mac.cpp -- gateway MAC from the routing and ARP
 *   tables through `sysctl(NET_RT_FLAGS)`, else from the system's
 *   per-service IPv4 state (SystemConfigurationState, RouterHardwareAddress).
 * - LocalNetworkProbe_win.cpp -- the Network List Manager's own network id
 *   and category: **on Windows the system decides** whether a network is
 *   private, BeeBEEP only follows. A network NLM is still identifying is
 *   held unidentified (NetworkListManagerRules).
 * - LocalNetworkProbe_android.cpp -- the Wi-Fi alone, by its name, its
 *   gateway's address and its subnet (NetworkFingerprint's `ssid:`), read by
 *   BeeWifiName.java; the name needs the precise location permission, and
 *   without it the Wi-Fi is reported unidentified.
 * - LocalNetworkProbe_other.cpp -- iOS for now: no network is reported, so
 *   every peer is on an unknown, public network until its adapter (the
 *   Wi-Fi information entitlement, the location permission) exists.
 *
 * Every desktop file falls back to NetworkFingerprint's `subnet:` id for an
 * interface without a default gateway (or, on Windows, without a network
 * the Network List Manager knows).
 */
class LocalNetworkProbe : public LocalNetworkProbeInterface
{
public:
  LocalNetworkProbe() = default;

  LocalNetworkProbe( const LocalNetworkProbe& ) = delete;
  LocalNetworkProbe& operator=( const LocalNetworkProbe& ) = delete;
  LocalNetworkProbe( LocalNetworkProbe&& ) = delete;
  LocalNetworkProbe& operator=( LocalNetworkProbe&& ) = delete;

  [[nodiscard]] QList<JoinedNetwork> joinedNetworks() override;

#ifdef Q_OS_WIN
  void setIdentificationHoldSecs( int hold_secs ) override { m_identificationHoldSecs = hold_secs; }

private:
  int m_identificationHoldSecs = NetworkClassifierConfig().networkIdentificationHoldSecs; /**< See setIdentificationHoldSecs(). */
  QHash<int, std::pair<QUuid, QDateTime>> m_heldNetworks; /**< Interface index -> the network (id, creation stamp) Windows was still identifying there at the last call (NetworkListManagerRules), so each transition is logged once; rebuilt on every call from the usable interfaces, so bounded by them. */
#endif
};

#endif // MM_LOCALNETWORKPROBE_H
