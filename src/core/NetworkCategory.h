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
 * @brief The operating system's own word for a network it joined: private (an office, home) or public (a café).
 *
 * Only Windows has one (its Network List Manager), and only its firewall's
 * profiles follow it: BeeBEEP itself decides nothing by a network's
 * category. **Deliberately the Windows words**, not trusted/untrusted:
 * "trusted" is kept for identity verification, so one word never means two
 * things. `Unclassified` where the system says nothing.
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
