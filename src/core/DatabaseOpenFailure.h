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

#ifndef MM_DATABASEOPENFAILURE_H
#define MM_DATABASEOPENFAILURE_H

#include <QtGlobal>

/**
 * @brief Why the main database did not open: one family of states, each with its own screen.
 *
 * **Deliberately no fresh start but for WrongPassword**: a file written by a
 * newer BeeBEEP, or one this system cannot open right now, may be perfectly
 * good, and starting over would set it aside for nothing.
 *
 * Explicit values, append-only: the console reports the number.
 */
enum class DatabaseOpenFailure : quint8
{
  None = 0,          ///< Opened, or never tried (the password could not be kept or read: its own banner).
  WrongPassword = 1, ///< The canary is of this build's format and does not open under the password.
  NewerBuild = 2,    ///< A later BeeBEEP wrote it: its minimum reader is above this build, or its canary's format is one this build does not know.
  CannotOpen = 3,    ///< Anything else: the file or its folder cannot be opened, read or written here.
  KeyMissing = 4,    ///< beebeep.secrets does not open with this computer's key (another computer's, or the keyring lost it): the person answers before anything is set aside.
  RestorePending = 5, ///< A backup waits for its password to be restored over this folder: nothing of the folder is opened, nothing reaches the network.
  NumDatabaseOpenFailures
};

#endif // MM_DATABASEOPENFAILURE_H
