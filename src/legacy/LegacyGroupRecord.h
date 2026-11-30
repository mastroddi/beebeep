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

#ifndef MM_LEGACYGROUPRECORD_H
#define MM_LEGACYGROUPRECORD_H

#include <QString>
#include <QUuid>

/**
 * @struct LegacyGroupRecord
 * @brief The pairing of a native group uuid with the old generation's group `privateId`, plus whether the local user left it.
 *
 * Kept by LegacyDirectory and persisted by LegacyDatabase. The name, members
 * and admins are never here: they are the native Group's, in `beebeep.db`.
 */
struct LegacyGroupRecord
{
  QUuid uuid;
  QString privateId;    ///< Opaque on the old side; compared as an exact string.
  bool hasLeft = false; ///< The old refused list: an old `Request` for this group is answered with `Refused`.

  [[nodiscard]] bool operator==( const LegacyGroupRecord& ) const = default;
};

#endif // MM_LEGACYGROUPRECORD_H
