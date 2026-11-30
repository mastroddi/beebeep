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


#include "MiniAppScreenshotProvider.h"
#include "CoreClient.h"
#include "MiniAppManifest.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>

#include <memory>

MiniAppScreenshotProvider::MiniAppScreenshotProvider( CoreClient& client )
 : QQuickImageProvider( QQuickImageProvider::Image ),
   m_client( client )
{
}

QUrl MiniAppScreenshotProvider::url( const QString& plugin_id, quint32 version )
{
  return QUrl( QStringLiteral( "image://miniappshot/%1/%2" ).arg( plugin_id ).arg( version ) );
}

QImage MiniAppScreenshotProvider::requestImage( const QString& id, QSize* size, const QSize& requestedSize )
{
  Q_UNUSED( requestedSize )
  const QString plugin_id = id.section( QLatin1Char( '/' ), 0, 0 ); // the version after it only makes a new URL
  const std::shared_ptr<const CoreState> state = m_client.sharedState();
  const MiniAppInfo info = state->plugins().miniAppInfo( plugin_id );
  const QString origin = state->plugins().pluginOrigin( plugin_id );
  QImage image;
  if( !plugin_id.isEmpty() && !info.screenshotPath.isEmpty() && !origin.isEmpty() )
  {
    QFile file( QDir( origin ).filePath( info.screenshotPath ) );
    const QByteArray bytes = file.open( QIODevice::ReadOnly ) ? file.read( MiniAppManifest::c_screenshotMaxBytes + 1 ) : QByteArray();
    // The hash first: nothing decodes bytes the signed manifest does not name.
    if( !bytes.isEmpty() && bytes.size() <= MiniAppManifest::c_screenshotMaxBytes
        && QCryptographicHash::hash( bytes, QCryptographicHash::Sha256 ) == info.screenshotSha256 )
      image = QImage::fromData( bytes, "WEBP" );
  }
  if( size )
    *size = image.size();
  return image;
}
