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
#ifndef MM_LOCALPICTUREIMAGEPROVIDER_H
#define MM_LOCALPICTUREIMAGEPROVIDER_H

#include <QQuickImageProvider>
#include <QUrl>

/**
 * @class LocalPictureImageProvider
 * @brief Serves `image://localpicture/<hex of the percent-encoded path>`: a picture file on this device, drawn by QML.
 *
 * **Deliberately QML never decodes a local file itself**: an Image given
 * a `file:` URL picks its reader by the file's name, then by its content,
 * and Qt's SVG reader follows an `<image>` that names another file -- on
 * Windows over the network, with the account's credentials. Here the
 * picture goes through SafePictureReader: a raster format told by its
 * bytes, anything else a null image.
 *
 * **The path is untrusted text**: the hex of its percent-encoding, which
 * no URL decodes on the way, decoded once here; anything but hex, an
 * empty or a relative path is refused, never resolved against a working
 * folder. An Android
 * `content://` URI is read by its string, as QFile opens one there.
 *
 * Upright (the EXIF orientation applied), scaled to the size asked,
 * never enlarged; read on the engine's loader thread.
 */
class LocalPictureImageProvider : public QQuickImageProvider
{
public:
  LocalPictureImageProvider();

  QImage requestImage( const QString& id, QSize* size, const QSize& requested_size ) override;

  /** @return The `image://localpicture/` URL of path, as LocalPicture.js builds it. */
  [[nodiscard]] static QUrl url( const QString& path );
};

#endif // MM_LOCALPICTUREIMAGEPROVIDER_H
