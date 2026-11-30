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

#ifndef MM_HTTPSADDRESS_H
#define MM_HTTPSADDRESS_H

#include <QString>

/**
 * @namespace HttpsAddress
 * @brief Whether a web address someone else wrote may be offered for opening: https, a host, a sane size.
 *
 * For an app's homepage and its author's page, and for the store address a
 * peer's invitation carries: one rule. **Deliberately https alone**: an
 * address a click hands the system may otherwise be file:, a share, or a
 * scheme that starts a program.
 */
namespace HttpsAddress
{

/** @brief The longest address taken. */
inline constexpr int c_maxChars = 512;

/** @brief True when text is an https address with a host, of at most c_maxChars characters, valid in QUrl's strict mode. */
[[nodiscard]] bool isValid( const QString& text );

} // namespace HttpsAddress

#endif // MM_HTTPSADDRESS_H
