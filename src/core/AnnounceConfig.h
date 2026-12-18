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

#ifndef MM_ANNOUNCECONFIG_H
#define MM_ANNOUNCECONFIG_H

#include "NetworkDefaults.h"

#include <QMetaType>

/**
 * @struct AnnounceConfig
 * @brief The tunable numbers of the lease's sender, of the network thread's receiver, of Core's lease table and of Bonjour's pauses.
 *
 * Every value is a `[Scaling]` parameter (AnnounceConfigStore), never a
 * literal: they are hypotheses, to be set against real networks. They
 * cross from Core to the network thread by value, in a queued signal,
 * like DialConfig.
 *
 * **Deliberately never scaled by the effort level**: the announcement
 * budget is a collective cost of the broadcast domain, not what one
 * node chooses to pay for itself.
 */
struct AnnounceConfig
{
  // The sender's period
  int periodMinMsecs{ 10000 };        /**< P_min: the shortest renewal period, whatever the domain's size -- 10 s so that a peer dead without a Bye leaves the lists in ~50 s up to 100 peers. */
  int domainBudgetPerSecond{ 10 };    /**< Announcements per second the whole broadcast domain may spend on renewals: P = max( P_min, N_local / this ). */
  int renewalJitterMinPercent{ 80 };  /**< A renewal fires at P x random [this %, 100 %]; the start burst's offsets are jittered the same way. */
  int validityFactor{ 3 };            /**< T = this x P, declared in every Announce. 3 is what makes "renewed twice more inside any T declared" hold when P at most doubles per renewal. */

  // The start burst
  int startSecondMsecs{ 1000 };       /**< The second Announce of a start, after the first (at once, flagged "new here"). */
  int startThirdMsecs{ 3000 };        /**< The third one: broadcast gets lost. */

  // Immediate announcements, the exit, the bootstrap
  int immediateCooldownMsecs{ static_cast<int>( NetworkDefaults::c_searchIntervalMs ) }; /**< A requested Announce (a profile change, "search users") is at least this far from the previous requested one; a request too soon is coalesced into one deferred send, never lost. */
  int byeRepeatMsecs{ 150 };          /**< The Bye goes twice, this far apart; 0 sends it once. */
  int bootstrapPeersPerSecond{ 100 }; /**< A newcomer's "new here" is answered after a random delay in [0, N_local / this) s, so the answers of a domain arrive spread. */
  int unreachedAnswerSecs{ 60 };      /**< A pair heard whose dial from us ended with no handshake, and with no link since, gets our Announce back by unicast at most this often (SmartUnreachedAnswer): its firewall may let in what answers its own broadcast. 0: never. Never below the renewal period (announcePeriodMinMsecs). */
  int unreachedAnswerMaxSecs{ 3600 }; /**< ...each answer that brings no link doubles that pair's interval, up to this; never below unreachedAnswerSecs. */

  // The receiver on the network thread
  int maxNewPeerVerifiesPerTick{ 200 }; /**< Signatures verified per tick for an Announce whose (uuid, signing key) pair is not yet known -- a flood of fresh uuids cannot own the network thread. Above the bootstrap spread, so a newcomer's answers are never dropped by it. */
  int answersPerSource{ 4 };          /**< A "new here" (or unreached) Announce is answered by unicast to its source: one source address gets at most this many answers a window, and one waiting at a time -- a forger minting a pair per datagram from one address gets one. */
  int answerSourceWindowSecs{ 60 };   /**< ...the window, in seconds. */
  int answersPendingMax{ 64 };        /**< Answers waiting for their spread at once, every source together: more are not answered. */
  int answerSourcesMax{ 1024 };       /**< Source addresses remembered for that budget at once; past it, a new source waits until one's window ends. */
  int validityMinSecs{ 30 };          /**< A peer's declared T is clamped by OUR bounds, never trusted as sent: at least this... */
  int idPeriodSecs{ 3600 };           /**< The longest an anonymous Announce id lives before the next takes over (SmartAnnounceIdSchedule), jittered like the renewals; a start and a change of the joined networks renew it at once. Never below validityMaxSecs: a peer's claim under the old id ends before the id after the next is made. */
  int validityMaxSecs{ 900 };         /**< ...and at most this (15 min), which also bounds how long the network thread remembers a peer heard. */

