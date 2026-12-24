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

#ifndef MM_CATALOGUEPOLICY_H
#define MM_CATALOGUEPOLICY_H

#include <QString>

/**
 * @struct CataloguePolicy
 * @brief Whether this BeeBEEP reads the catalogue of Mini Apps, and from where: the platform's rule, then the administrator's `[Catalogue]` in beebeep.rc.
 *
 * **Open by itself on an Android phone or tablet alone** (defaultSource()).
 * A computer has a catalogue only where `Source=` names one: who wants games
 * there finds them on the site, and turning the games on does not open it.
 * An iPhone or an iPad has none.
 *
 * From the rc file alone, never the user's ini. `Source=` names the folder
 * to read, the site's or an office's own mirror of the same signed files.
 * **`Fetch=off` closes it**: nothing is fetched and the interface shows no
 * way to it, as with no source.
 */
struct CataloguePolicy
{
  /** @brief The kinds of device the default differs on: the build's platform, never the window or the screen. */
  enum class Platform
  {
    Computer,
    Android, /**< A phone or a tablet. */
    Apple    /**< An iPhone or an iPad. */
  };

  /** @brief This build's platform. */
  [[nodiscard]] static constexpr Platform platform() noexcept
  {
#if defined( Q_OS_IOS )
    return Platform::Apple;
#elif defined( Q_OS_ANDROID )
    return Platform::Android;
#else
    return Platform::Computer;
#endif
  }

  /**
   * @brief The folder read on \p platform when the rc names no Source; empty for no catalogue.
   *
   * **The one place that opens it, or closes it**, for a platform.
   */
  [[nodiscard]] static QString defaultSource( Platform platform )
  {
    return platform == Platform::Android ? QStringLiteral( "https://www.beebeep.net/apps/" ) : QString();
  }

  /** @brief Whether the Mini Apps of a catalogue are offered on \p platform: not on Apple's, until its rule on them is read, whatever the source; the emoji and sticker packs are everywhere. */
  [[nodiscard]] static constexpr bool offersMiniApps( Platform platform ) noexcept { return platform != Platform::Apple; }

  /** @brief Whether this BeeBEEP has a catalogue at all: without a source nothing is fetched and the interface shows none. */
  [[nodiscard]] bool exists() const noexcept { return !source.isEmpty(); }

  bool fetches{ true };                         /**< `Fetch=off` turns it off. */
  QString source{ defaultSource( platform() ) }; /**< `Source=`: an https folder holding catalogue.json, its .sig and the files; empty for no catalogue. May hold a private path: a log line names its host alone. */
};

#endif // MM_CATALOGUEPOLICY_H
