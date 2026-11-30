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

#ifndef MM_MINIAPPINFO_H
#define MM_MINIAPPINFO_H

#include <QByteArray>
#include <QDate>
#include <QMetaType>
#include <QString>

/**
 * @struct MiniAppInfo
 * @brief What a Mini App's manifest says of it for a person, the texts in one language: the info card's and the download page's.
 *
 * **Deliberately beside PluginManifest, not in it**: PluginManifest is the
 * plugin SDK's, which a library returns by value across the plugin
 * interface; what only a bundle declares stays on BeeBEEP's side. Every
 * field is optional (empty, a null date) and declared, never verified: the
 * author is the one the manifest names, not who signed it. A plain data
 * holder: bare fields.
 */
struct MiniAppInfo
{
  QString description;       /**< One line, at most 120 characters. */
  QString authorName;        /**< At most 64 characters. */
  QString authorUrl;         /**< https only. */
  QString homepage;          /**< https only. */
  QString license;           /**< An SPDX expression (`GPL-3.0-only`). */
  QDate released;            /**< The version's date; null when the manifest gives none. */
  QString screenshotPath;    /**< A bundle path of the WebP, read only when the info card opens. */
  QString screenshotCaption; /**< The screenshot's accessible name. */
  QByteArray screenshotSha256; /**< The screenshot's SHA-256 as the manifest lists it: what its bytes must hash to before they are shown. */
  QByteArray iconPng;        /**< The icon's PNG of 256 x 256, its SHA-256 the manifest's and its header checked, never decoded in core; empty for none. */
  int sdk{ 1 };              /**< The manifest's `sdk`: what the console lists (list_mini_apps). */

  [[nodiscard]] bool operator==( const MiniAppInfo& other ) const = default;
};

Q_DECLARE_METATYPE( MiniAppInfo )

#endif // MM_MINIAPPINFO_H
