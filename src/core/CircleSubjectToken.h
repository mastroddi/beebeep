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
#ifndef MM_CIRCLESUBJECTTOKEN_H
#define MM_CIRCLESUBJECTTOKEN_H

#include "CircleList.h"

#include <QByteArray>
#include <QDataStream>
#include <QList>
#include <QUuid>

/**
 * @class CircleSubjectToken
 * @brief What a person's list says of one circle to whoever its peer list reaches: a tag bound to that person alone.
 *
 * token = the first c_size bytes of HMAC-SHA256, keyed by the UTF-8 of the
 * circle's comparison key (CircleName::key()), over c_label, the subject's
 * uuid and its E2E identity public key. A far receiver computes the same for
 * each of its own circles and learns which of them the subject is in.
 *
 * **Bound to the subject and its key**: a list copied onto another person's
 * entry, or under another key, says nothing. **One list for every
 * receiver**: it rides in the subject's preferences, which are the same
 * bytes for every peer, and a hop copies it into its gossip entry without
 * reading it. **Deliberately not padded**: the count is the price of one
 * list for all -- a holder sees how many circles each person has, and tests
 * a guessed name against everybody at once (one HMAC per person). The link
 * between two people keeps its padded, pair-bound declaration
 * (CircleLinkToken).
 */
class CircleSubjectToken
{
public:
  /** @brief The bytes of one token. */
  static constexpr int c_size = 8;

  /** @brief The most tokens a list holds, and a reader keeps: one per circle that counts. */
  static constexpr int c_maxCount = CircleList::c_maxCount;

  /** @brief The token of circle for subject under subject_key; empty for an invalid name, a null uuid or an empty key. */
  [[nodiscard]] static QByteArray of( const CircleName& circle, const QUuid& subject, const QByteArray& subject_key );

  /**
   * @brief The subject's list: a token per circle of circles.announced(), sorted.
   * @return At most c_maxCount tokens; none when the subject's uuid or key is not known.
   */
  [[nodiscard]] static QList<QByteArray> listOf( const CircleList& circles, const QUuid& subject, const QByteArray& subject_key );

  /** @brief Those of mine whose token for subject is among the first c_maxCount of tokens: the circles the subject shares with us. */
  [[nodiscard]] static CircleList sharedBy( const CircleList& mine, const QList<QByteArray>& tokens, const QUuid& subject, const QByteArray& subject_key );

  /**
   * @brief Writes a list on the wire: a count byte, then each token's c_size bytes; the first c_maxCount at most.
   *
   * **The one wire form of a list**, the preferences' and the gossip's alike.
   */
  static void writeTo( QDataStream& stream, const QList<QByteArray>& tokens );

  /**
   * @brief Reads a list writeTo() wrote: the first c_maxCount kept, the rest read and dropped -- never refused for its
   * count; a token cut short leaves the stream failed, a truncated payload.
   */
  [[nodiscard]] static QList<QByteArray> readFrom( QDataStream& stream );
};

#endif // MM_CIRCLESUBJECTTOKEN_H
