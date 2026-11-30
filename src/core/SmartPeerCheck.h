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

#ifndef MM_SMARTPEERCHECK_H
#define MM_SMARTPEERCHECK_H

#include "CoreTypes.h"
#include "KeepaliveConfig.h"
#include "PeerCheckProtocol.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QUuid>

#include <functional>

/**
 * @class SmartPeerCheck
 * @brief "Please check X" to a group's other members: whom to tell, and what to do when told.
 *
 * The network half of "sure" is SmartSilenceJudge's (our own write, a
 * read-backed Peer verdict, a second Ping's silence, no "me", no late
 * tick): NetworkManager::peerSuspected() says it. This class adds the
 * group half on the send side, and decides the whole receive side.
 * **Decides, never acts**, like SmartDialer: Core states the facts and
 * sends, or asks NetworkManager::checkPeer() to probe. Monotonic clock
 * and random source injected.
 *
 * **Sending** (suspected()): only toward the groups where a message of
 * ours X owes an answer to went out over a direct link and is still
 * unacknowledged -- the members of exactly those groups are about to
 * write to X too, and hold links to it. One message per member even if
 * it shares several such groups with us, only members online over a
 * native direct link right now, at most hintMaxRecipients of them at
 * random (0 turns sending off), and **once per episode**: X is not told
 * about again until it responds or goes away (peerRecovered()).
 * **Deliberately not through SmartOutbox**: a hint that cannot leave now
 * is worthless later, and it is bounded by construction (at most
 * hintMaxRecipients per X per episode); Core sends it on the link at
 * once and counts it in NetworkStats::notePeerChecksSent().
 *
 * **Receiving** (onRequest()): **a hint, never a state** -- nobody is
 * shown as not responding on hearsay; a hint only schedules our own
 * probe of X, at a random [0, hintJitterMsecs) so the members of a large
 * group do not all ping X in the same millisecond. Ignored, in this
 * order: undecodable; X unknown or us; the group unknown, or the sender,
 * X or we not its members as we know them; X not Online over a native
 * link of ours; X already not responding to us; a second hint from the
 * same sender within hintSenderIntervalMsecs (**untrusted input**); a
 * check of X already waiting (coalesced); hintMaxPending checks already
 * waiting (0 turns acting on hints off). When a check comes due Core
 * re-reads the facts (still direct, still not already known) before
 * NetworkManager::checkPeer() re-reads its own.
 *
 * **Bounded**: the episode set holds only suspects we told about, each
 * dropped the moment it responds, goes offline or loses its last link
 * (bounded by the peers currently not responding to us); the pending
 * checks by hintMaxPending; the per-sender memory is **not** bounded by
 * hintMaxPending -- it must outlive the check it scheduled -- but by the
 * senders that got past every other guard: authenticated peers with a
 * direct link to us (a relayed PeerCheck is dropped before it gets here,
 * Core::onRelayMessageReceived()) and members of a group we share, one
 * entry each; every entry expires hintSenderIntervalMsecs after it was
 * set (prune(), run on every request and every due check).
 */
class SmartPeerCheck
{
public:
  using MonotonicClock = std::function<qint64()>;
  using RandomBelow = std::function<quint32( quint32 )>;

  /**
   * @struct GroupFacts
   * @brief One group with a direct, unacknowledged message of ours to the suspect, as Core sees it now.
   */
  struct GroupFacts
  {
    VNumber groupId{ ID_INVALID };
    QUuid groupUuid;
    QList<VNumber> reachableMembers; /**< Online over a native direct link, not responding-silent themselves; neither us nor the suspect. */
  };

  /**
   * @struct Target
   * @brief One PeerCheck to send.
   */
  struct Target
  {
    VNumber recipientId{ ID_INVALID };
    VNumber groupId{ ID_INVALID };
    QUuid groupUuid;
  };

  /**
   * @struct RequestFacts
   * @brief What Core knows about a received PeerCheck, at the instant it arrives.
   */
  struct RequestFacts
  {
    bool isDecodable{ false };
    bool isKnownPeer{ false };     /**< X resolves to a user we know (never minted from the hint), and is not us. */
    bool isMember{ false };        /**< The group is known, and the sender, X and we are all its members as we know them. */
    bool isDirect{ false };        /**< X is Online over a native network link of ours. */
    bool isAlreadyKnown{ false };  /**< X is already not responding to us. */
  };

  /**
   * @struct Decision
   * @brief What onRequest() decided.
   */
  struct Decision
  {
    bool isScheduled{ false };
    PeerCheckProtocol::IgnoreReason reason{ PeerCheckProtocol::IgnoreReason::NumIgnoreReasons }; /**< When not scheduled. */
    qint64 dueInMsecs{ 0 };        /**< When scheduled: the jitter. */
  };

  SmartPeerCheck( const KeepaliveConfig& config, MonotonicClock monotonic_msecs, RandomBelow random_below );

  SmartPeerCheck( const SmartPeerCheck& ) = delete;
  SmartPeerCheck& operator=( const SmartPeerCheck& ) = delete;
  SmartPeerCheck( SmartPeerCheck&& ) = delete;
  SmartPeerCheck& operator=( SmartPeerCheck&& ) = delete;

  /** @brief The hint* numbers in force; what is already pending keeps its due time. */
  void setConfig( const KeepaliveConfig& config );

  /**
   * @brief We are sure suspect_id stopped answering us: whom to tell.
   * @param suspect_id The peer that stopped answering.
   * @param groups The groups with a direct, unacknowledged message of ours to suspect_id.
   * @return At most hintMaxRecipients targets, one per member, at random; empty when sending is off, or suspect_id was already told about in this episode.
   */
  [[nodiscard]] QList<Target> suspected( VNumber suspect_id, const QList<GroupFacts>& groups );

  /** @brief suspect_id responded, went offline or lost its last link: its episode is over. */
  void peerRecovered( VNumber suspect_id );

  /** @brief True while suspect_id was told about in its current episode. */
  [[nodiscard]] bool wasToldAbout( VNumber suspect_id ) const noexcept;

  /** @brief A PeerCheck from sender_id about suspect_id arrived: ignore it, or schedule our own check. */
  [[nodiscard]] Decision onRequest( VNumber sender_id, VNumber suspect_id, const RequestFacts& facts );

  /** @brief The suspects whose check is due now, taken out of the pending set. */
  [[nodiscard]] QList<VNumber> takeDue();

  /** @brief Milliseconds until the earliest pending check is due (0 if one already is), or -1 with nothing pending. */
  [[nodiscard]] qint64 msecsUntilNextDue() const;

  [[nodiscard]] int pendingCount() const noexcept;
  [[nodiscard]] int rememberedSenderCount() const noexcept;

  /** @brief Drops every sender whose interval is over. */
  void prune();

  /** @brief The network was reset: nothing is kept. */
  void reset();

private:
  KeepaliveConfig m_config;
  MonotonicClock m_monotonicMsecs;
  RandomBelow m_randomBelow;
  QSet<VNumber> m_toldAbout;                 /**< Suspects told about in their current episode. */
  QHash<VNumber, qint64> m_lastActedBySender; /**< Sender -> when its last hint was acted on; expires after hintSenderIntervalMsecs. */
  QHash<VNumber, qint64> m_dueBySuspect;      /**< Suspect -> when its check is due; at most hintMaxPending. */
};

#endif // MM_SMARTPEERCHECK_H
