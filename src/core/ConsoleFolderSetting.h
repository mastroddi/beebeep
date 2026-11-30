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

#ifndef MM_CONSOLEFOLDERSETTING_H
#define MM_CONSOLEFOLDERSETTING_H

#include "ConsoleFileRoot.h"
#include "ConsoleFolderState.h"

#include <QList>
#include <QString>

#include <utility>

class QSettings;

/**
 * @class ConsoleFolderSetting
 * @brief The file root of the console switched on in Settings: the folder the person chose, or `--console-file-root`'s.
 *
 * **Saved, unlike the rest of that console**: a folder gives nothing by
 * itself, the switch still starts off at every start. It is a path kept on
 * disk, so forget() always removes it, whatever became of the folder.
 *
 * **The command line wins and cannot be changed from here**: choose() and
 * forget() do nothing while `--console-file-root` was given.
 *
 * **Checked again at each use**, by the rules of the command line: a folder
 * accepted last month may be gone, or hold a data folder moved into it.
 * rootForSettingsConsole() then answers no root at all, the smaller power:
 * no file can be named, and state() says why.
 *
 * Core's thread only, as its QSettings is.
 */
class ConsoleFolderSetting
{
public:
  /** @param settings Must outlive this object; its file's folder is the data folder a root may not hold. */
  explicit ConsoleFolderSetting( QSettings& settings );

  /**
   * @brief What this start was given, before the services start.
   * @param command_line_root `--console-file-root`, already checked; empty without one.
   * @param secret_files The secret files of this start, as ConsoleFileRootRules takes them.
   */
  void setStart( const ConsoleFileRoot& command_line_root, const QList<std::pair<QString, QString>>& secret_files );

  /** @brief The row as it is now: the folder is looked at again. */
  [[nodiscard]] ConsoleFolderState state() const;

  /** @brief Saves folder if it can be the root; a refused one changes nothing and is named in the state returned. */
  ConsoleFolderState choose( const QString& folder );

  /** @brief Removes the saved folder, deleting nothing on disk. */
  ConsoleFolderState forget();

  /** @brief The root a console switched on in Settings starts with; empty for none. */
  [[nodiscard]] ConsoleFileRoot rootForSettingsConsole() const;

private:
  /** @brief The root at folder, or an empty one and *refusal saying why. */
  [[nodiscard]] ConsoleFileRoot checked( const QString& folder, ConsoleFileRootRefusal* refusal ) const;

  [[nodiscard]] QString savedFolder() const;

  QSettings& m_settings;
  ConsoleFileRoot m_commandLineRoot;
  QList<std::pair<QString, QString>> m_secretFiles;
};

#endif // MM_CONSOLEFOLDERSETTING_H
