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

#include "QmlRemoteRefusingAccessManager.h"
#include "Log.h"

#include <QNetworkRequest>

std::atomic<int> QmlRemoteRefusingAccessManager::s_refusedCount{ 0 };

int QmlRemoteRefusingAccessManager::refusedCount() noexcept
{
  return s_refusedCount.load();
}

QNetworkReply* QmlRemoteRefusingAccessManager::createRequest( Operation operation, const QNetworkRequest& request, QIODevice* outgoing_data )
{
  // A data: URL carries its bytes in itself: nothing leaves the process, and the base class decodes it.
  if( request.url().scheme() == QLatin1String( "data" ) )
    return QNetworkAccessManager::createRequest( operation, request, outgoing_data );

  ++s_refusedCount;
  qCWarning( lcUi ) << "QML network access refused:" << qPrintable( request.url().toDisplayString( QUrl::RemoveUserInfo | QUrl::RemoveQuery ) );
  return QNetworkAccessManager::createRequest( operation, QNetworkRequest( QUrl( QStringLiteral( "about:blank" ) ) ), outgoing_data );
}
