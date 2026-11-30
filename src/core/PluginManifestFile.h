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


#ifndef MM_PLUGINMANIFESTFILE_H
#define MM_PLUGINMANIFESTFILE_H

#include "PluginManifest.h"

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

/**
 * @class PluginManifestFile
 * @brief The `manifest.json` beside a plugin library: what the loader knows about a plugin before opening it.
 *
 * `{ "id": "chess", "name": "Chess", "version": 1, "category": "game" }`,
 * plus an optional `"library"` naming the file when it is not the
 * platform's own name for `beebeep-plugin-<id>` (defaultLibraryName()).
 * The same file is compiled into the library by `Q_PLUGIN_METADATA( ...
 * FILE "manifest.json" )`, so the loader compares the disk copy with the
 * library's embedded one before any of its code runs, and the library's
 * own PluginInterface::manifest() with both once it does: id, version and
 * category must agree everywhere. **Why the category is here at all**:
 * the rc switch decides per category whether a library may be opened, and
 * a decision that needs the library open would defeat it.
 *
 * **The external form**: `"launch"` in place of `"library"` -- an app
 * BeeBEEP starts for a session and talks to over the plugin bridge.
 * Nothing is compiled, so the file itself declares what a library's
 * manifest() would: `"modes"` (each a PluginMode in words), `"icon"` and
 * `"storeUrl"`. `"launch"` is a JSON array, program first, never a
 * command line: no shell, no quoting, nothing a substituted value could
 * inject. **`%TOKEN%` is refused**: the token travels in the environment
 * only (a process's arguments are readable by every local user, its
 * environment by the same user alone). A mode asking for the live channel
 * is refused too: `LiveChannel` is not on the bridge yet.
 */
class PluginManifestFile
{
public:
  /** @brief The file's name beside the library, and the name Q_PLUGIN_METADATA embeds. */
  static const QString c_fileName;

  /** @brief Reads and parses path; on failure a default-constructed, invalid object and *error set (never null). */
  [[nodiscard]] static PluginManifestFile read( const QString& path, QString* error );

  /** @brief Parses an already-read object (the library's embedded copy); on failure invalid and *error set. */
  [[nodiscard]] static PluginManifestFile fromJsonObject( const QJsonObject& json, QString* error );

  [[nodiscard]] bool isValid() const noexcept { return !m_id.isEmpty(); }
  [[nodiscard]] const QString& id() const noexcept { return m_id; }
  [[nodiscard]] const QString& name() const noexcept { return m_name; }
  [[nodiscard]] quint32 version() const noexcept { return m_version; }
  [[nodiscard]] PluginManifest::Category category() const noexcept { return m_category; }
  /** @brief The library's file name beside the manifest: the file's own word, else defaultLibraryName( id() ). */
  [[nodiscard]] QString library() const;

  /** @brief True for the mini-app form: a `"bundle"` object in place of a library or a launch -- an HTML5 page BeeBEEP serves (MiniAppManifest reads the rest of it). */
  [[nodiscard]] bool isBundle() const noexcept { return m_isBundle; }
  /** @brief A bundle of a later command set (`sdk` above MiniAppManifest::c_supportedSdk) naming a category this build does not know: read for "update BeeBEEP" alone. */
  [[nodiscard]] bool isCategoryUnknown() const noexcept { return m_isCategoryUnknown; }

  /** @brief True for the external form: an app launched for a session, not a library. */
  [[nodiscard]] bool isExternal() const noexcept { return !m_launch.isEmpty(); }
  /** @brief The external form's program and arguments, placeholders unsubstituted; empty for a library. */
  [[nodiscard]] const QStringList& launch() const noexcept { return m_launch; }
  /** @brief The external form's modes; empty for a library (its manifest() declares them). */
  [[nodiscard]] const QList<PluginMode>& modes() const noexcept { return m_modes; }
  /** @brief The external form's icon, a path relative to the manifest's folder; empty for none. */
  [[nodiscard]] const QString& icon() const noexcept { return m_icon; }
  /** @brief The external form's store link (the readable fallback's); empty for none. */
  [[nodiscard]] const QString& storeUrl() const noexcept { return m_storeUrl; }

  /** @brief The PluginManifest the external form declares, its icon resolved against folder_path. */
  [[nodiscard]] PluginManifest toPluginManifest( const QString& folder_path ) const;

  /**
   * @brief The platform's name for the library of plugin_id: `libbeebeep-plugin-<name>.so` (Linux, Android), `.dylib` (Apple), `beebeep-plugin-<name>.dll` (Windows).
   *
   * **Deliberately the id's last component as `<name>`** (`call` for `net.beebeep.call`): each plugin has a folder of its own, so two
   * authors' `chess` never meet, and the file keeps the short name its build target gives it.
   */
  [[nodiscard]] static QString defaultLibraryName( const QString& plugin_id );

  /** @brief True when id, version and category are the same as the library's own manifest declares. */
  [[nodiscard]] bool matches( const PluginManifest& manifest ) const noexcept;

  /** @brief True when id, version and category are the same in both files (the disk one and the embedded one). */
  [[nodiscard]] bool matches( const PluginManifestFile& other ) const noexcept;

  /** @brief The manifest's word for a category ("game", "utility", "communication"), the one the file and the rc's DisabledCategories use. */
  [[nodiscard]] static QString categoryName( PluginManifest::Category category );

  /** @brief The category a word names, case-insensitively; false when it names none. */
  [[nodiscard]] static bool categoryFromName( const QString& name, PluginManifest::Category* category );

  /** @brief The manifest's word for a pace ("correspondence", "liveTurnBased", "realTime"), also the bridge's. */
  [[nodiscard]] static QString paceName( PluginMode::Pace pace );

  /** @brief The manifest's word for a path class ("direct", "relay", "bluetooth"). */
  [[nodiscard]] static QString pathClassName( PluginMode::PathClass path_class );

  /** @brief The pace a manifest word names, case-insensitively; false when it names none. */
  [[nodiscard]] static bool paceFromName( const QString& name, PluginMode::Pace* pace );

  /** @brief The path class a manifest word names, case-insensitively; false when it names none. */
  [[nodiscard]] static bool pathClassFromName( const QString& name, PluginMode::PathClass* path_class );

private:
  [[nodiscard]] static bool readModes( const QJsonValue& value, QList<PluginMode>* modes, QString* error );
  [[nodiscard]] static bool isInsideFolder( const QString& relative_path );
  [[nodiscard]] static bool readLaunch( const QJsonValue& value, QStringList* launch, QString* error );

  QString m_id;
  QString m_name;
  quint32 m_version{ 0 };
  PluginManifest::Category m_category{ PluginManifest::Category::Game };
  QString m_library;
  QStringList m_launch;
  bool m_isBundle{ false };
  bool m_isCategoryUnknown{ false };
  QList<PluginMode> m_modes;
  QString m_icon;
  QString m_storeUrl;
};

#endif // MM_PLUGINMANIFESTFILE_H
