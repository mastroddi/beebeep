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


#ifndef MM_ADDRESSFIELDREADER_H
#define MM_ADDRESSFIELDREADER_H

#include "HostToContact.h"

/**
 * @class AddressFieldReader
 * @brief Reads what a person writes to add somebody: one computer, or a network to search.
 *
 * Pure and static, one place for the page and the console. **It judges the
 * text alone**: whether the address is ours, blocked or already there is
 * Core's to say.
 *
 * **A colleague's address is a network too**, read as one: it is what a
 * person has at hand, where the network's own name is known to the IT
 * department only.
 */
class AddressFieldReader
{
public:
  /** @brief What is being added; the two tabs of the page. */
  enum class Kind
  {
    User,   /**< One computer, by address or name. */
    Network /**< A network, asked address by address. */
  };

  /** @brief Why a text is refused. */
  enum class Refusal
  {
    None,
    NotAnAddressOrName, /**< User: neither an address, nor a name, nor a valid port. */
    NameNotNetwork,     /**< Network: a computer's name. */
    NotANetwork,        /**< Network: not an address, or a prefix that is none. */
    IPv6Network,        /**< Network: IPv6 is never searched address by address. */
    OneComputer,        /**< Network: a /31 or a /32. */
    PublicNetwork,      /**< Network: not inside a private range. */
    TooLarge,           /**< Network: wider than max_networks /24s. */
    // Core's, about the address the text names (Core::addAddress()).
    ThisDevice,         /**< User: one of our own addresses, on our own port. */
    Blocked,            /**< User: the address is blocked. */
    NotListed,          /**< User: not on the administrator's list, under `AcceptOnlyFromListed`. */
    UsersFull,          /**< User: AddedAddresses::c_maxUsers already. */
    NetworksFull,       /**< Network: no room beside those already there and the hosts file's. */
    NetworkSearchOff,   /**< Network: the person switched the network search off. */
    NotAllowed          /**< Network: the administrator keeps searches inside our own network, or inside a list. */
  };

  /** @brief A text read as one kind: host is usable only with Refusal::None. */
  struct Reading
  {
    HostToContact host;               /**< Way::Dial for a user, Way::Subnet for a network. */
    Refusal refusal{ Refusal::None }; /**< Why not, if not. */
  };

  /**
   * @brief Whether text can only mean a network: a prefix, or an IPv4 address ending in .0 or .255 with no port, or with the discovery one as 5.x wrote it.
   *
   * `10.0.5.255:6475` is the way to write a computer whose address really ends so.
   */
  [[nodiscard]] static bool isOnlyNetwork( const QString& text );

  /** @brief text as one computer. A port of 0 in the result: none was written. */
  [[nodiscard]] static Reading readUser( const QString& text );

  /**
   * @brief text as a network: one with its prefix, or the /24 that holds an address, whose port is ignored.
   * @param text What was written.
   * @param max_networks The widest network taken, in /24s (`announceSubnetLinesMaxNetworks`).
   */
  [[nodiscard]] static Reading readNetwork( const QString& text, int max_networks );

  /** @brief A refusal's word for the console and the interface ("publicNetwork"); "none" for Refusal::None. */
  [[nodiscard]] static QString refusalName( Refusal refusal );
};

#endif // MM_ADDRESSFIELDREADER_H
