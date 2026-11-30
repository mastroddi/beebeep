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
#ifndef MM_RELAYDROP_H
#define MM_RELAYDROP_H

#include <QtGlobal>

/**
 * @brief Why a Relay envelope was dropped here before its message was read -- addressed here, or in clear to forward: Core::firstRelayDropFrom()'s kinds.
 *
 * One warning per neighbour and kind, a debug line after: a peer must never
 * be able to flood the log, and a different fault from the same neighbour
 * is still worth one line. Explicit values: each is a bit of a mask.
 */
enum class RelayDrop : quint8
{
  NoE2eKey = 0,      /**< Sealed by an origin whose E2E key this side does not hold (and not held for later), or holds only from gossip whose reporter has made as many rows as it may. */
  Undecryptable = 1, /**< The pinned key does not open it. */
  Unpackable = 2,    /**< Opened, but its bytes do not unpack (an encoding this build does not read, or over the size bound). */
  MalformedInner = 3, /**< The wrapped Message does not decode. */
  Replayed = 4,       /**< Opened here already: the same (origin, envelope id) inside the opened envelopes' memory. */
  PlainNotOwnCard = 5,       /**< In clear, wrapping anything but its origin's own identity card: nothing is relayed in clear but that card. */
  PlainCardRefused = 6,      /**< In clear with its origin's own card, from an origin nobody here knows, whose signature fails or whose neighbour's cards made as many rows as they may. */
  ReplayedByCounter = 7      /**< Sealed and opened, but its replay counter is 0, taken already, or older than the window (RelayReplayWindow): a guard of its own, apart from Replayed's memory of ids. The last value an 8-bit mask holds. */
};

#endif // MM_RELAYDROP_H
