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

#ifndef MM_FREEDESKTOPNOTIFICATIONICON_H
#define MM_FREEDESKTOPNOTIFICATIONICON_H

#include <QString>
#include <QVariantMap>

/**
 * @class FreedesktopNotificationIcon
 * @brief The icon a Linux desktop notification names: the installed theme's "beebeep", or a PNG of the logo kept in the cache.
 *
 * A daemon draws its "missing" placeholder for a theme name it cannot find,
 * and a build run from its folder, or an AppImage not integrated, installs
 * none. **An installed package keeps the name** "beebeep", which follows
 * the theme; otherwise the logo is rendered once per version into the
 * cache folder and named by its file URI, in `app_icon` and the
 * `image-path` hint alike (XFCE's daemon reads one, others the other).
 * **Deliberately the cache, not the data folder**: the file can be made
 * again at any time, and the version in its name means an upgrade never
 * shows the old logo.
 *
 * **Decides apart from reading** (apply(), pure): the tests need no D-Bus,
 * no theme and no cache.
 */
class FreedesktopNotificationIcon
{
public:
  /** @brief The theme name, as the package installs it. */
  static constexpr char c_themeName[] = "beebeep";

  /**
   * @brief Sets \p app_icon and the image hint of \p hints for one Notify().
   * @param theme_has_icon True when an installed theme holds "beebeep" (themeHasIcon()).
   * @param cached_icon_path The cached PNG (cachedIconPath()); empty when it could not be made.
   * @param app_icon Set to the theme name, or to the cached file's URI.
   * @param hints Gains `image-path` with the same URI when the file is named; left alone otherwise.
   */
  static void apply( bool theme_has_icon, const QString& cached_icon_path, QString& app_icon, QVariantMap& hints );

  /** @brief True when an installed hicolor theme or the pixmaps folder holds a "beebeep" icon. */
  [[nodiscard]] static bool themeHasIcon();

  /**
   * @brief The logo as a PNG in the cache folder, `notification-icon-<version>.png`, made if missing; the other versions' files are removed.
   * @param cache_folder The folder; QStandardPaths::CacheLocation in the program.
   * @param version This build's version.
   * @return Its absolute path; empty when it could not be written.
   */
  [[nodiscard]] static QString cachedIconPath( const QString& cache_folder, const QString& version );
};

#endif // MM_FREEDESKTOPNOTIFICATIONICON_H
