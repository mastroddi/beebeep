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
#ifndef MM_TRUSTSOURCE_H
#define MM_TRUSTSOURCE_H

/**
 * @enum TrustSource
 * @brief How an E2E identity-anchor update was learned, for Core::applyE2EIdentityUpdate()'s own governing rule and SmartIdentityJudge's.
 *
 * `Handshake` is a direct network link's handshake, which proves the
 * peer holds the key without being an in-person exchange: it pins
 * Unverified, like gossip. `Introduced` is an identity card in an
 * admin's signed group snapshot (Core::applyIdentityCard()).
 * `OwnIdentity` is the user's own UserIdentity payload delivered in a
 * relay envelope that opened under the key pinned for that very uuid:
 * only the holder of the pinned key could have sealed it, so it may name
 * another key, which `NetworkGossip` -- a third peer's word, or a frame
 * nothing authenticates -- never may once a key is pinned. **Compared
 * by equality only**, never ordered: explicit values, appended. Local
 * only (a signal's argument), never persisted nor on the wire.
 *
 * **In a file of its own**, Core spelling it `Core::TrustSource`: the
 * interface names it without including Core.h.
 */
enum class TrustSource
{
  NetworkGossip = 0,
  Bluetooth = 1,
  Handshake = 2,
  Introduced = 3,
  OwnIdentity = 4
};

#endif // MM_TRUSTSOURCE_H
