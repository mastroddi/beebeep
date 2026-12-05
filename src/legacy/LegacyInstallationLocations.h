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

#ifndef MM_LEGACYINSTALLATIONLOCATIONS_H
#define MM_LEGACYINSTALLATIONLOCATIONS_H

#include <QString>
#include <QStringList>

/**
 * @struct LegacyInstallationLocations
 * @brief Where LegacyInstallationImporter looks for an old BeeBEEP 5.x installation; LegacyInstallationImporter::defaultLocations() fills it for this machine, tests fill it by hand.
 */
struct LegacyInstallationLocations
{
  QString applicationDir;     ///< The folder of the running (new) executable: an old installation overwritten in place left its files there.
  QString standardDataFolder; ///< QStandardPaths::AppDataLocation for MarcoMastroddiSW/BeeBEEP, the old client's default data folder.
  QString documentsFolder;    ///< QStandardPaths::DocumentsLocation, for the old `SaveDataInDocumentsFolder` rule.
  QStringList installDirs;    ///< Where an old client is usually installed, each searched for a `beebeep.rc`.
  QString accountName;        ///< The OS account name, for the old `AddAccountNameToDataFolder` rule.
  QString downloadsFolder;    ///< QStandardPaths::DownloadLocation: an old download folder equal to it is nothing to import (downloadFolderToImport()).
  bool rcPathsTrusted = true; ///< False for a folder handed over (LegacyInstallationImporter::locationsForFolder()): its `beebeep.rc` names no folder elsewhere.
};

#endif // MM_LEGACYINSTALLATIONLOCATIONS_H
