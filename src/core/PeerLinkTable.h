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

#ifndef MM_PEERLINKTABLE_H
#define MM_PEERLINKTABLE_H

#include "CoreTypes.h"
#include "PeerLink.h"

#include <QHash>
#include <QSet>
#include <QList>

/**
 * @class PeerLinkTable
 * @brief Core's record of each peer's live links, TCP and Bluetooth, and which one is its primary -- the link every message to that peer is sent on.
 *
 * Fed by NetworkManager::linkUp()/linkDown()/linkRttMeasured(). **The
 * primary is sticky**: a new link takes over at once only with a strictly
 * better PeerLink::Class, or on the primary's own path (a peer that dials a
 * path it has has likely lost it, and the side holding both links may be the
 * one that never proposes retiring one); otherwise within the same class a link takes over only
 * after its smoothed RTT stayed under half the primary's for
 * c_rttHysteresisTicks consecutive ticks (onTick()), so links of one class
 * never swap back and forth on a noisy sample. When the primary goes away
 * the best remaining link, earliest added among equals, takes over.
 *
 * **The IP family breaks a tie within a class** (`[Network] PreferIPv6`):
 * an IPv4 and an IPv6 link that both stay open run over different
 * interfaces, and on a LAN their RTTs rarely differ by the factor of two
 * onTick() asks for, so the first link up would stay primary whatever its
 * family. A new link of the same class and the preferred family takes over
 * from a primary of the other family at once, and the preferred family
 * goes first when the primary goes away. A clearly faster link still wins
 * through onTick(), whatever its family.
 *
 * **A disputed link ranks below every undisputed one**
 * (PeerLink::isDisputed, setLinkDisputed()), ahead of every other rule:
 * it is the primary only when the user has no other kind of link, and
 * it never challenges an undisputed primary.
 *
 * **Deliberately beside Core's reachability sets, not replacing them**:
 * whether a peer is announced online stays NetworkManager's peer-level
 * peerConnected()/peerDisconnected(); this table only picks a link among
 * those of an announced peer.
 */
class PeerLinkTable
{
public:
  PeerLinkTable() = default;

  PeerLinkTable( const PeerLinkTable& ) = delete;
  PeerLinkTable& operator=( const PeerLinkTable& ) = delete;
  PeerLinkTable( PeerLinkTable&& ) = delete;
  PeerLinkTable& operator=( PeerLinkTable&& ) = delete;

  /**
   * @brief Records link for user_id, replacing a link with the same id; it becomes the primary if the peer had none, its class is strictly better, or its class is the same and only link is of the preferred family -- a dispute (PeerLink::isDisputed) deciding ahead of all of these.
   * @param user_id The peer the link leads to.
   * @param link The link to record.
   * @param prefer_ipv6 Whether IPv6 is the preferred family -- see the class comment.
   */
  void addLink( VNumber user_id, const PeerLink& link, bool prefer_ipv6 = false );

  /**
   * @brief Folds one Ping/Pong round-trip sample into link_id's smoothed RTT.
   *
   * The first sample sets it; later ones move it by an eighth of the
   * difference, TCP's own smoothing, so one slow Pong does not make a link
   * look slow. A sample for an unknown link is ignored.
   */
  void recordRttSample( VNumber user_id, quint64 link_id, int rtt_msecs );

  /**
   * @brief Advances the within-class hysteresis by one tick; returns the peers whose primary link changed.
   *
   * For each peer, the fastest other link of the primary's class with a
   * smoothed RTT under half the primary's is the challenger; it takes over
   * once it stayed the challenger for c_rttHysteresisTicks ticks in a row.
   * A tick without such a link resets the count. Links without a sample
   * never take part.
   */
  QList<VNumber> onTick( bool prefer_ipv6 = false );

  /** @brief Consecutive ticks a faster link of the same class must stay under half the primary's RTT before it becomes the primary -- about 10 s at Core's 1 s tick. */
  static constexpr int c_rttHysteresisTicks = 10;

  /** @brief Forgets one link; when it was the primary, the best remaining link -- best class, then preferred family, then earliest added -- becomes the primary. */
  void removeLink( VNumber user_id, quint64 link_id, bool prefer_ipv6 = false );

  /** @brief Forgets every link of user_id. */
  void removeUser( VNumber user_id );

  /** @brief Forgets every Bluetooth link of user_id (bluetooth_links true) or every TCP one (false), the primary moving as removeLink() does. */
  void removeLinks( VNumber user_id, bool bluetooth_links, bool prefer_ipv6 = false );

  /** @brief user_id's links, in the order they were added. */
  [[nodiscard]] QList<PeerLink> links( VNumber user_id ) const;

  /** @brief The id of user_id's primary link, or 0 when it has none -- NetworkManager then picks any usable link. */
  [[nodiscard]] quint64 primaryLinkId( VNumber user_id ) const;

  /** @brief True while user_id has at least one link. */
  [[nodiscard]] bool hasLinks( VNumber user_id ) const;

  /** @brief Every user with at least one link, in no particular order. */
  [[nodiscard]] QList<VNumber> userIds() const;

  /**
   * @brief Records whether one link is still answering, and re-elects the primary when the one that stopped was carrying the messages.
   *
   * The ordinary RTT hysteresis of onTick() cannot do this job -- a
   * silent link stops producing RTT samples, so its stale average may
   * well still look like the best.
   *
   * **State of the table, not an argument of one call**: the first
   * version moved the primary once, at the moment the probe reported,
   * and the two other elections -- the RTT challenge on the tick and
   * the re-election when a link is removed -- put the silent link
   * straight back, because a link that has stopped answering keeps its
   * last RTT sample for ever. All three now honour this flag, with one
   * fallback: when *no* link answers, the ordinary rules apply to all
   * of them.
   * @param user_id The peer the link belongs to.
   * @param link_id The link whose state changed.
   * @param is_answering False when the probe reported it silent, true when it spoke again.
   * @param prefer_ipv6 The address-family preference, as everywhere else here.
   * @return true when the primary actually moved, so the caller can announce it.
   */
  bool setLinkAnswering( VNumber user_id, quint64 link_id, bool is_answering, bool prefer_ipv6 = false );

  /**
   * @brief Records whether one link's handshake proved a key other than the pinned one, and re-elects the primary when it is a disputed one.
   *
   * Kept by Core from the link's proven key and the user's pin, so a pin
   * that changes moves the dispute from one link to another.
   * @param user_id The peer the link belongs to.
   * @param link_id The link whose state changed.
   * @param is_disputed True when the link proved another key (PeerLink::isDisputed).
   * @param prefer_ipv6 The address-family preference, as everywhere else here.
   * @return true when the primary actually moved.
   */
  bool setLinkDisputed( VNumber user_id, quint64 link_id, bool is_disputed, bool prefer_ipv6 = false );

  /** @brief Whether at least one link to this peer is still answering -- false for a peer with no links at all. */
  [[nodiscard]] bool hasAnsweringLink( VNumber user_id ) const;

private:
  struct UserLinks
  {
    QList<PeerLink> links;
    quint64 primaryLinkId{ 0 };
    quint64 challengerLinkId{ 0 }; /**< The link currently counting towards taking over within the primary's class -- see onTick(). */
    int challengerTicks{ 0 };
  };

  /** @brief Picks the primary among the links that answer, or among all of them when none does; true when it moved. */
  bool electPrimary( UserLinks& user, bool prefer_ipv6 );

  QHash<VNumber, UserLinks> m_users;
};

#endif // MM_PEERLINKTABLE_H
