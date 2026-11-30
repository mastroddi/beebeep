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

#ifndef MM_FIREWALLPROBEINTERFACE_H
#define MM_FIREWALLPROBEINTERFACE_H

#include "FirewallFacts.h"

#include <QString>

/**
 * @class FirewallProbeInterface
 * @brief Reads what the system's firewall says about one program and its ports; changes nothing.
 *
 * **An owned interface because the system's API has no seam**: Windows
 * Defender Firewall is read through COM objects a test cannot stand in
 * for, so the real adapter (FirewallProbe, Windows only) and an in-memory
 * fake both implement this, and everything above it is tested on the fake.
 *
 * **Called off the GUI thread**: a read walks several hundred rules
 * (tens of milliseconds); an implementation must be safe to call from a
 * pool thread, one call at a time.
 */
class FirewallProbeInterface
{
public:
  virtual ~FirewallProbeInterface() = default;

  /**
   * @brief The facts for this program (its full path) and our two ports, read now.
   * @return isRead false when the firewall could not be read at all.
   */
  [[nodiscard]] virtual FirewallFacts read( const QString& program_path, quint16 tcp_port, quint16 udp_port ) = 0;
};

#endif // MM_FIREWALLPROBEINTERFACE_H
