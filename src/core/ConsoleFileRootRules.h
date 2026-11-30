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

#ifndef MM_CONSOLEFILEROOTRULES_H
#define MM_CONSOLEFILEROOTRULES_H

#include "ConsoleFileRootRefusal.h"

#include <QList>
#include <QString>

#include <utility>

class ConsoleFileRoot;

/**
 * @class ConsoleFileRootRules
 * @brief What a file root may not reach on this node: its data folder, and the secret files it was started with.
 *
 * **One place for both doors**: `--console-file-root` at start and the
 * Console page's folder are refused by the same rules, or a folder refused
 * on one would be accepted on the other.
 */
class ConsoleFileRootRules
{
public:
  ConsoleFileRootRules() = default;

  /**
   * @param data_folder The node's data folder; it may not exist yet.
   * @param secret_files Each secret file's path, empty for one this start does not have, and what to call it in the refusal.
   */
  ConsoleFileRootRules( const QString& data_folder, const QList<std::pair<QString, QString>>& secret_files );

  /**
   * @brief What makes file_root unsafe here; ConsoleFileRootRefusal::None when nothing does.
   * @param file_root The root to check, as ConsoleFileRoot::fromFolder() accepted it.
   * @param error Optional, in English: set to the refusal naming the folder and what it holds; left alone on None.
   */
  [[nodiscard]] ConsoleFileRootRefusal refusalOf( const ConsoleFileRoot& file_root, QString* error = nullptr ) const;

private:
  QString m_dataFolder;
  QList<std::pair<QString, QString>> m_secretFiles;
};

#endif // MM_CONSOLEFILEROOTRULES_H
