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

#ifndef MM_TOASTSHORTCUT_H
#define MM_TOASTSHORTCUT_H

#include <QString>
#include <QStringList>

/**
 * @class ToastShortcut
 * @brief Windows only: whether the installer's Start-menu shortcut carries BeeBEEP's AppUserModelID -- what a toast needs.
 *
 * An unpackaged program's toast shows only when a Start-menu shortcut
 * carries the id it is shown under; **without one it fails silently** (no
 * error, no event, nothing on screen), and no call tells beforehand. So
 * the shortcut itself is read: the installer's, under the common Start
 * menu, named "BeeBEEP" or -- when a 5.x is kept beside it -- "BeeBEEP 6".
 * **BeeBEEP never writes one**: a portable copy has none and keeps the
 * tray's balloon.
 *
 * Each call opens its own COM apartment on the calling thread when none
 * is open (it runs before the application object exists), and closes it.
 * About two milliseconds a file.
 */
class ToastShortcut
{
public:
  ToastShortcut() = delete;

  /**
   * @brief BeeBEEP's AppUserModelID, `net.beebeep.beebeep`: the same id as its macOS, iOS and Android bundles.
   *
   * Windows files a person's notification settings for BeeBEEP under it,
   * so it never changes. Nobody sees it: a toast shows the shortcut's name.
   */
  [[nodiscard]] static QString appUserModelId();

  /**
   * @brief Gives this process app_user_model_id, before any window exists, so its windows group with the shortcut.
   *
   * **Only when a shortcut carries it**: without one, Windows writes the
   * raw id as the header of the tray's balloon instead of BeeBEEP's name.
   */
  static bool setProcessAppUserModelId( const QString& app_user_model_id );

  /** @brief The installer's shortcuts: `{commonprograms}\BeeBEEP.lnk` and `BeeBEEP 6.lnk`. */
  [[nodiscard]] static QStringList installerShortcutPaths();

  /** @brief The AppUserModelID the shortcut at shortcut_path carries; empty when none, or no such file. */
  [[nodiscard]] static QString appUserModelIdOf( const QString& shortcut_path );

  /** @brief True when one of shortcut_paths carries app_user_model_id (case ignored, as Windows does). */
  [[nodiscard]] static bool anyCarries( const QStringList& shortcut_paths, const QString& app_user_model_id );

  /** @brief The toast activator class the shortcut at shortcut_path names, braced and in upper case; empty when none. */
  [[nodiscard]] static QString toastActivatorClsidOf( const QString& shortcut_path );

  /** @brief True when one of shortcut_paths names the toast activator class clsid (braced text, case ignored). */
  [[nodiscard]] static bool anyNamesActivator( const QStringList& shortcut_paths, const QString& clsid );
};

#endif // MM_TOASTSHORTCUT_H
