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


#ifndef MM_MINIAPPLAUNCHFILE_H
#define MM_MINIAPPLAUNCHFILE_H

#include <QString>
#include <QUrl>

/**
 * @class MiniAppLaunchFile
 * @brief The one-time page that carries a mini-app's launch URL to the system browser, so the token never rides a command line.
 *
 * **Why a file**: a command line is readable by every local user (`/proc`,
 * the process list), a file in the user's private folder is not. The page
 * holds one script moving the browser to the real URL, whose fragment
 * carries the session and the launch token -- a fragment a browser never
 * sends to a server. It is written 0600 in a 0700 folder and deleted by its
 * owner (MiniAppBrowserRoute) seconds later or when the page authenticated.
 */
class MiniAppLaunchFile
{
public:
  MiniAppLaunchFile() = delete;

  /** @brief The page's HTML for page_url: a script that replaces the location, and a link for a browser that blocks scripts on a local file. */
  [[nodiscard]] static QString html( const QUrl& page_url );

  /**
   * @brief Writes a new launch page into folder/miniapp-launch (created private) and returns its path; empty with *error set when it cannot.
   */
  [[nodiscard]] static QString write( const QString& folder, const QUrl& page_url, QString* error );

  /** @brief Deletes every launch page left in folder/miniapp-launch by an earlier run (a crash left its token behind); how many went. */
  static int removeStale( const QString& folder );

  /** @brief The subfolder of folder the pages live in. */
  [[nodiscard]] static QString launchFolder( const QString& folder );
};

#endif // MM_MINIAPPLAUNCHFILE_H
