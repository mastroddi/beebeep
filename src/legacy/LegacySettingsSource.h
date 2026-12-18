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

#ifndef MM_LEGACYSETTINGSSOURCE_H
#define MM_LEGACYSETTINGSSOURCE_H

#include <QString>

/**
 * @struct LegacySettingsSource
 * @brief Where an old BeeBEEP 5.x kept its settings, as LegacyInstallationImporter::findSettings() found them: its `beebeep.ini`, or the system's own store (the registry on Windows).
 */
struct LegacySettingsSource
{
  QString settingsFilePath;   ///< The `beebeep.ini`; for the system store, its path as QSettings names it. Empty when nothing was found.
  QString dataFolderPath;     ///< The folder of its other files (`beebeep.dat`, `beehosts.ini`): the ini's own, or for the system store the one found to hold them.
  QString rcFilePath;         ///< The old `beebeep.rc` whose values come before the user's; empty when there is none.
  bool inSystemStore = false; ///< The settings are this user's own in the system store, whatever folder was searched.

  /** @return True when an old client's settings were found. */
  [[nodiscard]] inline bool isFound() const noexcept { return !settingsFilePath.isEmpty(); }
};

#endif // MM_LEGACYSETTINGSSOURCE_H
