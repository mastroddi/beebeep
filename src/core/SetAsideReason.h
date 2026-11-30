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


#ifndef MM_SETASIDEREASON_H
#define MM_SETASIDEREASON_H

/**
 * @brief Why a group of files was set aside -- SetAside::move().
 *
 * On disk the reason is a word in the entry's folder name, never this
 * number (SetAside::reasonWord()). Append-only, explicit values, a trailing
 * sentinel to range-check.
 */
enum class SetAsideReason
{
  NewKeys = 0,           ///< "Start with new keys": the secrets and the databases they sealed
  StartFresh = 1,        ///< "Start fresh": the databases nobody can open any more
  Restore = 2,           ///< A backup restored: the databases it replaced
  SecretsUnreadable = 3, ///< beebeep.secrets that could not be read with the master secret found
  NumSetAsideReasons
};

#endif // MM_SETASIDEREASON_H
