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


#ifndef MM_SHOWNPRESENCE_H
#define MM_SHOWNPRESENCE_H

#include "PresenceStatus.h"

#include <QString>

class User;
struct UserFacts;

/**
 * @brief What a user's presence status shows in every list and header: one key per status, decided in one place.
 *
 * **Shown only on a contact that counts now** (UserFacts::effectiveContact):
 * only contacts tell us their status, and a paused contact (a key change
 * not confirmed, a link proving another key) shows none, so a status
 * never sits on an outlined contact mark. Anyone else's status stays in
 * Core, shown nowhere. Available is the empty key: nothing is shown.
 */
class ShownPresence
{
public:
  /** @brief The key QML reads for status: "" (Available), "busy", "inCall" or "other". */
  [[nodiscard]] static QString keyOf( PresenceStatus status );

  /** @brief keyOf() of what user shows: its PeerPresence while it is a contact that counts, "" otherwise. */
  [[nodiscard]] static QString keyOf( const User& user, const UserFacts& facts );
};

#endif // MM_SHOWNPRESENCE_H
