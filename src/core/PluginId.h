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


#ifndef MM_PLUGINID_H
#define MM_PLUGINID_H

#include <QString>

/**
 * @namespace PluginId
 * @brief The one rule for a plugin's id, whatever its form (a library, an external app, a bundle), and BeeBEEP's reserved prefix.
 *
 * A reverse domain: lower-case components separated by dots, **at least
 * three** (`net.beebeep.bee2048`), each from a letter, of `[a-z0-9_-]`, at
 * most 63 characters (a DNS label), at most 128 in all, and a first
 * component that is no Windows device name (`con`, `aux`, `com1`): the id
 * is a folder's name, and Windows reads "con.example.app" as its console.
 * Who owns a domain owns its prefix, so two authors never need a registry to stay apart; a
 * hyphen is allowed, so a domain maps as it is (`com.example-site.cards`).
 * The id is a folder's name, a settings key and a word on the wire, never
 * shown to a person.
 *
 * **`net.beebeep.` is reserved** for BeeBEEP's own plugins: one claiming it
 * loads only signed with BeeBEEP's key or from inside the app (a static
 * plugin, the app's resources), never as an unsigned folder that
 * `[Plugins] AllowUnsigned` would let in.
 */
namespace PluginId
{

/** @brief The prefix only BeeBEEP's own plugins may carry. */
inline constexpr char c_reservedPrefix[] = "net.beebeep.";
/** @brief At least this many components. */
inline constexpr int c_minComponents = 3;
/** @brief At most this many characters in one component: a DNS label. */
inline constexpr int c_maxComponentChars = 63;
/** @brief At most this many characters in all. */
inline constexpr int c_maxChars = 128;

/** @brief True when id follows the rule: three or more dotted components, each from a letter, of `[a-z0-9_-]`, at most 63, at most 128 in all, the first no Windows device name. */
[[nodiscard]] bool isValid( const QString& id );

/** @brief True when id starts with c_reservedPrefix. */
[[nodiscard]] bool isReserved( const QString& id );

/** @brief The id's last component (`bee2048` for `net.beebeep.bee2048`); the id itself when it has no dot. */
[[nodiscard]] QString lastComponent( const QString& id );

} // namespace PluginId

#endif // MM_PLUGINID_H
