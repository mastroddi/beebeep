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


#ifndef MM_HOSTTOCONTACT_H
#define MM_HOSTTOCONTACT_H

#include "HostEndpoint.h"

#include <QMetaType>

/**
 * @struct HostToContact
 * @brief A host beehosts.ini or the added addresses name for a first contact, and how to make it.
 *
 * A host outside this installation's broadcast reach -- another subnet,
 * a VPN such as Tailscale, a Wi-Fi that filters broadcast -- can only be
 * found by being written down. Two ways to make the first contact, chosen
 * per line because the port means a different thing in each:
 *
 * - **Announce** (`udp`, the default): this installation's own signed
 *   Announce, the one that asks to be dialed, is also sent straight to
 *   the host's discovery port; the other side answers and dials back,
 *   exactly as for an Announce heard on the LAN. No TCP connection is
 *   tried toward a host that is switched off, and whichever of the two
 *   starts later reaches the other. The legacy 5.x file meant this too
 *   (its port was the discovery port), so such a file reads unchanged.
 * - **Dial** (`tcp`): a TCP connection to the host's listening port, at
 *   start and whenever the network comes back, with our Announce sent to
 *   its default discovery port at the same time: the dial for a path that
 *   lets only the listening port through, the Announce for a listening
 *   port other than the one written.
 *
 * - **Subnet** (`10.0.5.0/24`, or the legacy `10.0.5.255` for that /24):
 *   our Announce, unicast to every address of the subnet's /24s, at the
 *   pace of every other unicast Announce; datagrams only, never a dial.
 *   A subnet wider than /24 is split into its /24s, and the lines of a
 *   file together cover at most `announceSubnetLinesMaxNetworks` of them.
 *
 * **The port is optional, its default the mode's own**: the discovery
 * port for Announce, the listening port for Dial, both the defaults every
 * installation uses unless told otherwise. A subnet line takes none: it
 * is always the discovery port.
 */
struct HostToContact
{
  /** @brief How the first contact is made; process-local, never persisted as a number. */
  enum class Way
  {
    Announce, /**< Our Announce, unicast to the host's discovery port (`udp`). */
    Dial,     /**< A TCP dial to the host's listening port (`tcp`). */
    Subnet    /**< Our Announce, unicast to every address of a subnet (`10.0.5.0/24`). */
  };

  HostEndpoint endpoint; /**< The host as written; its port is 0 when the line gave none. For Way::Subnet the subnet's network address, port 0. */
  Way way{ Way::Announce }; /**< How to make the first contact. */
  int prefixLength{ 0 };   /**< For Way::Subnet, the subnet's prefix length (0-30); unused otherwise. */

  /**
   * @brief Reads one line, `host[:port] [udp|tcp]` or `a.b.c.d/n [udp]`: the one reader of the form, for beehosts.ini and for the added addresses.
   *
   * A subnet line's address is taken as its network's (`10.0.5.7/24` is
   * `10.0.5.0/24`); `a.b.c.255`, and `a.b.c.255:36475` as 5.x wrote it,
   * is that /24. **`a.b.c.255:6475 tcp`, any other port, is a computer**:
   * inside a subnet wider than a /24 such an address is one, and the
   * port and the way say it is meant.
   * @param line The line, neither blank, nor a comment, nor a block.
   * @param refusal Set to why the line says nothing usable, as the rest of a sentence that starts with the line; empty when it does.
   * @return The host; meaningless when refused.
   */
  [[nodiscard]] static HostToContact fromLine( const QString& line, QString* refusal );

  /** @brief The line fromLine() reads back as this host. */
  [[nodiscard]] QString toLine() const;

  /** @brief Whether other is the same host, port and way, or the same subnet: a name's case does not count. */
  [[nodiscard]] bool isSameAs( const HostToContact& other ) const;

  /** @brief How many /24s the subnet covers, one narrower than a /24 counting as one; 0 for a host. */
  [[nodiscard]] int networks() const noexcept;
};

Q_DECLARE_METATYPE( HostToContact )

#endif // MM_HOSTTOCONTACT_H
