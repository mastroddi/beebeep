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


#ifndef MM_MINIAPPVIEWBACKEND_H
#define MM_MINIAPPVIEWBACKEND_H

#include <QString>
#include <QStringList>

/**
 * @class MiniAppViewBackend
 * @brief Whether a web view can show a mini-app's page in this process, decided from files before any view exists.
 *
 * **Why files and not a try**: Qt WebView with no backend plugin does not
 * fail, it aborts the process ("No WebView plug-in found!") the moment a
 * `WebView` item is created, and nothing can catch that -- on Linux and on
 * Windows alike. So on every computer the backend's file is looked for: any
 * `qtwebview_*` or `libqtwebview_*` in a `webview/` folder of the Qt
 * plugins folder or of `plugins/` beside the executable (and, on macOS, of
 * the app bundle's `PlugIns/`). The phones' view is the system's, always
 * there.
 *
 * **What else each computer needs**: on Linux the backend is Qt WebEngine's,
 * an add-on package, and its file proves nothing alone -- copied without
 * WebEngine it aborts all the same -- so it counts only with
 * `lib/libQt6WebEngineCore.so.6` and `libexec/QtWebEngineProcess` in the
 * same tree as the plugins folder that holds it. On Windows the backend
 * draws through the WebView2 runtime: with none, a Release build shows a
 * blank page and a Debug build asserts, so the runtime is looked up as
 * Microsoft documents it -- its version (`pv`) under EdgeUpdate's client key
 * in the machine's 32-bit and 64-bit hives and the user's -- unless
 * `WEBVIEW2_BROWSER_EXECUTABLE_FOLDER` names another runtime for the
 * process, which then decides alone.
 *
 * The question is asked before the application object exists
 * (QtWebView::initialize() must be called then, and only when this says
 * yes), so the executable's folder is found without QCoreApplication.
 */
class MiniAppViewBackend
{
public:
  MiniAppViewBackend() = delete;

  /** @brief What availability() found: a view can be made, or why not. */
  enum class Availability
  {
    Available,
    NoBackend,   /**< no backend file, or on Linux no Qt WebEngine beside it */
    NoWebView2   /**< Windows: the backend is there, the WebView2 runtime is not */
  };

  /** @brief Whether a web view can be created in this process, and if not, why. */
  [[nodiscard]] static Availability availability();

  /** @brief True when any of plugin_folders holds a backend's file in its `webview/` folder. */
  [[nodiscard]] static bool isBackendIn( const QStringList& plugin_folders );

  /** @brief The Linux rule: a plugins folder holding the backend's file, with Qt WebEngine's library and process in its own tree. */
  [[nodiscard]] static bool isWebEngineBackendIn( const QStringList& plugin_folders );

  /**
   * @brief The Windows rule for the runtime.
   * @param registered_versions The `pv` values found in the registry, empty where a key is missing.
   * @param override_folder `WEBVIEW2_BROWSER_EXECUTABLE_FOLDER`; when set, the runtime is `msedgewebview2.exe` there and nothing else.
   * @return True when the override folder holds the runtime, or (with none) any registered version is real -- neither empty nor 0.0.0.0.
   */
  [[nodiscard]] static bool hasWebView2Runtime( const QStringList& registered_versions, const QString& override_folder );

  /** @brief The plugin folders looked in: Qt's own, and `plugins/` beside executable_folder. */
  [[nodiscard]] static QStringList pluginFolders( const QString& qt_plugins_folder, const QString& executable_folder );
};

#endif // MM_MINIAPPVIEWBACKEND_H
