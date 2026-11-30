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

#ifndef MM_DIALENDCLASSIFICATION_H
#define MM_DIALENDCLASSIFICATION_H

#include "DialEndFacts.h"
#include "DialOutcome.h"

#include <optional>

/**
 * @brief Tells how an outbound native dial ended, from the facts its socket recorded.
 *
 * The one place the socket's signals become a DialOutcome, so that a
 * platform reporting a failure differently is corrected here and
 * nowhere else. In order:
 *
 * | facts | outcome |
 * |---|---|
 * | handshake completed | Handshaked |
 * | never connected, our connect timer fired | Timeout |
 * | never connected, ConnectionRefusedError | Refused |
 * | never connected, an error of our own machine (no descriptor, no permission, address in use) | std::nullopt |
 * | never connected, any other error | Unreachable |
 * | connected, the peer sent a Bye before any handshake | Refused |
 * | connected, any socket error (the peer closed: RemoteHostClosedError) or our handshake timer fired, no Bye | ClosedBeforeHello |
 * | nothing of the above: we closed it ourselves | std::nullopt |
 *
 * **A Bye before the handshake is Refused, not busy**: the per-host cap of
 * a busy peer closes without a word, while a Bye is a peer alive and
 * saying no (a wrong network password, an encryption policy it will not
 * accept) -- worth a medium backoff, not a retry within seconds.
 * **A stalled handshake is ClosedBeforeHello**: the TCP connect already
 * proved the prefix is not filtered, so this is a loaded host, and it
 * must never count against the prefix the way a Timeout does.
 *
 * **Measured on Linux** (6.12, Qt 6.12.0, a QTcpSocket probe): a closed
 * port answers ConnectionRefusedError at once; an address nobody
 * answers ARP for gives NetworkError ("Host unreachable") only after
 * ~6.1 s -- *after* a 5 s connect timeout, so there it ends as Timeout;
 * no route gives NetworkError at once; a filtered address stays
 * connecting until our timer; an accept followed by a close or an abort
 * gives connected, then RemoteHostClosedError, then disconnected.
 *
 * **Measured on Windows** (11, Qt 6.12.0, the same probe plus a raw
 * Winsock connect): Windows retries the SYN after a reset for 2.0 s,
 * and a QTcpSocket reports ConnectionRefusedError **~4.07 s** after
 * connectToHost(), on loopback and across the LAN alike -- so Windows'
 * connect timeout is 7 s, not 5
 * (NetworkDefaults::c_connectTimeoutMsecs), and a refusal is not taken
 * for a Timeout. A dead, filtered or unrouted address is silence to our
 * timer. Its no-ARP case on a real LAN is not measured yet: it may be
 * NetworkError or silence.
 *
 * **Expected on macOS, not verified** (to be checked with the same
 * probe): macOS may report EHOSTDOWN for no ARP answer, which Qt may
 * not map -- either way it lands in "any other error", i.e.
 * Unreachable. Both are expected to agree with Linux on the filtered
 * and the accept-then-close cases.
 *
 * @param facts What the socket recorded by the time it ended.
 * @return The outcome, or std::nullopt for a dial we ended ourselves (shutdown, network down, a duplicate dropped) -- not an outcome at all.
 */
[[nodiscard]] std::optional<DialOutcome> classifyDialEnd( const DialEndFacts& facts ) noexcept;

/**
 * @brief Whether a connection's end says nobody is at its address any more -- what voids the lease's claims there.
 *
 * **Only an end that means "nobody is there"**:
 *
 * | end | voids |
 * |---|---|
 * | a dial: Timeout, Unreachable | yes |
 * | a dial: Refused by a TCP reset (reachedPeer false) | yes |
 * | a dial: Refused by a Bye before the handshake | no -- a peer alive saying no |
 * | a dial: ClosedBeforeHello | no -- a busy peer, alive: the dialer's busy retry says so |
 * | a dial we ended ourselves (std::nullopt), or one that handshaked | no |
 * | an established link: the peer's Bye | no -- a clean close, the discovery Bye says the rest |
 * | an established link: our keepalive gave up, or a socket error (a reset from a killed process), no Bye | yes |
 * | an established link: an error of our own machine (no descriptor, no buffer, the same list classifyDialEnd() leaves out) | no |
 * | an established link we closed ourselves (a duplicate, a retired link, a block) | no |
 *
 * **Never a key or identity failure**: a handshake that failed that way
 * ended on a Bye (either side's) or on our own close, both "no" above --
 * that peer exists, and SmartIdentityJudge is who handles it. Our own
 * budget or backoff decisions never open a connection, so they never
 * reach here.
 *
 * @param facts What the socket recorded; handshakeCompleted tells a link's end from a dial's.
 * @return True when the claims at that address should be voided.
 */
[[nodiscard]] bool connectionEndFindsNobody( const DialEndFacts& facts ) noexcept;

#endif // MM_DIALENDCLASSIFICATION_H