  // Unicast Announces on a first contact (SmartUnicastAnnounce)
  int unicastBurst{ 10 };             /**< Unicast Announces that may leave at once, every run together: the bucket's size. At most 50 (AnnounceConfigStore::clampAndWarn()). */
  int unicastPerSecond{ 10 };         /**< ...then this many per second: a /24 in about 25 seconds. Each absent address costs one broadcast ARP request, and switches that inspect ARP commonly allow a port about 15 a second: kept under that. At most 50: much faster, a thousand addresses on the link fill a host's neighbour table. */
  int unicastStartJitterMsecs{ 5000 }; /**< A round no person asked for (a start, a restart) opens its runs after a random delay up to this, so computers switched on together do not sweep in step; a search opens at once. 0: no delay. */
  int savedAddressesMax{ 128 };       /**< Saved addresses a start or a search announces to, at most: the most recently reached. 0: none. */
  int subnetLinesMaxNetworks{ 16 };   /**< The /24s the subnet lines of beehosts.ini cover together at a start, in file order (a line narrower than /24 counts one); the rest is left out, and the log says so. 0: no subnet line is announced to. */
  int ownSubnetRadius{ 1 };           /**< "Search again" also announces to our own subnet when it is a /24 or smaller (whole); a wider one gets this many aligned /24s, ours first, then the nearest inside it. 0: no own-subnet run. The Near distance (SearchDistance). */
  int searchMediumNetworks{ 4 };      /**< The aligned /24s a search at the Medium distance announces to: ours and the nearest around it, across our prefix unless the administrator forbids it (~1 000 addresses, ~2 min at the default pace). Never fewer than ownSubnetRadius. */
  int searchFarNetworks{ 16 };        /**< The same at the Far distance (~4 000 addresses, ~7 min). Never fewer than searchMediumNetworks. */
  int ownSubnetRunAnswerWaitMsecs{ 5000 }; /**< After a search's own-subnet run sent its last address, how long its answers are waited for before the run is said finished, answered or not (NetworkManager::ownSubnetRunEnded()). 0: at once. */
  int searchNetworkWaitMsecs{ 30000 }; /**< How long a search whose network went away waits for the next one before it is over: changing Wi-Fi leaves every network for some seconds (NetworkManager::setJoinedNetworks()). 0: it never waits. */

  // The old datagram (the legacy bridge)
  int legacyBeepPeriodSecs{ 60 };     /**< Where a 5.x is a fact (an old installation here, a 5.x linked once, or a 5.x datagram heard this run), the old `BEE-BEEP` goes again every this many seconds, by broadcast and to the hosts to contact, each wait jittered like the renewals (renewalJitterMinPercent): a 5.x dials whoever it hears, and hears only datagrams. 0: never; otherwise 10 to 3600. */
  int legacyBeepAnswerSourcesMax{ 256 }; /**< The most sources a 5.x datagram heard is answered to within one legacyBeepPeriodSecs (SmartLegacyBeep::mayAnswer()): each source once a period; when that many are held nobody new is answered until one's period lapses, never the oldest pushed out (a forged source would buy more beeps). At least 1. */

  // Peers a link found out of sight with no network password (Core's OutOfSightRedials)
  int outOfSightRedialsMax{ 256 }; /**< The most remembered, to be dialed again when our circles bring them into sight; the oldest goes first. 0: none (one comes back at its next anonymous id, or at either side's next start). */

  // Core's lease table
  int leaseWirelessStretchPercent{ 133 }; /**< A claim heard on an interface that is not wired (Wi-Fi, or a kind that cannot be told) lives this % of its clamped T: x4/3, for the losses of a radio. 100 turns it off. */

  // Bonjour's requests the system ended (BonjourDiscoverer)
  int bonjourRetryFirstMsecs{ 2000 }; /**< The first pause before a lost registration or browsing is asked again; doubled after each failed attempt, the first again once a registration is confirmed. */
  int bonjourRetryMaxMsecs{ 60000 };  /**< The longest pause; one below bonjourRetryFirstMsecs is taken as it. */
  int bonjourDeniedRetryMsecs{ 3000 }; /**< The pause before a request the system refused by policy (the Local Network permission refused) is asked again; never grown, so the permission given is seen within it. */
  // A known peer's connect-time requests (Core::postIdentityRequests())
  int identityWaitMsecs{ 2000 }; /**< How long a known peer's identity, profile and avatar requests wait at link-up for the AnnounceBinding of the link, whose stamps may spare them; at its end they go as without one. 0: asked at link-up, never spared after a restart. */
  // A search with Bluetooth (Core::searchUsers())
  int bluetoothSearchMsecs{ 30000 };  /**< How long a search with Bluetooth advertises and scans, and so lasts: two people pressing Search up to this far apart meet. Never shorter than the network's own window (NetworkDefaults::c_searchIntervalMs). */

  bool operator==( const AnnounceConfig& ) const = default;
};

Q_DECLARE_METATYPE( AnnounceConfig )

#endif // MM_ANNOUNCECONFIG_H
