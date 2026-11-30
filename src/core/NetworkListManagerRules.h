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

#ifndef MM_NETWORKLISTMANAGERRULES_H
#define MM_NETWORKLISTMANAGERRULES_H

#include "JoinedNetwork.h"
#include "NetworkListManagerAnswer.h"

#include <QDateTime>

/**
 * @namespace NetworkListManagerRules
 * @brief How LocalNetworkProbe_win.cpp turns a Network List Manager answer into a JoinedNetwork.
 *
 * **Deliberately separate from the probe and platform-independent** (the
 * LinuxProcNetParser pattern): the rules are unit-tested on any machine
 * from captured answers, while the probe itself only makes the COM calls.
 *
 * **Why a hold at all**: when a link comes back, NLM first puts the
 * adapter on a provisional network of its own -- named "Identifying...",
 * a GUID of its own, always Public -- and moves it to the real network a
 * couple of seconds later. Taken at face value it becomes a stored
 * network, and the peers that reconnect inside that window are seen on
 * it. NLM exposes no property that says "still being identified" (its
 * connectivity reaches the real network's own values before it is
 * replaced); what it does expose is when it created the network, and the
 * provisional one is always brand new.
 */
namespace NetworkListManagerRules
{

/**
 * @brief Returns whether a network NLM stamped created_stamp is still to be treated as being identified, the clock reading local_now_stamp in local wall time and utc_now_stamp in UTC.
 *
 * True while `0 <= now - created < hold_secs` against
 * either reading; a hold_secs of 0 or less holds nothing (NetworkClassifierConfig::networkIdentificationHoldSecs).
 * All three are wall-clock fields held with a UTC spec and
 * **never converted between time zones**: NLM stamps local wall time
 * (measured on Windows 11, undocumented), so the stamp is compared with
 * the local wall clock as it stands, and no daylight-saving rule can move
 * it by an hour. **Deliberately against the UTC reading too**: should a
 * machine stamp UTC, as a FILETIME usually is, the rule still holds the
 * provisional network, where one reading alone would silently never hold
 * anything; the price is that a network created exactly the zone's offset
 * ago is held once for the hold's length. **Deliberately false** for an
 * invalid stamp (NLM gave none: nothing to hold by) and for
 * one in the future of both readings (the clock set back since NLM stamped
 * it: a provisional network is always stamped "now"). The system clock,
 * deliberately not ClockGuard's: NLM stamps with the same system clock the
 * probe reads, and the question is how long ago NLM made the network. **A
 * clock jump costs at most one hold**: set back to within hold_secs after
 * a known network's creation, it holds that network once more; jumped
 * forward during a provisional network's second or two, it lets that one
 * through unheld.
 */
[[nodiscard]] bool isBeingIdentified( const QDateTime& created_stamp, const QDateTime& local_now_stamp, const QDateTime& utc_now_stamp, int hold_secs );

/** @brief Returns whether answer names a network (a non-null id) that isBeingIdentified() still holds. */
[[nodiscard]] bool isHeld( const NetworkListManagerAnswer& answer, const QDateTime& local_now_stamp, const QDateTime& utc_now_stamp, int hold_secs );

/**
 * @brief Returns fallback -- an interface already filled by NetworkFingerprint::subnetFallbackNetwork() -- identified by answer.
 *
 * - A null answer.networkId leaves fallback as it is (the `subnet:` id).
 * - A network still being identified (isHeld()) is reported with an
 *   **empty networkId** and no system category, keeping the interface's
 *   own name and addresses: LocalNetworkProbeInterface's "not identified
 *   yet" contract, so no row is stored for it and a peer on it counts as
 *   on an unknown network until a later call.
 * - Otherwise the `system:` id, NLM's category and (when not empty) NLM's name.
 */
[[nodiscard]] JoinedNetwork withSystemNetwork( const JoinedNetwork& fallback, const NetworkListManagerAnswer& answer, const QDateTime& local_now_stamp,
                                               const QDateTime& utc_now_stamp, int hold_secs );

} // namespace NetworkListManagerRules

#endif // MM_NETWORKLISTMANAGERRULES_H
