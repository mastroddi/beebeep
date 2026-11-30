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

#ifndef MM_LOCALNETWORKPROBEINTERFACE_H
#define MM_LOCALNETWORKPROBEINTERFACE_H

#include "JoinedNetwork.h"

#include <QList>

/**
 * @class LocalNetworkProbeInterface
 * @brief Tells which networks this machine is on right now and how to recognize each of them again.
 *
 * Same seam as SecretStoreInterface: one real adapter per platform
 * (LocalNetworkProbe, one implementation file each), an in-memory fake for
 * tests. **Deliberately polled, not signal-driven**: NetworkClassifier asks
 * on its own cadence, since what can change (a Windows category edited in
 * the system settings, a gateway's MAC appearing in the ARP cache) has no
 * portable change notification.
 */
class LocalNetworkProbeInterface
{
public:
  virtual ~LocalNetworkProbeInterface() = default;

  /**
   * @brief Returns the networks this machine is on right now, one per usable local interface.
   *
   * Must return quickly (called on the thread Core lives on); a network
   * whose fingerprint needs more time (e.g. a gateway not yet in the ARP
   * cache) is reported with an empty networkId and identified on a later call.
   */
  [[nodiscard]] virtual QList<JoinedNetwork> joinedNetworks() = 0;

  /**
   * @brief Sets how long a network the operating system has just created is held unidentified -- NetworkClassifierConfig::networkIdentificationHoldSecs.
   *
   * **A no-op by default**: only the Windows probe sees a network the
   * system is still identifying (NetworkListManagerRules); NetworkClassifier
   * passes its config on to whichever probe it is given.
   */
  virtual void setIdentificationHoldSecs( int hold_secs ) { Q_UNUSED( hold_secs ) }
};

#endif // MM_LOCALNETWORKPROBEINTERFACE_H
