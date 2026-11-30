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

#include <optional>

/**
 * @brief The name a plugin's mode is shown under when the words came with a message: an invitation, a missed attempt.
 *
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

} // namespace PluginShownName

#endif // MM_PLUGINSHOWNNAME_H
