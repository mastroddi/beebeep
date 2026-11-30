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

#include "PluginSessionMirror.h"

#include "CoreClient.h"
#include "Log.h"

#include <chrono>

PluginSessionMirror::PluginSessionMirror( CoreClient& client, const QUuid& session_id, QObject* parent )
  : QQmlPropertyMap( this, parent ),
    m_client( client ),
    m_sessionId( session_id )
{
  setObjectName( QStringLiteral( "PluginSessionMirror" ) );
}

void PluginSessionMirror::apply( const QVariantMap& state )
{
  QVariantHash changed;
  for( auto it = state.cbegin(); it != state.cend(); ++it )
  {
    const auto applied = m_applied.constFind( it.key() );
    if( applied == m_applied.cend() || *applied != it.value() )
      changed.insert( it.key(), it.value() );
  }
  // One insert, but QQmlPropertyMap still tells each key as it writes it, in no promised order: a handler on one key
  // may read another of this publication still old.
  if( !changed.isEmpty() )
    insert( changed );
  for( auto it = m_applied.cbegin(); it != m_applied.cend(); ++it )
  {
    if( !state.contains( it.key() ) )
      clear( it.key() ); // a property map cannot lose a property: it reads undefined
  }
  m_applied = state;
}

QString PluginSessionMirror::invoke( const QString& name, const QVariantList& args )
{
  const QString request_id = QUuid::createUuid().toString( QUuid::WithoutBraces );
  m_client.askInvokeSession( m_sessionId, name, args, this, [ this, request_id, name ]( const PluginInvokeResult& result )
  {
    emit invokeFinished( request_id, name, result.ok, result.value, result.refusal );
  } );
  return request_id;
}

qint64 PluginSessionMirror::monotonicMsecs() const
{
  return std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count();
}

QVariant PluginSessionMirror::updateValue( const QString& key, const QVariant& input )
{
  Q_UNUSED( input )
  qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refused a write of" << qPrintable( key ) << "from QML: the session's state is Core's, changed through invoke()";
  return m_applied.value( key );
}
