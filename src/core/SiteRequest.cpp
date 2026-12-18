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

#include "SiteRequest.h"
#include "SystemProxyFactory.h"

#include <QMetaEnum>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>

#include <chrono>

QNetworkRequest SiteRequest::make( const QUrl& url, int transfer_timeout_msecs )
{
  QNetworkRequest request( url );
  // Every header Qt would fill from the system is set, so each request is
  // the same bytes on every machine: no language, no build's encodings.
  request.setRawHeader( "User-Agent", "BeeBEEP" );
  request.setRawHeader( "Accept-Language", "*" );
  request.setRawHeader( "Accept-Encoding", "identity" );
  request.setAttribute( QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual );
  request.setAttribute( QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual );
  // No cache: the manager has none. **Deliberately not AlwaysNetwork**,
  // which adds Cache-Control and Pragma lines to say what is already so.
  request.setAttribute( QNetworkRequest::CacheSaveControlAttribute, false );
  request.setAttribute( QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy );
  request.setTransferTimeout( std::chrono::milliseconds( transfer_timeout_msecs ) );
  return request;
}

void SiteRequest::prepareManager( QNetworkAccessManager& manager, bool loopback_for_testing )
{
  if( loopback_for_testing )
    manager.setProxy( QNetworkProxy::NoProxy );
  else
    manager.setProxyFactory( new SystemProxyFactory() );
}

QString SiteRequest::failureText( const QNetworkReply& reply )
{
  return QStringLiteral( "host %1, %2, HTTP status %3" ).arg( reply.url().host(), QLatin1String( QMetaEnum::fromType<QNetworkReply::NetworkError>().valueToKey( reply.error() ) ) )
                                                        .arg( reply.attribute( QNetworkRequest::HttpStatusCodeAttribute ).toInt() );
}
