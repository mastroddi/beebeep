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


#include "MiniAppViewController.h"
#include "CoreClient.h"
#include "Log.h"

MiniAppViewController::MiniAppViewController( const CoreClient& client, MiniAppViewBackend::Availability availability, QObject* parent )
  : QObject( parent ),
    m_client( client ),
    m_availability( availability )
{
  setObjectName( QStringLiteral( "MiniAppViewController" ) );
  // Said once at the start: a mini-app that opens in the browser is otherwise silent, and the reason is the first thing
  // a report needs.
  if( !webViewInUse() )
    qCInfo( lcUi ) << qPrintable( objectName() ) << "opens every mini-app in the browser:" << qPrintable( browserReason() );
}

bool MiniAppViewController::webViewInUse() const
{
  return m_availability == MiniAppViewBackend::Availability::Available && !m_client.state().plugins().miniAppOpenInBrowser();
}

QString MiniAppViewController::browserReason() const
{
  if( webViewInUse() )
    return QString();
  switch( m_availability )
  {
  case MiniAppViewBackend::Availability::NoBackend:
    return QStringLiteral( "noBackend" );
  case MiniAppViewBackend::Availability::NoWebView2:
    return QStringLiteral( "noWebView2" );
  case MiniAppViewBackend::Availability::Available:
    break;
  }
  return QStringLiteral( "setting" ); // a view could be made: the rc chose the browser
}

void MiniAppViewController::registerHost( const QString& session_id, QObject* host )
{
  if( host != nullptr )
    m_hosts.insert( session_id, host );
}

void MiniAppViewController::unregisterHost( const QString& session_id, QObject* host )
{
  const auto it = m_hosts.constFind( session_id );
  if( it != m_hosts.constEnd() && ( it.value().isNull() || it.value() == host ) )
    m_hosts.remove( session_id );
}

QObject* MiniAppViewController::host( const QString& session_id ) const
{
  return m_hosts.value( session_id ).data();
}
