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

#ifndef MM_ARGON2IDFAILURE_H
#define MM_ARGON2IDFAILURE_H

#include <QtGlobal>

namespace Argon2id
{

/**
 * @brief Why Argon2id::derive() gave no key: the one cause a caller acts on apart.
 *
 * **Out of memory is the one that passes**: a derivation needs its memory
 * whole (64 MiB for the network password) and gets it again a moment
 * later, so a caller tries again; anything else -- refused parameters, the
 * library's own error -- comes back the same, and is said, not retried.
 * Never stored nor sent: the numbers are for a log line.
 */
enum class Failure : quint8
{
  None = 0,        /**< Derived. */
  OutOfMemory = 1, /**< The library could not allocate the memory it walks. */
  Other = 2        /**< Refused parameters or any other error of the library. */
};

} // namespace Argon2id

#endif // MM_ARGON2IDFAILURE_H
