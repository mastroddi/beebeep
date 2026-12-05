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


#ifndef MM_PLUGINLOADNOTICE_H
#define MM_PLUGINLOADNOTICE_H

#include "TranslatableText.h"

#include <QMetaType>
#include <QString>

/**
 * @struct PluginLoadNotice
 * @brief One thing the loader refused, kept for the UI to show once.
 *
 * A refusal that the user should hear about -- a library built for another
 * interface version, one that is unsigned or badly signed, a manifest that
 * cannot be read or does not match its library, a plugin the host refused.
 * **A disabled category is not one**: the office rule wants silence there.
 * The text is English in the log and in list_plugins, translated only
 * where the interface shows it (TranslatableText). A plain data holder.
 */
struct PluginLoadNotice
{
  /** @brief Why the plugin was not loaded. Never on the wire or in a row, but `list_plugins` shows the number: explicit values, append-only. */
  enum class Reason : quint8
  {
    ManifestUnreadable = 0, /**< manifest.json missing a field, or not JSON. */
    Unsigned = 1,           /**< No `<library>.sig`, or one that does not verify against PluginSigningKey.h. */
    InterfaceMismatch = 2,  /**< The library's IID names another version of PluginInterface. */
    ManifestMismatch = 3,   /**< What the library declares differs from its manifest.json. */
    NotAPlugin = 4,         /**< The library loads but is not a PluginInterface, or cannot be loaded at all. */
    Refused = 5,            /**< PluginHost::registerPlugin() said no (a duplicate id, no mode, the policy). */
    ExternalDisabled = 6,   /**< An external plugin's manifest skipped because the rc does not say AllowExternal=true (the default): never a notice to the user, only listed (PluginHost::skippedPlugins(), list_plugins). */
    Shadowed = 7,           /**< A second copy of an id already loaded from an earlier root or form, skipped with a warning: never a notice to the user, only listed (PluginHost::skippedPlugins(), list_plugins). */
    SdkTooNew = 8,          /**< A mini-app bundle written for a newer command set than this BeeBEEP offers a page (MiniAppManifest::c_supportedSdk): refused with "update BeeBEEP", never run half-way. */
    ReservedId = 9,         /**< An id under BeeBEEP's own prefix (PluginId::c_reservedPrefix) without BeeBEEP's signature: refused even where [Plugins] AllowUnsigned lets other unsigned plugins in. */
    NotOurs = 10,           /**< A data folder's plugin whose folder, a file in it or a folder above it is not this user's alone (PrivateFolder::isTreeOnlyOurs()): another account of the computer could have written it. */
    NumReasons              /**< Sentinel one past the last real reason -- range check only. */
  };

  QString path;           /**< The library (or the folder, for a manifest problem). */
  Reason reason{ Reason::NotAPlugin };
  TranslatableText text;  /**< What it says: English in the log and on the console, translated where the interface shows it. */

  [[nodiscard]] bool operator==( const PluginLoadNotice& other ) const = default;
};

Q_DECLARE_METATYPE( PluginLoadNotice )

#endif // MM_PLUGINLOADNOTICE_H
