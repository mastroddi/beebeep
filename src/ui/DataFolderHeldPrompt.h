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


#ifndef MM_DATAFOLDERHELDPROMPT_H
#define MM_DATAFOLDERHELDPROMPT_H

#include <QObject>
#include <QString>

/**
 * @class DataFolderHeldPrompt
 * @brief The one question of a start refused because another computer holds the data folder (context property `dataFolderHeldPrompt`): quit, or open it anyway.
 *
 * Shown by main() in a window of its own, before anything of the folder is
 * written -- no log file, no marker, no settings. **Deliberately no
 * default for the take-over**: Quit is the window's default; "open
 * anyway" removes the other computer's lock, which is right only when
 * BeeBEEP is no longer open there.
 */
class DataFolderHeldPrompt : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QString host READ host CONSTANT )
  Q_PROPERTY( QString folder READ folder CONSTANT )

public:
  /**
   * @brief A prompt naming host, the computer the lock names, and the data folder it holds.
   * @param host The computer whose lock holds the data folder, as the lock names it.
   * @param folder The data folder, shown with the system's separators.
   * @param parent Optional QObject parent.
   */
  explicit DataFolderHeldPrompt( const QString& host, const QString& folder, QObject* parent = nullptr );

  /** @brief The computer whose lock holds the data folder. */
  [[nodiscard]] QString host() const { return m_host; }
  /** @brief The data folder the lock is in, with the system's separators. */
  [[nodiscard]] QString folder() const { return m_folder; }

  /** @brief The person's answer that BeeBEEP is not open on host any more: openAnywayRequested(). */
  Q_INVOKABLE void openAnyway();
  /** @brief Leaves everything as it is: quitRequested(). */
  Q_INVOKABLE void quit();

signals:
  /** @brief Start again with --take-over-data-folder. */
  void openAnywayRequested();
  /** @brief End this start, nothing changed. */
  void quitRequested();

private:
  QString m_host;
  QString m_folder;
};

#endif // MM_DATAFOLDERHELDPROMPT_H
