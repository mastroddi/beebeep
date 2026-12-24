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


#ifndef MM_LASTWRITERSTAMP_H
#define MM_LASTWRITERSTAMP_H

#include <QDateTime>

/**
 * @class LastWriterStamp
 * @brief Mints the lastModified() a local change carries, so a wrong system clock cannot silence it.
 *
 * **Why a local change is not simply stamped "now"**. Profile, avatar,
 * every group field and reactions are last-writer-wins on a wall-clock
 * lastModified: whoever holds the later date wins, and a strictly older
 * one is discarded as stale. Two things then break on a machine whose
 * clock is wrong, neither of them that machine's own business:
 * * **from a clock in the past**, a rename made now carries a date older
 *   than the one every peer already holds for that same field, so it is
 *   dropped everywhere -- including, since the same rule runs locally,
 *   on the machine that made it;
 * * **from a clock in the future**, a field written under a 2099 date is
 *   frozen: nobody can change it again until 2099 actually arrives.
 *
 * **The rule**: the later of `now` and *the value this installation
 * currently holds for that same field, plus one millisecond*. A local
 * change is therefore always strictly newer than what it replaces,
 * whatever the clock says, and no wire format changes: a later stamp is
 * simply a high version number the next writer goes one millisecond past.
 *
 * **Unless the reader has a ceiling**. Whoever reads a profile, an avatar
 * or a reaction takes any date, so going past it is always enough. Whoever
 * reads a group aspect refuses a stamp years past its own clock: going one
 * millisecond past a held 2099 would make a change nobody takes, for ever.
 * There the caller passes the same ceiling, and a known value past it
 * counts as none: the change is stamped now.
 *
 * **"Known" is the value this installation currently holds for that one
 * field, whoever wrote it** -- not the last value *we* wrote. That is
 * what makes a rename from a clock stuck in 2019 win: it is minted one
 * millisecond above the 2026 stamp the peers' own rename left behind.
 *
 * **Deliberately not a Smart... class**: it computes a number, it does not
 * choose between courses of action. No clock of its own either -- now is
 * always an argument, which is also the test seam.
 *
 * The +1 ms half is older than this class:
 * Core::nextMembersLastModified() already did exactly this for a
 * group's membership, after two adds inside one millisecond tied and
 * the second was ignored. This generalizes it to every
 * last-writer-wins field.
 */
class LastWriterStamp
{
public:
  /**
   * @brief The stamp a local change to that field must carry.
   * @param now What the clock says right now -- trusted only as a lower bound.
   * @param known What this installation currently holds for that same field; invalid (never set) simply yields now.
   * @param ceiling The latest stamp the field's readers take; a known past it counts as never set. Invalid (the default) for a field with none.
   * @return now when it is already strictly later than known, otherwise known + 1 ms.
   */
  [[nodiscard]] static QDateTime next( const QDateTime& now, const QDateTime& known, const QDateTime& ceiling = QDateTime() ) noexcept;
};

#endif // MM_LASTWRITERSTAMP_H
