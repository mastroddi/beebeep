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

#ifndef MM_FIREWALLPROBE_H
#define MM_FIREWALLPROBE_H

#include "FirewallProbeInterface.h"

/**
 * @class FirewallProbe
 * @brief Windows only: reads Windows Defender Firewall through its COM policy object, as a standard user.
 *
 * Everything it needs is readable without elevation: the current
 * profiles and, per profile, whether the firewall is on, blocks all
 * inbound traffic, blocks what no rule covers and shows prompts; every
 * rule with its program, action, profiles, protocol and ports; how many
 * other firewalls are registered; whether a policy overrides local rules;
 * whether this account is an administrator.
 *
 * **Deliberately read-only**: creating a rule needs an administrator, and
 * a program that changes the firewall on its own is the thing a firewall
 * exists to stop. The installer writes the rule; this only looks.
 *
 * **Its own COM apartment per call** (multithreaded, on the calling pool
 * thread), released before it returns: nothing COM outlives a read.
 */
class FirewallProbe : public FirewallProbeInterface
{
public:
  FirewallProbe() = default;

  FirewallProbe( const FirewallProbe& ) = delete;
  FirewallProbe& operator=( const FirewallProbe& ) = delete;
  FirewallProbe( FirewallProbe&& ) = delete;
  FirewallProbe& operator=( FirewallProbe&& ) = delete;

  [[nodiscard]] FirewallFacts read( const QString& program_path, quint16 tcp_port, quint16 udp_port ) override;
};

#endif // MM_FIREWALLPROBE_H
