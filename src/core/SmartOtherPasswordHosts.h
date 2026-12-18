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

#ifndef MM_SMARTOTHERPASSWORDHOSTS_H
#define MM_SMARTOTHERPASSWORDHOSTS_H

#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QtGlobal>

/**
 * @class SmartOtherPasswordHosts
 * @brief Which computers on a private network run BeeBEEP under another network password: their discovery datagrams or Hellos have our shape and do not open.
 *
 * Two passwords side by side never dial each other, so a person sees
 * nobody and nobody says why. The network thread feeds this class every
 * datagram or Hello of a BeeBEEP's shape that did not open under our
 * password, and it says when the set of such hosts changes.
 *
 * **A host counts from its second failure, at least Params::confirmMsecs
 * after its first**: a lone datagram, or a burst of them, may be anyone's
 * bytes with our magic; a BeeBEEP renews its Announce and answers a
 * search, so it fails again later. **It leaves by itself**: an Announce of
 * it that opens (the right password now), or no failure from it for
 * Params::windowMsecs (it is gone, or its password changed again).
 *
 * **Bounded** by Params::maxHosts: a new host past it takes the place of an
 * expired one first, else of a host not confirmed yet, else of the oldest.
 *
 * **The same counting tells the hosts heard under our own saved
 * password while it does not apply** (a second instance, fed by the
 * listen-only key's openings through noteFailed()).
 *
 * **Decides, never acts**: a pure object on the network thread, the clock
 * passed in.
 */
class SmartOtherPasswordHosts
{
public:
  /**
   * @struct Params
   * @brief The numbers, from KeepaliveConfig's `[Scaling]` names.
   *
   * **Deliberately bare camelCase fields**: a plain data holder.
   */
  struct Params
  {
    qint64 confirmMsecs{ 5000 };  /**< A host counts from a failure this long after its first. */
    qint64 windowMsecs{ 600000 }; /**< A host leaves after this long with no failure. */
    int maxHosts{ 256 };          /**< Hosts tracked at most, confirmed or not. */
  };

  SmartOtherPasswordHosts() = default;

  SmartOtherPasswordHosts( const SmartOtherPasswordHosts& ) = delete;
  SmartOtherPasswordHosts& operator=( const SmartOtherPasswordHosts& ) = delete;
  SmartOtherPasswordHosts( SmartOtherPasswordHosts&& ) = delete;
  SmartOtherPasswordHosts& operator=( SmartOtherPasswordHosts&& ) = delete;

  /**
   * @brief One datagram or Hello from host had our shape and did not open.
   * @param host The remote host, normalized by the caller (an IPv4-mapped IPv6 address as IPv4).
   * @param now_msecs A monotonic clock.
   * @param params The numbers in force now.
   * @return True when the confirmed hosts changed.
   */
  [[nodiscard]] bool noteFailed( const QHostAddress& host, qint64 now_msecs, const Params& params );

  /** @brief Something of host opened under our password (its Announce): it is forgotten. True when the confirmed hosts changed. */
  [[nodiscard]] bool noteOpened( const QHostAddress& host );

  /** @brief Forgets every host with no failure for Params::windowMsecs. True when the confirmed hosts changed. */
  [[nodiscard]] bool expire( qint64 now_msecs, const Params& params );

  /** @brief Forgets everything (our password changed, the network stopped). True when the confirmed hosts changed. */
  [[nodiscard]] bool clear();

  /** @brief The confirmed hosts, the last confirmed first. */
  [[nodiscard]] QList<QHostAddress> confirmedNewestFirst() const;

  /** @brief How many hosts are tracked, confirmed or not -- exposed for the bound's own test. */
  [[nodiscard]] inline int size() const noexcept;

private:
  /**
   * @struct Host
   * @brief What is known of one host.
   */
  struct Host
  {
    qint64 firstMsecs{ 0 };       /**< Its first failure of this run of failures. */
    qint64 lastMsecs{ 0 };        /**< Its latest failure. */
    qint64 confirmedMsecs{ -1 };  /**< When it was confirmed; -1 not yet. */
  };

  /** Makes room for one more host; true when a confirmed one had to go. */
  bool evictOne( qint64 now_msecs, const Params& params );

  QHash<QHostAddress, Host> m_hosts; /**< Bounded by Params::maxHosts. */
};

inline int SmartOtherPasswordHosts::size() const noexcept { return static_cast<int>( m_hosts.size() ); }

#endif // MM_SMARTOTHERPASSWORDHOSTS_H
