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

#ifndef MM_ARCHIVEPICTURES_H
#define MM_ARCHIVEPICTURES_H

#include <QObject>
#include <QVariant>

class QQmlEngine;
class QUrl;

/**
 * @class ArchivePictures
 * @brief The pictures an archived chat's markup may show: our own icons and the thumbnails the import copied, and nothing else.
 *
 * A rich text with somebody else's words opens nothing its markup names
 * (RichWordsText.qml). The archive viewer is the one text whose markup holds
 * pictures of ours, so it asks here, and the two addresses the import writes
 * are answered by the engine's own providers.
 *
 * **Deliberately two exact forms, never "any image:// address"**: another
 * provider of ours reads a file by its path (`image://localpicture/`), and a
 * text must never reach it. **Deliberately answered with the picture itself**:
 * once a text answers for its images Qt does not ask the providers any more.
 */
class ArchivePictures : public QObject
{
  Q_OBJECT

public:
  /**
   * @param engine Whose image providers draw the pictures; it outlives this object.
   * @param parent Optional QObject parent.
   */
  explicit ArchivePictures( QQmlEngine& engine, QObject* parent = nullptr );

  /** @return The picture at `image://icon/<name>/%23<rrggbb>` or `image://archive/<sha-256 hex>` as a QImage; invalid for any other address, and when there is none. */
  [[nodiscard]] Q_INVOKABLE QVariant pictureFor( const QUrl& source ) const;

private:
  QQmlEngine& m_engine;
};

#endif // MM_ARCHIVEPICTURES_H
