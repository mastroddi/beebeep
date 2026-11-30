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


#include "MiniAppIconProvider.h"
#include "CoreClient.h"
#include "MiniAppIcon.h"

#include <algorithm>
#include <memory>

MiniAppIconProvider::MiniAppIconProvider( CoreClient& client )
 : QQuickImageProvider( QQuickImageProvider::Image ),
   m_client( client )
{
}

QUrl MiniAppIconProvider::url( const QString& plugin_id, quint32 version )
{
  return QUrl( QStringLiteral( "image://miniapp/%1/%2" ).arg( plugin_id ).arg( version ) );
}

QImage MiniAppIconProvider::requestImage( const QString& id, QSize* size, const QSize& requestedSize )
{
  const QString plugin_id = id.section( QLatin1Char( '/' ), 0, 0 ); // the version after it only makes a new URL
  const int asked = std::max( requestedSize.width(), requestedSize.height() );
  const int side = asked > 0 ? asked : MiniAppIcon::c_side;
  const std::shared_ptr<const CoreState> state = m_client.sharedState();
  const QImage icon = plugin_id.isEmpty() ? QImage() : MiniAppIcon::fromPng( state->plugins().miniAppInfo( plugin_id ).iconPng, side );
  if( size )
    *size = icon.size();
  return icon;
}
