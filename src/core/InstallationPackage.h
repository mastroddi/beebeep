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

#ifndef MM_INSTALLATIONPACKAGE_H
#define MM_INSTALLATIONPACKAGE_H

#include <QString>

/**
 * @namespace InstallationPackage
 * @brief How this copy of BeeBEEP was installed: "setup", "msi", "portable", "appimage", "deb", "tar", "dmg", "store", "apk", or "other".
 *
 * Told to the site by the update check and written in the support file and
 * the log's run header, so a reader knows at once a copied folder from an
 * installation. **Never a guess**: each kind is read from the place its
 * installer leaves a mark, and a doubt is "other".
 *
 * - Windows: "msi" when Windows Installer holds BeeBEEP's MSI installed in
 *   the executable's folder; "setup" when the setup's uninstall entry names
 *   it; else "portable" outside Program Files -- the zip on a read-only share
 *   too, since the package is the zip whatever data folder it uses.
 * - Linux: "appimage" when the AppImage runtime set APPIMAGE; "deb" in the
 *   package's own folder, /usr/lib/beebeep; else "tar", the unpacked folder.
 * - macOS "dmg", iOS "store"; Android "store" when Google Play installed it,
 *   "apk" when a file did (the site's download, or adb).
 *
 * The pure deciders below take what the platform said, so a test poses as
 * any installation; detect() asks the platform it was built for.
 */
namespace InstallationPackage
{

/** @brief This copy's package kind, asked of its platform. Requires a live QCoreApplication. */
[[nodiscard]] QString detect();

/**
 * @brief The Windows kind from what the system holds.
 * @param executable_folder The folder of beebeep.exe.
 * @param setup_folder The setup's uninstall entry's InstallLocation; empty for none.
 * @param msi_folder The MSI product's install location; empty for none.
 * @param under_program_files Whether executable_folder is under a Program Files folder.
 */
[[nodiscard]] QString fromWindows( const QString& executable_folder, const QString& setup_folder, const QString& msi_folder, bool under_program_files );

/** @brief The Linux kind from the APPIMAGE variable (empty for none) and the executable's folder. */
[[nodiscard]] QString fromLinux( const QString& appimage_variable, const QString& executable_folder );

/** @brief The Android kind from the package that installed BeeBEEP, empty when the system names none (adb). */
[[nodiscard]] QString fromAndroidInstaller( const QString& installer_package );

} // namespace InstallationPackage

#endif // MM_INSTALLATIONPACKAGE_H
