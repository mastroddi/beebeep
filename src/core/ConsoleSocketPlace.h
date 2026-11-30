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

#ifndef MM_CONSOLESOCKETPLACE_H
#define MM_CONSOLESOCKETPLACE_H

#include <QString>

#include <functional>
#include <memory>

class FirstPipeInstance;
class QLockFile;

/**
 * @class ConsoleSocketPlace
 * @brief Where the console's socket goes, and the right to use that place: a plain `--console-name` in our private runtime folder, an absolute path checked, a lock beside it.
 *
 * take() turns the flag's value into the path ConsoleServer listens on,
 * and refuses -- one text naming the folder, the rule and what to do
 * instead -- whatever would let another user connect, replace the socket
 * or take its name while BeeBEEP is down:
 *
 * - **a plain name** (no separator) goes to `<runtime>/beebeep/<name>`
 *   (LocalSocketPath::runtimeFolder()); `beebeep/` is created 0700 and
 *   must be ours and 0700. **Deliberately a subfolder of ours**, never the
 *   runtime folder itself: `--console-name=bus` would meet the D-Bus
 *   socket there, and a stale file is removed only among our own files.
 *   No runtime folder, or a path over LocalSocketPath::c_maxPathBytes: refused,
 *   never a fallback to `/tmp`;
 * - **an absolute path** is taken as given, its folder checked by
 *   folderError(): every folder on the real chain ours or root's; none
 *   writable by others -- sticky or not for the socket's own folder, an
 *   ancestor only with the sticky bit; the first folder that is ours and
 *   closed to everyone else (mode & 077 == 0) ends the walk, since nothing
 *   below it can be reached by another user; **where the socket's own
 *   permissions are not honoured (macOS) such a folder is required**;
 * - **the lock**: a QLockFile at `<path>.lock` (a named pipe's: in the
 *   user's temp folder), with no stale time -- a lock whose process is
 *   gone, or whose pid now names a program of another name, is taken
 *   over (QLockFile's own rule); a live one is a second start on the same
 *   name, refused on every platform (Windows lets two servers share a
 *   pipe name). With the lock held, a socket file left at the path is
 *   stale by construction and removed -- only a socket, only ours.
 *
 * Held for as long as the server listens; the destructor releases the lock.
 * A named pipe also has its name taken for good here, by a FirstPipeInstance
 * that take() creates and releaseFirstInstance() lets go, so that no other
 * account's pipe of that name can stand behind ours.
 */
class ConsoleSocketPlace
{
public:
  /** @brief A folder's owner and mode bits (`st_uid`, `st_mode & 07777`); false when path is not an existing folder. The test seam. */
  using FolderStat = std::function<bool( const QString& path, uint* owner, uint* mode )>;

  /** @brief The real place: the system's stat, this process's user, the platform's rule on socket permissions, Qt's runtime folder. */
  ConsoleSocketPlace();

  /**
   * @brief A place for a test: stat, user_id and runtime_folder given.
   * @param stat Stands for the system's stat of a folder.
   * @param user_id The user the process runs as: the owner a folder on the chain must have (root also passes).
   * @param folder_is_only_protection True where a socket's own permissions are not honoured (macOS): a folder closed to others is required on the chain.
   * @param runtime_folder The per-user runtime folder a plain socket name is placed under; empty for none, which refuses a plain name.
   */
  ConsoleSocketPlace( FolderStat stat, uint user_id, bool folder_is_only_protection, const QString& runtime_folder );

  /** @brief The system's stat of a folder (`stat()` on Unix; on Windows, where a pipe has no folder, always false). */
  [[nodiscard]] static FolderStat systemFolderStat();

  /** @brief This process's effective user id on Unix; 0 on Windows. */
  [[nodiscard]] static uint currentUserId() noexcept;

  ~ConsoleSocketPlace();
  ConsoleSocketPlace( const ConsoleSocketPlace& ) = delete;
  ConsoleSocketPlace& operator=( const ConsoleSocketPlace& ) = delete;
  ConsoleSocketPlace( ConsoleSocketPlace&& ) = delete;
  ConsoleSocketPlace& operator=( ConsoleSocketPlace&& ) = delete;

  /**
   * @brief Resolves console_name, checks its folder, takes the lock and removes a stale socket; false with *error set on any refusal.
   * @param console_name `--console-name`'s value as written.
   * @param error Cleared on success; one text naming the folder or file, the rule and what to do instead. Must not be null.
   */
  [[nodiscard]] bool take( const QString& console_name, QString* error );

  /**
   * @brief On Windows, closes the pipe's first instance once the server has its own; nothing elsewhere.
   *
   * Between take() and this call a client reads "busy": whatever can run
   * before take() runs before it.
   */
  void releaseFirstInstance() noexcept;

  /** @brief What ConsoleServer::listen() gets once take() succeeded: the socket's full path, or the pipe's name on Windows. */
  [[nodiscard]] QString path() const { return m_path; }

  /** @brief The lock file held while the server listens: beside the socket, or in the temporary folder on Windows; empty when no lock is held. */
  [[nodiscard]] QString lockPath() const { return mp_lock ? m_lockPath : QString(); }

  /**
   * @brief Why canonical_folder may not hold the console's socket; empty when it may.
   *
   * The walk of the class comment, from `/` down to canonical_folder
   * (symlinks already resolved by the caller).
   */
  [[nodiscard]] QString folderError( const QString& canonical_folder ) const;

private:
  /** @brief The path for a plain name, `beebeep/` created or checked; empty with *error set on a refusal. */
  [[nodiscard]] QString plainNamePath( const QString& name, QString* error ) const;

  /** @brief Takes the lock at lock_path for socket_path; false with *error set when it is held or cannot be written. */
  [[nodiscard]] bool lock( const QString& lock_path, const QString& socket_path, QString* error );

  FolderStat m_stat;
  uint m_userId = 0;
  bool m_folderIsOnlyProtection = false;
  QString m_runtimeFolder;
  QString m_path;                        /**< Set by take() once every check passed. */
  QString m_lockPath;                    /**< mp_lock's file, set when it is taken. */
  std::unique_ptr<QLockFile> mp_lock;    /**< Held while the server listens. */
#if defined( Q_OS_WIN )
  std::unique_ptr<FirstPipeInstance> mp_firstInstance;   /**< From take() to releaseFirstInstance(). */
#endif
};

#endif // MM_CONSOLESOCKETPLACE_H
