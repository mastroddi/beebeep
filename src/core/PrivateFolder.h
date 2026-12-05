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


#ifndef MM_PRIVATEFOLDER_H
#define MM_PRIVATEFOLDER_H

#include <QFileDevice>
#include <QString>

/**
 * @namespace PrivateFolder
 * @brief Makes the data folder its owner's alone: nobody else of the computer reads or writes it.
 *
 * On Linux, macOS and the phones a folder loses its group's and others'
 * bits (0700 from the usual 0755) and a file the same (0600, a program
 * 0700). On Windows a folder outside the person's profile gets an explicit,
 * protected access list -- the person, the system, the administrators --
 * inherited by everything inside; within the profile Windows already keeps
 * it private and nothing changes. A share's list is its server
 * administrator's: never written, only read, private unless it lets many
 * people (Everyone, Users, Domain Users...) read or write.
 *
 * **Deliberately read back, never trusted**: FAT, exFAT and many network
 * shares accept a change of mode and keep their own (a mount's fixed mask,
 * no access lists at all). The answer is what the folder is afterwards, so
 * a caller can say so when it cannot be made private.
 *
 * **Deliberately bits taken away, never added**: a folder or a file the
 * person closed further (read-only) stays so, and a program keeps its
 * owner's execute bit.
 *
 * **Deliberately the owner first**: a folder someone else of the computer
 * made and owns stays theirs whatever its modes say -- they can open it
 * again at any time -- so makeOwn() answers NotOurs before touching it,
 * and code is loaded from the data folder only where isOnlyOurs() holds.
 * A volume that keeps no owners (FAT, exFAT, a stick; macOS reports every
 * account as their owner) is NoModes: never private, never NotOurs, so a
 * portable copy on a stick still starts.
 *
 * One implementation file per platform (PrivateFolder_unix.cpp,
 * PrivateFolder_win.cpp), selected by CMake.
 */
namespace PrivateFolder
{

/** @brief What a folder is after makeOwn(). */
enum class Privacy : quint8
{
  Private, /**< This user's, and nobody else's: the others' bits gone, or the access list protected. */
  NoModes, /**< This user's, but its file system keeps its own modes or no owners at all: others may read it. */
  NotOurs  /**< Another account's: left as it was, nothing changed or written. */
};

/**
 * @brief Creates folder when it is missing and makes it owner-only unless it is another account's; what is inside is not walked.
 *
 * Enough for privacy at every start: nobody else can enter a folder closed
 * to them, whatever the modes of the files inside. An empty path, or a
 * folder that cannot be created, is NoModes.
 */
[[nodiscard]] Privacy makeOwn( const QString& folder );

/**
 * @brief Creates folder when it is missing and makes it owner-only; what is inside is not walked.
 *
 * Enough for privacy at every start: nobody else can enter a folder closed
 * to them, whatever the modes of the files inside.
 * @return True when folder exists and is private afterwards.
 */
[[nodiscard]] bool make( const QString& folder );

/**
 * @brief Whether path, which exists, belongs to the user running BeeBEEP; a volume with no owners counts as ours.
 *
 * Windows: the owner is this user, SYSTEM, Administrators or
 * TrustedInstaller (WindowsAccessJudge); a share counts as ours, its owner
 * being the server's own mapping.
 */
[[nodiscard]] bool isOurs( const QString& path );

/**
 * @brief Whether path, and every folder from root down to it, is this user's, writable by nobody else, on a volume that keeps owners, never a symbolic link below root.
 *
 * What code loaded from the data folder (a theme, a plugin) must be: root
 * is the data folder, path a file or folder under it. False for a path not
 * under root or missing. Windows: every entry judged on its own owner and
 * access list (WindowsAccessJudge), a reparse point below root refused,
 * and never on a share: its list names the server's accounts.
 */
[[nodiscard]] bool isOnlyOurs( const QString& path, const QString& root );

/** @brief isOnlyOurs( folder, root ), and every folder and file under folder too. */
[[nodiscard]] bool isTreeOnlyOurs( const QString& folder, const QString& root );

/**
 * @brief make() for folder, and every folder and file under it owner-only: a tree that came from elsewhere.
 *
 * A symbolic link is never followed: what it points to is not ours.
 * @return True when every entry is private afterwards.
 */
[[nodiscard]] bool makeTree( const QString& folder );

/**
 * @brief Whether folder lies on another computer's volume: a UNC path or a mapped network drive.
 *
 * Read from the volume itself (the same reading make() does), never from
 * the path's spelling alone: a drive letter may be a network drive.
 * **Windows only, deliberately**: on Linux and macOS nothing here reads a
 * filesystem's kind, and a guess would go untested -- there the answer is
 * always false.
 * @param folder An existing folder.
 */
[[nodiscard]] bool isOnRemoteVolume( const QString& folder );

/** @brief permissions without the group's and the others' bits. */
[[nodiscard]] QFileDevice::Permissions ownerOnly( QFileDevice::Permissions permissions ) noexcept;

} // namespace PrivateFolder

#endif // MM_PRIVATEFOLDER_H
