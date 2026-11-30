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



#ifndef MM_CONSOLEFILEROOT_H
#define MM_CONSOLEFILEROOT_H

#include "ConsoleFileRootRefusal.h"

#include <QString>
#include <QStringList>

/**
 * @class ConsoleFileRoot
 * @brief The console's file root (`--console-file-root`): the one folder a connection below `admin` may name a file in.
 *
 * Canonical once, at start: fromFolder() refuses a relative path, a missing
 * one and a file, and keeps the folder with every link resolved. The
 * guard then asks resolve() for each path argument, and hands the handler
 * the path resolve() returned -- **the handler opens exactly what was
 * checked**, never the text the caller wrote.
 *
 * **On Windows the system says where a path leads**, never a rebuilt
 * spelling: the object is opened and GetFinalPathNameByHandleW() names it.
 * Rebuilding the path link by link misses a junction (Qt follows symbolic
 * links only), and a junction reaches the same folder by its short 8.3
 * name, a `\\?\` prefix, a trailing dot, or from under a `subst` drive. A
 * file is opened by QFile itself, so the name checked is the name of the
 * object QFile reads: Qt keeps spellings Win32 would rewrite (a trailing
 * space). Elsewhere QFileInfo::canonicalFilePath(), which is realpath().
 *
 * **Nothing is opened before the path is lexically inside**: a network
 * or device spelling (`\\host\share`, `//host`, `\\?\`, `\\.\`) is
 * refused as written, and the cleaned absolute path must lie below the
 * root before resolve() opens anything -- on Windows the open alone of
 * `\\host\share\x` sends the user's sign-in to host. Below the root
 * means below its canonical spelling or the one the operator gave (a
 * `subst` drive, a folder under a link: macOS's `/var`). The open still
 * decides: a link inside that leads out is refused after it. A spelling
 * neither of the two starts (an 8.3 short name of a folder above the
 * file) is refused too much; never admitted.
 *
 * **Deliberately one answer for "outside" and "missing"**: resolve()
 * returns an empty string for both, so a connection that may not read a
 * file cannot learn whether it exists either.
 *
 * **A file with a name outside the root is refused on Windows**: NTFS
 * lists every name a file has (its hard links), so a file inside the root
 * with any other name outside it is refused, with a reason that says so;
 * a file whose every name lies inside stays allowed. Elsewhere a hard link
 * cannot be told from the file.
 *
 * **Deliberately out of reach**: elsewhere, a hard link inside the root to
 * a file outside it; everywhere, a symlink or a hard link swapped in after
 * the check -- not only before the first open: a transfer reopens its path
 * for every chunk and on a resume, hours later if need be. Both need write
 * access to the root, which is the operator's folder: the root must be one
 * only the operator writes, for as long as a transfer from it is pending.
 */
class ConsoleFileRoot
{
public:
  ConsoleFileRoot() = default;

  /**
   * @brief The root at folder: absolute, existing, a folder that can be read; on any refusal an empty object and *error naming folder and what is wrong.
   * @param folder The folder asked for, as it was given; it must be an absolute path.
   * @param error Set, in English, to the refusal naming folder and what is wrong; left alone for a root. Must not be null.
   * @param refusal Optional: set to the kind of refusal, None for a root.
   */
  [[nodiscard]] static ConsoleFileRoot fromFolder( const QString& folder, QString* error, ConsoleFileRootRefusal* refusal = nullptr );

  /** @brief True when there is no root: no `--console-file-root`, or a refused one. */
  [[nodiscard]] bool isEmpty() const noexcept { return m_folder.isEmpty(); }

  /** @brief The root, canonical and absolute. */
  [[nodiscard]] QString folder() const { return m_folder; }

  /**
   * @brief path made canonical, a relative one resolved from the root; an empty string when it is not a regular file inside the root.
   * @param path A console command's file argument, untrusted: absolute, or relative to the root.
   *
   * A regular file only: not a folder (the root included), a FIFO or a
   * device, which would block the thread that opens it -- every path a
   * console command takes names a file it reads.
   * Inside means below the root: `/data/bot` does not admit
   * `/data/bot2`. **Case-insensitive on Windows**, where two spellings of a
   * drive letter name the same folder; elsewhere exact, so a
   * case-insensitive macOS volume can only refuse too much, never admit.
   * @param refusal Optional, in English: when given, set to why a file inside the root is refused
   * when that reason may be told (it has another name outside the root);
   * left empty for a path outside or missing -- the one answer for both.
   */
  [[nodiscard]] QString resolve( const QString& path, QString* refusal = nullptr ) const;

  /**
   * @brief True when path, made canonical, is the root itself or lies below it.
   *
   * **A path that does not exist yet counts where it will be**: its nearest
   * existing ancestor made canonical, the missing names appended -- a data
   * folder on the start that creates it must not slip through.
   * The start's own question, not a connection's: is the data folder, or a
   * secret file the node was started with, reachable through the root?
   * resolve()'s prefix and case rules, without its regular-file one.
   */
  [[nodiscard]] bool contains( const QString& path ) const;

private:
  /** @brief Where the existing file or folder at absolute_path really is, every link resolved; empty when it cannot be told. One implementation per platform. */
  [[nodiscard]] static QString realPath( const QString& absolute_path );
  /**
   * @brief realPath() of a regular file, opened as it will be read; empty for a folder, a device, a pipe, or anything that cannot be opened. One implementation per platform.
   * @param all_names Filled with every name the file has, the returned one among them, in realPath()'s
   * spelling, when it has more than one and the platform can list them (Windows); left empty otherwise.
   * A file with more names than can be listed is refused: an empty result. Null is allowed: a
   * caller that takes no names cannot judge them, so a file with several names is then refused.
   */
  [[nodiscard]] static QString realPathOfRegularFile( const QString& absolute_path, QStringList* all_names );
  /** @brief True when canonical_path is m_folder or below it: the prefix rule (`/data/bot` never admits `/data/bot2`) and the case rule both share. */
  [[nodiscard]] bool isAtOrBelow( const QString& canonical_path ) const;
  /** @brief True when path is folder or below it, by the same prefix and case rules; folder non-empty. */
  [[nodiscard]] static bool isAtOrBelow( const QString& path, const QString& folder );

  QString m_folder; /**< Canonical absolute path; empty: no root. */
  QString m_givenFolder; /**< The root as the operator wrote it, absolute and cleaned: the other spelling a path lexically inside may use (a `subst` drive, a folder under a link). */
};

#endif // MM_CONSOLEFILEROOT_H
