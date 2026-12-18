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

#include "CatalogueIconProvider.h"
#include "CatalogueController.h"
#include "MiniAppIcon.h"

#include <QCryptographicHash>

#include <algorithm>

namespace
{
constexpr int c_markBytes = 8;
} // namespace

CatalogueIconProvider::CatalogueIconProvider( const CatalogueController& controller )
  : QQuickImageProvider( QQuickImageProvider::Image )
  , mp_controller( &controller )
{
}

QUrl CatalogueIconProvider::url( const QString& id, const QByteArray& png )
{
  const QByteArray mark = QCryptographicHash::hash( png, QCryptographicHash::Sha256 ).first( c_markBytes ).toHex();
  return QUrl( QStringLiteral( "image://catalogueicon/%1/%2" ).arg( id, QString::fromLatin1( mark ) ) );
}

QImage CatalogueIconProvider::requestImage( const QString& id, QSize* size, const QSize& requestedSize )
{
  const int asked = std::max( requestedSize.width(), requestedSize.height() );
  const QByteArray png = mp_controller ? mp_controller->iconPng( id.section( QLatin1Char( '/' ), 0, 0 ) ) : QByteArray();
  const QImage icon = MiniAppIcon::fromPng( png, asked > 0 ? asked : MiniAppIcon::c_side );
  if( size )
    *size = icon.size();
  return icon;
}
