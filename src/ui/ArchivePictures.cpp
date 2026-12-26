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

#include "ArchivePictures.h"
#include "ChatArchiveMarkup.h"

#include <QImage>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QRegularExpression>
#include <QUrl>

ArchivePictures::ArchivePictures( QQmlEngine& engine, QObject* parent )
 : QObject( parent ),
   m_engine( engine )
{
}

QVariant ArchivePictures::pictureFor( const QUrl& source ) const
{
  static const QRegularExpression c_icon( QRegularExpression::anchoredPattern( ChatArchiveMarkup::c_iconUrlPrefix + QStringLiteral( "([a-z0-9-]+/%23[0-9a-f]{6})" ) ) );
  static const QRegularExpression c_thumbnail( QRegularExpression::anchoredPattern( ChatArchiveMarkup::c_imageUrlPrefix + QStringLiteral( "([0-9a-f]{64})" ) ) );

  const QString address = source.toString( QUrl::FullyEncoded );
  QString provider_id = QStringLiteral( "icon" );
  QRegularExpressionMatch match = c_icon.match( address );
  if( !match.hasMatch() )
  {
    provider_id = QStringLiteral( "archive" );
    match = c_thumbnail.match( address );
  }
  if( !match.hasMatch() )
    return QVariant();

  auto* provider = dynamic_cast<QQuickImageProvider*>( m_engine.imageProvider( provider_id ) );
  if( provider == nullptr || provider->imageType() != QQmlImageProviderBase::Image )
    return QVariant();
  QSize size;
  const QImage picture = provider->requestImage( match.captured( 1 ), &size, QSize() );
  return picture.isNull() ? QVariant() : QVariant::fromValue( picture );
}
