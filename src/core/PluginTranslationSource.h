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

#ifndef MM_PLUGINTRANSLATIONSOURCE_H
#define MM_PLUGINTRANSLATIONSOURCE_H

#include <QByteArray>
#include <QString>

/**
 * @struct PluginTranslationSource
 * @brief Where one plugin's translation is: the `<name>_<language>.qm` of its folder, `<name>` the id's last component (`sample` for `net.beebeep.sample`).
 *
 * What PluginLoader::translationSources() lists before the plugins are
 * instantiated, and what PluginLoader::installTranslation() installs on
 * the application's thread. A plain data holder.
 */
struct PluginTranslationSource
{
  QString pluginId;  /**< The plugin's id: the `.qm` file's base name. */
  QString folder;    /**< The plugin's folder (its manifest's, in a macOS bundle too), or `:/plugins/<name>` for a static plugin (the id's last component). */
  /**
   * The key the `.qm` must be signed with (`<file>.qm.sig`, as the library's `.sig`) -- whenever the plugin's library
   * must be: a `.qm` can rewrite any text of the application. Empty: loaded unsigned, as its library is (a static
   * plugin's resources, inside the executable; a library under `AllowUnsigned`).
   */
  QByteArray signingPublicKey;

  [[nodiscard]] bool operator==( const PluginTranslationSource& other ) const = default;
};

#endif // MM_PLUGINTRANSLATIONSOURCE_H
