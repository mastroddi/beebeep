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

#ifndef MM_CIRCLELINKTOKEN_H
#define MM_CIRCLELINKTOKEN_H

#include "CircleList.h"

#include <QByteArray>
#include <QList>
#include <QUuid>

/**
 * @class CircleLinkToken
 * @brief What a link or a relayed pair declares of one circle: a tag bound to the two ends and to the keys that proved them.
 *
 * token = the first c_size bytes of HMAC-SHA256, keyed by the UTF-8 of the
 * circle's comparison key (CircleName::key()), over c_label, the
 * declaration's salt, the sender's uuid and E2E identity public key, then
 * the receiver's. The receiver computes the same for each of its own circles, with the sender and itself
 * in the same places, and learns which of its circles the sender shares.
 *
 * **Bound to the pair and its direction**: worth nothing on another pair, and
 * a peer that echoes our tokens back claims no circle (its own tokens for a
 * shared circle differ from ours). **Bound to the keys**: a hop that gossiped
 * other keys for both ends cannot make two people of one circle accept them.
 * **Always c_count tokens, sorted**: the circles past the real ones are
 * random bytes, so the receiver learns which of its circles we share and
 * nothing else -- neither how many we have nor whether we have any.
 * **A fresh salt for each declaration** (freshSalt()), so no token is ever
 * seen twice: with the same token each time, two declarations compared --
 * one before, one after we turn some circles on -- would differ in exactly
 * as many as changed.
 *
 * Whoever knows a circle's name can test our tokens for it (one HMAC per
 * guess): the name is the key, by design.
 */
class CircleLinkToken
{
public:
  /** @brief The bytes of one token. */
  static constexpr int c_size = 8;

  /** @brief The tokens a declaration always carries: one per circle that counts, padded to it. */
  static constexpr int c_count = CircleList::c_maxCount;

  /** @brief The bytes of a declaration's salt. */
  static constexpr int c_saltSize = 16;

  /** @brief c_saltSize random bytes, one declaration's. */
  [[nodiscard]] static QByteArray freshSalt();

  /**
   * @brief The token of circle from sender to receiver under salt; empty for an invalid name, a salt of another size, a null uuid or an empty key.
   */
  [[nodiscard]] static QByteArray of( const CircleName& circle, const QByteArray& salt, const QUuid& sender, const QByteArray& sender_key, const QUuid& receiver,
                                      const QByteArray& receiver_key );

  /**
   * @brief The declaration from sender to receiver: a token per circle of circles.announced(), padded to c_count, sorted.
   * @param salt This declaration's own (freshSalt()), sent beside the tokens; another size gives no declaration.
   * @param circles The circles of this side; those announced() give a token each.
   * @param sender The side the declaration goes from, by its id.
   * @param sender_key That side's public key.
   * @param receiver The side it goes to, by its id.
   * @param receiver_key That side's public key.
   * @return Exactly c_count tokens, or none when an end is not known.
   */
  [[nodiscard]] static QList<QByteArray> declaration( const CircleList& circles, const QByteArray& salt, const QUuid& sender,
                                                      const QByteArray& sender_key, const QUuid& receiver, const QByteArray& receiver_key );

  /**
   * @brief Those of mine whose token from sender to receiver, under the salt that came with them, is among tokens: the circles the sender shares with us.
   */
  [[nodiscard]] static CircleList sharedBy( const CircleList& mine, const QByteArray& salt, const QList<QByteArray>& tokens, const QUuid& sender,
                                            const QByteArray& sender_key, const QUuid& receiver, const QByteArray& receiver_key );
};

#endif // MM_CIRCLELINKTOKEN_H
