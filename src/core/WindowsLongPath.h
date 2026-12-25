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


#ifndef MM_WINDOWSLONGPATH_H
#define MM_WINDOWSLONGPATH_H

#include <QString>

/**
 * @class WindowsLongPath
 * @brief The one place that spells a path for a Windows call of ours, so that it may be longer than 260 characters.
 *
 * Qt's own classes do it by themselves; a direct call (CreateFileW() and the
 * like) stops at MAX_PATH unless the path is written `\\?\C:\...`, or
 * `\\?\UNC\host\share\...` for a share. **Deliberately not left to the
 * manifest's longPathAware**: it counts only where Windows' LongPathsEnabled
 * is on, and it is off by default.
 */
class WindowsLongPath
{
public:
  WindowsLongPath() = delete;

  static constexpr QLatin1StringView c_prefix{ "\\\\?\\" };         /**< Before a drive's path: `\\?\C:\...` */
  static constexpr QLatin1StringView c_uncPrefix{ "\\\\?\\UNC\\" }; /**< Before a share's, instead of its two separators: `\\?\UNC\host\share\...` */

  /**
   * @brief path absolute, cleaned, with native separators and the long prefix; empty for an empty path.
   *
   * Windows reads what follows the prefix letter by letter, so `.`, `..` and
   * `/` are resolved here. A path that already begins with `\\?\` or `\\.\`,
   * whichever way its slashes lean (Qt writes it `//?/`), only gets its
   * separators turned to `\`. **Deliberately nothing else**: a `.` or `..`
   * inside it stays, and Windows will not resolve it.
   */
  [[nodiscard]] static QString of( const QString& path );
};

#endif // MM_WINDOWSLONGPATH_H
