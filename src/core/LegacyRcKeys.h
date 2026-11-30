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

#ifndef MM_LEGACYRCKEYS_H
#define MM_LEGACYRCKEYS_H

#include "LegacyRcKey.h"
#include "RcKey.h"

#include <QStringView>

#include <span>

/**
 * @namespace LegacyRcKeys
 * @brief Every key a 5.x client read from its beebeep.rc, with its verdict: the one list the reader, the log and the doc table use.
 *
 * Read from the 5.x Settings.cpp (loadRcFile(), loadCommonSettings(),
 * createDefaultRcFile()), and held to that source and to the table of
 * the settings reference by a check outside the build.
 */
namespace LegacyRcKeys
{

/** @brief Every key, in the 5.x source's order. */
[[nodiscard]] std::span<const LegacyRcKey> all() noexcept;

/** @brief section's key, without regard to case as a 5.x client on Windows read it; nullptr when a 5.x client never read it. */
[[nodiscard]] const LegacyRcKey* find( QStringView section, QStringView key );

/** @brief The key of this version translation leads to; nullptr for Translation::None. */
[[nodiscard]] const RcKey* newKey( LegacyRcKey::Translation translation ) noexcept;

} // namespace LegacyRcKeys

#endif // MM_LEGACYRCKEYS_H
