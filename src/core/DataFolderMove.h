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

#ifndef MM_DATAFOLDERMOVE_H
#define MM_DATAFOLDERMOVE_H

#include <QString>

#include <functional>

/**
 * @class DataFolderMove
 * @brief Moves a default data folder from where an earlier build kept it to where this one keeps it, once, at start.
 *
 * Decides which folder this run uses, before anything in either is opened:
 * neither exists -> the new one is created; only the new one -> nothing to
 * do; only the previous one -> it is renamed into place; both -> the new
 * one is used and the previous one left alone, reported as a warning.
 *
 * **Deliberately never loses the previous folder's data**: a rename is the
 * move (one atomic step on one volume). When the rename fails, the tree is
 * copied beside the new path, compared byte by byte with its source, and
 * only then put in place and the source removed; a copy or a comparison
 * that fails removes the copy and this run uses the previous folder,
 * untouched, to try again at the next start. A symbolic link inside the
 * tree fails the copy: a data folder holds none, and following one could
 * copy what is not ours.
 *
 * **Deliberately no move while the previous folder is in use**: another
 * process of an earlier build still has its database open, and this run
 * uses the previous folder too, where the single-instance guard then meets
 * that process as it always does.
 *
 * **Deliberately owner-only once moved**: the folder and everything in it
 * lose the group's and the others' bits, whatever the earlier build left
 * (PrivateFolder::makeTree()).
 *
 * **An empty new folder counts as absent**: it is removed and the move
 * goes on, so a folder something created early can never hide the user's
 * data behind the "both present" case.
 */
class DataFolderMove
{
public:
  /** @brief What run() found and did. */
  enum class Outcome
  {
    NotRun,
    Created,       ///< Neither existed: the new folder was created.
    AlreadyMoved,  ///< Only the new folder existed.
    Renamed,       ///< Only the previous one existed: renamed into place.
    Copied,        ///< The rename failed: copied, compared, put in place.
    BothPresent,   ///< Both existed: the new one is used, the previous one left alone.
    InUse,         ///< The previous folder is in use: this run uses it, unmoved.
    CopyFailed,    ///< The rename and the copy failed: this run uses the previous folder, unmoved.
    NotCreatable   ///< Neither existed and the new folder could not be created.
  };

  /** @brief Answers whether a running process owns the folder. */
  using InUseProbe = std::function<bool( const QString& folder_path )>;
  /** @brief Renames a folder or a file; true on success. */
  using RenameFunction = std::function<bool( const QString& from, const QString& to )>;
  /** @brief Copies one file to a path that does not exist yet; true on success. */
  using CopyFileFunction = std::function<bool( const QString& from, const QString& to )>;

  /**
   * @brief Prepares the move; nothing is touched before run().
   * @param previous_folder Where an earlier build kept the data.
   * @param folder Where this build keeps it.
   * @param in_use The probe for a process still owning previous_folder.
   * @param rename Overridable for tests; QDir::rename() by default.
   * @param copy_file Overridable for tests; QFile::copy() by default.
   */
  DataFolderMove( const QString& previous_folder, const QString& folder, InUseProbe in_use, RenameFunction rename = RenameFunction(),
                  CopyFileFunction copy_file = CopyFileFunction() );
  DataFolderMove( const DataFolderMove& ) = delete;
  DataFolderMove& operator=( const DataFolderMove& ) = delete;
  DataFolderMove( DataFolderMove&& ) = delete;
  DataFolderMove& operator=( DataFolderMove&& ) = delete;

  /** @brief Decides and moves; called once. */
  void run();

  /** @brief What run() found and did. */
  [[nodiscard]] Outcome outcome() const noexcept { return m_outcome; }
  /** @brief The folder this run uses: the new one, or the previous one when it could not move; empty for NotCreatable. */
  [[nodiscard]] QString folder() const { return m_usedFolder; }
  /** @brief Whether the outcome is worth a warning in the log rather than a debug line. */
  [[nodiscard]] bool isWarning() const noexcept;
  /** @brief One English line for the log: the outcome, both paths and what failed. */
  [[nodiscard]] QString report() const;

private:
  void move();
  void makeOwnerOnly();
  [[nodiscard]] bool copyTree( const QString& from, const QString& to );
  [[nodiscard]] bool sameTree( const QString& from, const QString& to );
  [[nodiscard]] static bool sameFile( const QString& first_path, const QString& second_path );
  void removeEmptyParent() const;

  QString m_previousFolder;
  QString m_folder;
  InUseProbe m_inUse;
  RenameFunction m_rename;
  CopyFileFunction m_copyFile;
  Outcome m_outcome = Outcome::NotRun;
  QString m_usedFolder;
  QString m_detail;
};

#endif // MM_DATAFOLDERMOVE_H
