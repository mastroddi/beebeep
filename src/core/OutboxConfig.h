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


#ifndef MM_OUTBOXCONFIG_H
#define MM_OUTBOXCONFIG_H

#include <QtGlobal>

/**
 * @struct OutboxConfig
 * @brief The tunable numbers behind the tick-driven outbox.
 *
 * **Its own struct and not a KeepaliveConfig field**: the drain cap has
 * nothing to do with deciding whether a peer is alive, and a second
 * outbox number added later should find a home for it that is not
 * called "keepalive".
 */
struct OutboxConfig
{
  /**
   * How many recipients the tick may serve, at most, in one pass.
   *
   * **The cap has a reason and it stays**: several peers coming back
   * together -- this machine waking from sleep -- must not have their
   * catch-up traffic delivered as one burst. But a *fresh* message does
   * not wait for it, and the recipients are served oldest-first rather
   * than in whatever order a QHash happens to hold them.
   */
  int maxUsersDrainedPerTick{ 5 };

  /**
   * How many messages to recipients reached only through a relay may
   * leave at once in one tick, counting every message of each queue a
   * fresh post drains; a recipient past it is first in line at the next
   * tick. Below a single hop's per-origin refill (RelayRateLimiter, 20
   * envelopes a tick), so a message to a large group behind one hop is
   * spread over ticks rather than refused there. Zero sends none at
   * once: every relayed message rides the tick, as with no budget.
   */
  int maxRelayedFreshSendsPerTick{ 10 };

  /**
   * The receiving end of a relay, beside the sending end's number above:
   * Relay envelopes addressed here that arrived before their origin's E2E
   * key are held (RelayEnvelopeHold), still sealed, until the key is
   * pinned -- at most this many in all (the oldest goes); zero holds
   * none: such an envelope is dropped.
   */
  int relayHeldEnvelopesMax{ 32 };

  /**
   * A download whose link is up and that has had no chunk for this long
   * asks its sender again, from the bytes it holds: whatever lost the
   * chunks (a stream gone into a dying link, a request lost), the side
   * that waits is the one that knows. **No chunk at all, never a low
   * rate**: any chunk restarts the wait, so a slow link never trips it.
   * Above the link's own dead silence, so a dying link declares itself
   * first.
   */
  int fileTransferStallMsecs{ 30000 };

  /** Each ask doubles the next wait, up to this; any chunk brings it back to fileTransferStallMsecs. */
  int fileTransferStallMaxMsecs{ 240000 };

  /**
   * After this many asks in a row with no chunk in between, while the
   * download could move, it asks no more until the peer's next link-up or
   * chunk. **Never a failure**: a sender holding the request behind its
   * own concurrency cap answers nothing, and that wait is no fault; the
   * download stays for its person to cancel. About an hour and a half at
   * the default waits.
   */
  int fileTransferStallAsksMax{ 24 };

  /**
   * After this many links in a row lost before a download kept one more
   * byte, it resumes by itself over Bluetooth no more: it stays Paused for
   * a person's Resume or for a network link. A link that dies at the same
   * point each time would otherwise be dialed and lost for good, at the
   * cost of both batteries. Never a failure.
   */
  int fileTransferFruitlessTriesMax{ 3 };

  /** At most this many held for one origin (its oldest goes); zero holds none. */
  int relayHeldEnvelopesPerOrigin{ 4 };

  /**
   * At most this many held that one neighbour delivered (its oldest goes);
   * zero holds none. The origin is whatever an envelope claims, so this is
   * what stops one neighbour under fresh origins from filling the hold.
   */
  int relayHeldEnvelopesPerNeighbour{ 8 };

  /** At most this many Relay payload bytes held in all (the arriving neighbour's own oldest go; with none of its own, or a larger envelope alone, it is not held); zero holds none. */
  int relayHeldEnvelopeBytes{ 16 * 1024 * 1024 };

  /**
   * At most this many Relay payload bytes held that one neighbour
   * delivered (its oldest go; a larger envelope alone is not held); zero
   * holds none. A quarter of the total, as 8 of 32 by count: with the
   * defaults no single neighbour reaches the total's count or bytes, which
   * is what makes "not held when it has none of its own" safe.
   */
  int relayHeldEnvelopeBytesPerNeighbour{ 4 * 1024 * 1024 };

  /** A held envelope whose origin's key has not come in this long is dropped. */
  int relayHeldEnvelopeMsecs{ 5000 };

  /**
   * How long a UserIdentityRequest sent through a relay -- to a peer whose
   * relayed envelope carried a newer profile version than the one held --
   * waits for its answer before another envelope of that peer may ask
   * again: a burst of its messages costs one request.
   */
  int relayIdentityRequestMsecs{ 30000 };
};

#endif // MM_OUTBOXCONFIG_H
