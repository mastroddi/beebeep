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

#ifndef MM_WINDOWSDROPPEDENDING_H
#define MM_WINDOWSDROPPEDENDING_H

#include <QString>

/**
 * @class WindowsDroppedEnding
 * @brief Whether Windows, asked for a path, opens another file: it drops the dots and the spaces a name ends with.
 *
 * `both.` beside `both` is read from `both`, with nothing said. Such a name
 * can be there, made through the long form of its path or by another system
 * on a share, and a folder's list names it.
 *
 * **Deliberately judged by the name, never by the object opened**: the final
 * name of what was opened also differs for a short name, a link, a junction
 * and a mapped drive, each of them right. So a path is refused even where no
 * such file is there.
 */
class WindowsDroppedEnding
{
public:
  WindowsDroppedEnding() = delete;

  /**
   * @brief True for a name ending in dots and spaces, "." and ".." excepted.
   *
   * **Not one ending in a single space**: tried on Windows 11, through Qt it
   * is read as itself.
   */
  [[nodiscard]] static bool isIn( const QString& name );

  /** @brief True when a part of path has such an ending, whichever way its separators lean; a share's host is no file's name and is not looked at. */
  [[nodiscard]] static bool isInPath( const QString& path );

  /** @brief isInPath() on Windows, false elsewhere: there a name is what it says. */
  [[nodiscard]] static bool misleadsHere( [[maybe_unused]] const QString& path )
  {
#if defined( Q_OS_WIN )
    return isInPath( path );
#else
    return false;
#endif
  }
};

#endif // MM_WINDOWSDROPPEDENDING_H
