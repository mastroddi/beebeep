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

#ifndef MM_GROUPTRAILINGASPECT_H
#define MM_GROUPTRAILINGASPECT_H

#include "GroupAspectSigning.h"

#include <QByteArray>
#include <QDateTime>
#include <QUuid>

/**
 * @struct GroupTrailingAspect
 * @brief One trailing aspect of a group as signed by the admin who set it: its id, timestamp, value bytes and signature.
 *
 * Plain data holder. A group field added after the four aspects signed in
 * the middle of the snapshot (GroupAspectSigning::Aspect) travels as one
 * of these, after the cards, in one generic shape whatever it holds.
 *
 * **Judged alike, known or not**: last writer wins on the timestamp, then
 * a signer among the group's admins, its signature verified over
 * signedBytes(), which take the value as carried. So a node keeps,
 * persists and forwards verbatim an aspect a newer build added, original
 * signature included -- it never applies it and never re-signs it.
 *
 * **Bounded on the wire** (GroupPayload): a value over c_maxValueBytes,
 * and an unknown aspect past c_maxUnknownAspects, are dropped -- the
 * entry, never the group. Protocol limits, the same on every node, not
 * tunables.
 */
struct GroupTrailingAspect
{
  /** @brief The largest value an entry may carry: a group field's room, with the rules at a few bytes. */
  static constexpr int c_maxValueBytes = 4096;
  /**
   * @brief The most entries of ids this build does not read that a group keeps; the known ones are never counted.
   *
   * **Deliberately room for many later fields**: an unknown entry past it is
   * neither forwarded nor in the digest, so a member of this build would
   * resync with newer ones at every connect. 32 values of c_maxValueBytes are
   * 128 KiB at the very worst, in a payload, a stored row and the digest's
   * input -- no field a group carries is near that.
   */
  static constexpr int c_maxUnknownAspects = 32;

  quint8 aspect{ 0 };                      /**< Its id, from GroupAspectSigning::c_firstTrailingAspect up. */
  QDateTime lastModified;                  /**< When it was set; invalid for an aspect never set. */
  QByteArray value;                        /**< Its value, the bytes as signed. */
  GroupAspectSigning::Signature signature; /**< Who set it and the signature; unsigned for a node that could not sign. */

  /** @brief Whether it may be held at all: a trailing id (never a middle aspect's), set (absent is no information), its value within c_maxValueBytes. */
  [[nodiscard]] bool isWellFormed() const noexcept
  {
    return aspect >= GroupAspectSigning::c_firstTrailingAspect && lastModified.isValid() && value.size() <= c_maxValueBytes;
  }

  /** @brief Whether this build reads it: an id of GroupAspectSigning::TrailingAspect. */
  [[nodiscard]] bool isKnown() const noexcept
  {
    return aspect >= GroupAspectSigning::c_firstTrailingAspect && aspect < static_cast<quint8>( GroupAspectSigning::TrailingAspect::NumTrailingAspects );
  }

  /** @brief The bytes its signature covers, for the group group_uuid. */
  [[nodiscard]] QByteArray signedBytes( const QUuid& group_uuid ) const
  {
    return GroupAspectSigning::trailingAspectBytes( group_uuid, aspect, lastModified, value );
  }

  [[nodiscard]] bool operator==( const GroupTrailingAspect& other ) const = default;
};

#endif // MM_GROUPTRAILINGASPECT_H
