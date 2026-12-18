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

#ifndef MM_CATALOGUEICONPROVIDER_H
#define MM_CATALOGUEICONPROVIDER_H

#include <QImage>
#include <QPointer>
#include <QQuickImageProvider>
#include <QUrl>

class CatalogueController;

/**
 * @class CatalogueIconProvider
 * @brief The icon of a catalogue's entry for QML's Image, masked as MiniAppIcon draws it everywhere: `image://catalogueicon/<id>/<mark>`.
 *
 * The bytes are CatalogueController's, checked against the signed catalogue
 * before they got there. **The mark is in the URL only to change it**: it
 * follows the bytes, so a new icon is a new URL and QML never shows the old
 * one from its cache.
 */
class CatalogueIconProvider : public QQuickImageProvider
{
public:
  /** @param controller Holds the icons, on the interface's thread; borrowed. */
  explicit CatalogueIconProvider( const CatalogueController& controller );

  /** @brief The URL QML shows the icon of entry \p id by, its bytes \p png. */
  [[nodiscard]] static QUrl url( const QString& id, const QByteArray& png );

  QImage requestImage( const QString& id, QSize* size, const QSize& requestedSize ) override;

private:
  QPointer<const CatalogueController> mp_controller; /**< The engine, which owns this, may outlive it. */
};

#endif // MM_CATALOGUEICONPROVIDER_H
