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


#ifndef MM_CIRCLETOKEN_H
#define MM_CIRCLETOKEN_H

#include "CircleList.h"

#include <QByteArray>
#include <QList>

/**
 * @class CircleToken
 * @brief What an Announce says of one circle of its sender: a tag only someone who knows the circle's name can test.
 *
 * token = the first c_size bytes of HMAC-SHA256, keyed by the UTF-8 of
 * the circle's comparison key (CircleName::key()), over c_label and the
 * Announce id. A receiver computes the same for each of its own circles
 * over the sender's id and compares: it learns which of its circles the
 * sender shares, and how many the sender has, never the name of another.
 *
 * **Deliberately bound to the id**: the same circle gives another token
 * under every id, so a listener ties nothing across ids or networks.
 * **Deliberately unpadded**: the count of tokens is the count of circles,
 * so a node with none tells a node with none apart, and two offices, one
 * with circles and one without, never dial each other only to close.
 * Whoever knows a circle's name can test whether an anonymous device is
 * in it: accepted.
 */
class CircleToken
{
public:
  /** @brief The bytes of one token. */
  static constexpr int c_size = 8;

  /** @brief The most tokens one Announce carries: CircleList's own bound on a list. */
  static constexpr int c_maxCount = CircleList::c_maxCount;

  /** @brief The token of circle under the Announce id announce_id; empty for an invalid name or an empty id. */
  [[nodiscard]] static QByteArray of( const CircleName& circle, const QByteArray& announce_id );

  /** @brief One token per circle of circles.announced(), in its order: at most c_maxCount. */
  [[nodiscard]] static QList<QByteArray> ofAll( const CircleList& circles, const QByteArray& announce_id );

  /** @brief Those of mine whose token under announce_id is among tokens: the circles the sender shares with us. */
  [[nodiscard]] static CircleList sharedBy( const CircleList& mine, const QList<QByteArray>& tokens, const QByteArray& announce_id );
};

#endif // MM_CIRCLETOKEN_H
