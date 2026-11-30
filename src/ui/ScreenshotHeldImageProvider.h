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

#ifndef MM_SCREENSHOTHELDIMAGEPROVIDER_H
#define MM_SCREENSHOTHELDIMAGEPROVIDER_H

#include <QQuickImageProvider>

class ScreenshotTaker;

/**
 * @class ScreenshotHeldImageProvider
 * @brief Serves `image://staged/<token>`: a screenshot held in memory (ScreenshotTaker::held()), for the composer's strip before it is sent.
 *
 * **Only what the taker holds**: a token it handed out, never a path and
 * never the vault; a token let go (sent, removed) answers a null image.
 * Decoded from the PNG on the engine's thread, scaled to the size asked.
 */
class ScreenshotHeldImageProvider : public QQuickImageProvider
{
public:
  /** @param taker The pictures held; not owned, must outlive the engine. */
  explicit ScreenshotHeldImageProvider( const ScreenshotTaker& taker );

  QImage requestImage( const QString& id, QSize* size, const QSize& requested_size ) override;

private:
  const ScreenshotTaker& m_taker;
};

#endif // MM_SCREENSHOTHELDIMAGEPROVIDER_H
