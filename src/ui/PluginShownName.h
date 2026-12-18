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


#ifndef MM_PLUGINSHOWNNAME_H
#define MM_PLUGINSHOWNNAME_H

#include "PluginManifest.h"

#include <QString>
#include <QVariantList>

#include <optional>

/**
 * @brief The names a plugin is shown under where they are not simply its manifest's: in a list of Mini Apps, and when the words came with a message.
 *
 * **In a list that is BeeBEEP's own, the short name** (inList()): twelve
 * rows "... for BeeBEEP" only repeat themselves. Where the game is named
 * alone -- a window's title, a notice, an invitation, its own card -- the
 * full name stays.
 *
 * **With a message** (mode()), an invitation or a missed attempt:
 * The sender writes its own mode name into what it sends, in its own
 * language: a call from an English BeeBEEP would read "Voice call" in a
 * German one. **For BeeBEEP's own plugins** (`net.beebeep.`), which this
 * installation has with the same modes and its own translations, the name
 * shown is this side's; any other plugin, or a mode this side does not
 * have, keeps the sender's words. **Deliberately never a third party's local
 * name**: a plugin outside the reserved prefix may be another author's
 * under the same id on the other side.
 */
namespace PluginShownName
{

/**
 * @brief The mode's name to show: this side's own for BeeBEEP's own plugins it has, else the sender's mode name, else the sender's plugin name.
 * @param local This installation's manifest of plugin_id, when it has the plugin.
 * @param plugin_id The plugin's id, as it came.
 * @param mode_id The mode's id, as it came.
 * @param sent_mode_name The mode's name as the sender wrote it.
 * @param sent_plugin_name The plugin's name as the sender wrote it, for a mode with no name.
 */
[[nodiscard]] QString mode( const std::optional<PluginManifest>& local, const QString& plugin_id, const QString& mode_id, const QString& sent_mode_name,
                            const QString& sent_plugin_name );

/**
 * @brief The name in BeeBEEP's own lists of Mini Apps: "Chess" for "Chess for BeeBEEP".
 *
 * Only the exact ending " for BeeBEEP" goes, the same in every language,
 * and only of BeeBEEP's own ids (`net.beebeep.`): another author's name is theirs.
 */
[[nodiscard]] QString inList( const QString& plugin_id, const QString& name );

/** @brief The plugin or catalogue maps of \p items in the order a list shows them: by the text of \p name_key, as NameCollator orders names. */
[[nodiscard]] QVariantList sortedForList( const QVariantList& items, const QString& name_key );

} // namespace PluginShownName

#endif // MM_PLUGINSHOWNNAME_H
