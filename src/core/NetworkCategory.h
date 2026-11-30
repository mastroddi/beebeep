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

#ifndef MM_NETWORKCATEGORY_H
#define MM_NETWORKCATEGORY_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @enum NetworkCategory
 * @brief Whether a network the local user joins is private (an office, home) or public (a café).
 *
 * **Deliberately the Windows words**, not trusted/untrusted: "trusted" is
 * kept for identity verification, so one word never means two things.
 * **Deliberately a separate `Unclassified`**: nobody answered yet, which
 * the UI asks about; it counts as public everywhere a permission is
 * decided. Explicit numeric values since this is persisted.
 */
enum class NetworkCategory : quint8
{
  Unclassified = 0,
  Public = 1,
  Private = 2,
  NumNetworkCategories
};

Q_DECLARE_METATYPE( NetworkCategory )

#endif // MM_NETWORKCATEGORY_H
