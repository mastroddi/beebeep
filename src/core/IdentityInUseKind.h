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


#ifndef MM_IDENTITYINUSEKIND_H
#define MM_IDENTITYINUSEKIND_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @brief How another installation presenting this one's identity was told from a self-connection.
 *
 * Our uuid under **another key** is another installation that carries it
 * (OtherKey); our uuid under **our own key** but another process's run id
 * is a copy of this installation running elsewhere -- a restored backup, a
 * copied folder, a cloned machine (OtherRun). The window says each its own
 * way. **Never on the wire**: explicit values only so a log or a stored
 * word never shifts.
 */
enum class IdentityInUseKind : quint8
{
  OtherKey = 0, /**< Our uuid, another static key. */
  OtherRun = 1  /**< Our uuid and key, another process's run id: a copy of this installation. */
};

Q_DECLARE_METATYPE( IdentityInUseKind )

#endif // MM_IDENTITYINUSEKIND_H
