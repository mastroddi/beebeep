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

#ifndef MM_LEGACYINSTALLATIONGROUP_H
#define MM_LEGACYINSTALLATIONGROUP_H

#include "LegacyUserRecord.h"

#include <QDateTime>
#include <QList>
#include <QString>

/**
 * @struct LegacyInstallationGroup
 * @brief One group chat of an old BeeBEEP 5.x installation, as its `[Group] List` saved it (old `Protocol::saveGroup()`).
 *
 * The members never include the local user (the old client left it out and
 * re-added it on load); each is described the way an old group member record
 * is.
 */
struct LegacyInstallationGroup
{
  QString name;
  QString privateId;
  QList<LegacyUserRecord> members;
  QDateTime lastModified;
  bool isSilenced = false; ///< Listed in `[Group] Silenced`.
};

#endif // MM_LEGACYINSTALLATIONGROUP_H
