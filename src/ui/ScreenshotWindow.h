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


#ifndef MM_SCREENSHOTWINDOW_H
#define MM_SCREENSHOTWINDOW_H

#include <QMetaType>
#include <QString>

/**
 * @brief One window a screenshot can be taken of: what the platform calls it and the title the user reads.
 *
 * **The id is the platform's own and opaque**: a window handle on Windows,
 * a place in Qt's list elsewhere -- valid until the next listing, never
 * stored.
 */
struct ScreenshotWindow
{
  QString id;
  QString title;
};

Q_DECLARE_METATYPE( ScreenshotWindow )

#endif // MM_SCREENSHOTWINDOW_H
