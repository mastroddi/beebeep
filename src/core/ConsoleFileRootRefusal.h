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

#ifndef MM_CONSOLEFILEROOTREFUSAL_H
#define MM_CONSOLEFILEROOTREFUSAL_H

#include <QMetaType>

/**
 * @enum ConsoleFileRootRefusal
 * @brief Why a folder cannot be the console's file root: what the Console page says in words, each in its own sentence.
 *
 * The command line says the same in English, with the path, and exits; the
 * interface translates by this value at its own edge.
 */
enum class ConsoleFileRootRefusal
{
  None,            /**< The folder can be the root. */
  NotAbsolute,     /**< Empty, or relative: nothing says from where. */
  Missing,         /**< It does not exist. */
  NotAFolder,      /**< It is a file. */
  NotReadable,     /**< It cannot be read, or where it leads cannot be told. */
  HoldsDataFolder, /**< It is BeeBEEP's data folder or one above it. */
  HoldsSecretFile  /**< It holds a secret file this start was given. */
};

Q_DECLARE_METATYPE( ConsoleFileRootRefusal )

#endif // MM_CONSOLEFILEROOTREFUSAL_H
