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

#ifndef MM_PRESENCESTATUS_H
#define MM_PRESENCESTATUS_H

#include <QtGlobal>

/**
 * @brief What a person shows the others besides being online: Available (the default, shown as nothing), Busy, In a call, Away.
 *
 * Crosses the version boundary in PresenceStatusPayload: explicit values,
 * append-only, NumPresenceStatus to range-check what arrives. **Other is
 * never sent**: it is how this version reads a status it does not know
 * whose fallback it does not know either, so it sits past the sentinel.
 */
enum class PresenceStatus : quint8
{
  Available = 0, /**< The default: no dot, no word; what silence means. */
  Busy = 1, /**< Set by the person, for a while or until changed. */
  InCall = 2, /**< Set by BeeBEEP while one of its calls is on. */
  Away = 3, /**< Set by BeeBEEP on a computer left alone: no input for a while, or the screen locked. A reader without it shows Other. */
  NumPresenceStatus, /**< Sentinel one past the last real status -- range check only. */
  Other = 255 /**< Never sent: a newer BeeBEEP's status this one cannot name. */
};

#endif // MM_PRESENCESTATUS_H
