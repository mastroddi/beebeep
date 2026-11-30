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


#ifndef MM_NETWORKCLASSIFIERCONFIG_H
#define MM_NETWORKCLASSIFIERCONFIG_H

/**
 * @struct NetworkClassifierConfig
 * @brief The tunable numbers of the joined networks' classification.
 *
 * The same four paths as GroupsConfig: NetworkClassifierConfigStore names
 * them, `beebeep.rc`'s `[Networks]` section, `--param=<name>=<value>` and
 * the console's `set_parameter` set them, and `network_stats` reports them.
 * **Deliberately bare camelCase fields**: a plain holder.
 */
struct NetworkClassifierConfig
{
  /**
   * How long a network the operating system has just created is held unidentified (NetworkListManagerRules, Windows only): 20 s.
   *
   * Measured on Windows 11, a cable unplugged and plugged back in: the
   * provisional network lives ~2 s and the real one replaces it ~1.5 s
   * later, ten times inside the hold;
   * a genuinely new real network waits it once, about two of
   * NetworkClassifier's ~10 s refreshes -- a moment. 0 turns the hold off.
   */
  int networkIdentificationHoldSecs{ 20 };

  /**
   * Whether a VPN interface (`tun`, `utun`, `wg`) counts as Private for the circles rule (CircleNetworkRule): 1, yes.
   *
   * A VPN is how a person reaches the office from home, and discovery never
   * makes it a network to classify; 0 marks every VPN Public for circles --
   * a person's choice in its rc, an administrator's in the system-wide one.
   */
  int vpnCirclesPrivate{ 1 };
};

#endif // MM_NETWORKCLASSIFIERCONFIG_H