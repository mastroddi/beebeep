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

#ifndef MM_PLUGINCOPYFOLDER_H
#define MM_PLUGINCOPYFOLDER_H

#include <QString>

#include <memory>

class QLockFile;

/**
 * @class PluginCopyFolder
 * @brief The folder this process loads its verified plugin libraries from, and the cleaning up of the ones earlier runs left.
 *
 * A folder readable by this user alone, `beebeep-plugins-<uuid>` under
 * parent, with a `.lock` beside it held for as long as this object lives.
 *
 * **Its removal at exit cannot be the whole story**: QPluginLoader never
 * unloads a library (its default PreventUnloadHint), so on Windows a
 * loaded copy stays mapped until the process ends and cannot be deleted
 * from inside it; and a crash leaves the folder on every platform. So each
 * new folder first sweeps the ones nobody holds any more.
 *
 * **The lock comes before the folder, deliberately**: a sweep takes a
 * folder whose lock it can take, so a folder in use must never exist
 * without one, not even for the instant between the two -- that instant is
 * another BeeBEEP's plugins being loaded. QLockFile's own rule decides what
 * is held: a live process's lock is refused, a gone process's taken over
 * (no stale time, as nothing here is ever left to expire).
 */
class PluginCopyFolder
{
public:
  /** @brief Sweeps parent, then takes a folder of its own there; path() is empty when that failed. */
  explicit PluginCopyFolder( const QString& parent_folder );
  ~PluginCopyFolder();
  PluginCopyFolder( const PluginCopyFolder& ) = delete;
  PluginCopyFolder& operator=( const PluginCopyFolder& ) = delete;
  PluginCopyFolder( PluginCopyFolder&& ) = delete;
  PluginCopyFolder& operator=( PluginCopyFolder&& ) = delete;

  /** @brief The folder; empty when it could not be made. */
  [[nodiscard]] const QString& path() const noexcept { return m_path; }

  /**
   * @brief Removes every folder of ours in parent_folder that no running process holds; a folder of another name is never looked at.
   * @return How many went: a folder whose removal failed stays for the next sweep, and does not count.
   */
  static int sweep( const QString& parent_folder );

private:
  std::unique_ptr<QLockFile> mp_lock;
  QString m_path;
};

#endif // MM_PLUGINCOPYFOLDER_H
