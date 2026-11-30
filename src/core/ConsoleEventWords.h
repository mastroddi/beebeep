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


#ifndef MM_CONSOLEEVENTWORDS_H
#define MM_CONSOLEEVENTWORDS_H

#include "ConsoleEvent.h"
#include "ConsoleScope.h"

#include <QString>

/**
 * @namespace ConsoleEventWords
 * @brief Each ConsoleEvent's wire name and the scope that hears it: broadcastEvent(), `subscribe events=[...]` and `help` all read them from here.
 *
 * Every event is `read`'s but the two live-channel probe reports, which
 * the echo test plugin's harness alone asks for (`debug`).
 */
namespace ConsoleEventWords
{

/** @brief The event's wire name, e.g. "chatMessageAdded"; empty for NumConsoleEvents. */
[[nodiscard]] QString eventWord( ConsoleEvent event );

/** @brief The scope a connection needs to hear event. */
[[nodiscard]] ConsoleScope eventScope( ConsoleEvent event ) noexcept;

/** @brief The event a wire name names, exactly (case-sensitive); false when it names none. */
[[nodiscard]] bool eventFromWord( const QString& word, ConsoleEvent* event );

} // namespace ConsoleEventWords

#endif // MM_CONSOLEEVENTWORDS_H
