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

#ifndef MM_SMARTPRESENCESLOTS_H
#define MM_SMARTPRESENCESLOTS_H

#include "CompactTaggedPayload.h"

#include <QList>
#include <QUuid>

/**
 * @class SmartPresenceSlots
 * @brief Chooses who gets one of the tagged presence's slots -- who can recognise this device over Bluetooth for one rotation.
 *
 * A presence carries 16 slots, one per person who may recognise it.
 * With 16 candidates or fewer everyone gets one; with more, those with
 * messages waiting for them come first (they are the ones a recognition
 * delivers something to), then the favourites, then everyone else **in
 * turn**: each rotation moves the window over the tier that does not fit,
 * so over a few rotations every candidate is recognisable for a while.
 * **Last, those only met** (isMet: known by a meeting, neither contact nor
 * in a group of ours): whoever connected last first, **deliberately with no
 * turn** -- the one just met is the one who may write, and an office's
 * hundreds would otherwise share the few slots left.
 * Who is a candidate at all (the setting "who can recognise me") is the
 * caller's to say.
 *
 * **Deliberately sorted by uuid inside**: the caller's order (a hash's)
 * must not decide who waits, and the same candidates give the same window
 * for the same rotation.
 *
 * **Pure**: the caller passes the rotation's number.
 */
class SmartPresenceSlots
{
public:
  /** @brief Someone who may recognise this device. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Candidate
  {
    QUuid uuid;
    bool hasQueuedMessages{ false };
    bool isFavourite{ false };
    bool isMet{ false };             /**< Known by a meeting only: after everybody else. */
    qint64 lastConnectionMsecs{ 0 }; /**< Read for isMet alone: the latest first. */
  };

  /**
   * @brief The uuids that get a slot this rotation, at most slot_count, each once.
   * @param candidates Everyone who may recognise this device; their order does not matter (they are sorted inside).
   * @param rotation Counts the rotations; the window over the tier that does not fit moves with it.
   * @param slot_count How many slots the presence payload holds; at most that many uuids are returned.
   */
  [[nodiscard]] static QList<QUuid> choose( const QList<Candidate>& candidates, quint64 rotation,
                                            int slot_count = static_cast<int>( CompactTaggedPayload::c_slotCount ) );
};

#endif // MM_SMARTPRESENCESLOTS_H
