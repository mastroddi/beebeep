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

#ifndef MM_NAMECOLLATOR_H
#define MM_NAMECOLLATOR_H

#include <QCollator>
#include <QLocale>

/**
 * @namespace NameCollator
 * @brief The one way BeeBEEP orders names for a person: in the system's language, case ignored, numbers by value ("room 9" before "Room 10").
 *
 * PresetMessageList's sort by name and PrefixFilterProxyModel's sorted
 * lists ask it, so the two never disagree on what comes first.
 *
 * **Deliberately English under the C locale**: a system with no
 * language set (a minimal Linux, a container, a service started with
 * `LANG` unset) gives QLocale::system() the C locale, and Qt's collator
 * there is a plain code-point compare that ignores both the numeric mode
 * and the case: "Room 10" before "room 9", every capital before every
 * small letter. English is the language BeeBEEP's own words are written
 * in, so it is the least surprising order for such a system.
 */
namespace NameCollator
{

/**
 * @brief A collator for names in locale's language -- case ignored, numbers by value.
 * @param locale The language to order by; the C locale orders as English.
 * @return The collator, ready to compare.
 */
[[nodiscard]] QCollator create( const QLocale& locale = QLocale() );

} // namespace NameCollator

#endif // MM_NAMECOLLATOR_H
