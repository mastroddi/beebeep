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

#ifndef MM_SEARCHDISTANCE_H
#define MM_SEARCHDISTANCE_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @enum SearchDistance
 * @brief How far "Search again" looks by unicast beyond the broadcast: our own block of addresses, or more blocks around it.
 *
 * Near is our own /24 (or our prefix when narrower), as every search did
 * before; Medium and Far add the nearest /24s around it, as many as
 * `[Scaling]` says, and may cross our own prefix into the neighbouring
 * networks unless the administrator forbids it
 * (SmartUnicastAnnounce::searchBlocks(), HostsPolicy::searchBeyondOwnNetwork).
 * Explicit numeric values since this is persisted (`[Network]
 * SearchDistance`) and read from the console.
 */
enum class SearchDistance : quint8
{
  Near = 0,
  Medium = 1,
  Far = 2,
  NumSearchDistances
};

Q_DECLARE_METATYPE( SearchDistance )

#endif // MM_SEARCHDISTANCE_H
