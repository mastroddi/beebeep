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


#include "ExternalPluginEndpoint.h"
#include "ExternalAppLauncherInterface.h"
#include "Log.h"
#include "PluginBridgeServer.h"
#include "PluginBridgeToken.h"

#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QStandardPaths>

const char* const ExternalPluginEndpoint::c_tokenVariable = "BEEBEEP_PLUGIN_TOKEN";
const char* const ExternalPluginEndpoint::c_endpointVariable = "BEEBEEP_PLUGIN_ENDPOINT";
const char* const ExternalPluginEndpoint::c_sessionVariable = "BEEBEEP_PLUGIN_SESSION";
const char* const ExternalPluginEndpoint::c_modeVariable = "BEEBEEP_PLUGIN_MODE";

ExternalPluginEndpoint::ExternalPluginEndpoint( const QUuid& session_id, const PluginManifestFile& manifest, const QString& folder_path, const PluginMode& mode,
                                                PluginHostInterface* host, PluginBridgeServer& server, ExternalAppLauncherInterface& launcher, QObject* parent )
 : BridgeSessionEndpoint( session_id, manifest.id(), manifest.name(), mode, host, server, parent ),
   m_manifest( manifest ),
   m_folderPath( folder_path ),
   m_launcher( launcher )
{
  setObjectName( QStringLiteral( "ExternalPluginEndpoint" ) );
}

void ExternalPluginEndpoint::open()
{
  const QString program = resolveProgram();
  if( !server().ensureListening() || program.isEmpty() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot launch" << m_manifest.id() << "--"
                           << ( program.isEmpty() ? "its program was not found: " + m_manifest.launch().value( 0 ) : QStringLiteral( "the bridge is not listening" ) );
    server().countLaunch( false );
    appUnavailable( true );
    return;
  }

  QStringList arguments;
  for( qsizetype index = 1; index < m_manifest.launch().size(); ++index )
    arguments.append( substitute( m_manifest.launch().at( index ) ) );

  // The token lives here just long enough to be put in the environment: the bridge keeps its digest alone.
  QByteArray token = expectToken( server().config().bridgeTokenSecs * 1000 );
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  environment.insert( QLatin1String( c_tokenVariable ), QString::fromLatin1( token ) );
  environment.insert( QLatin1String( c_endpointVariable ), server().endpoint() );
  environment.insert( QLatin1String( c_sessionVariable ), sessionId().toString( QUuid::WithoutBraces ) );
  environment.insert( QLatin1String( c_modeVariable ), mode().id );
  PluginBridgeToken::wipe( token );

  const bool started = m_launcher.launch( program, arguments, environment, m_folderPath );
  environment.remove( QLatin1String( c_tokenVariable ) );
  server().countLaunch( started );
  if( !started )
  {
    appUnavailable( true );
    return;
  }
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "launched" << program << "for session" << qPrintable( sessionId().toString( QUuid::WithoutBraces ) );
}

QString ExternalPluginEndpoint::unavailableText( bool never_came ) const
{
  const QString name = m_manifest.name();
  if( never_came )
    return mode().persistent ? tr( "%1 could not be started. The session is paused: resume it to try again." ).arg( name )
                             : tr( "%1 could not be started. The session ends for everyone." ).arg( name );
  return mode().persistent ? tr( "%1 closed: its app quit. The session is paused: resume it to go on." ).arg( name )
                           : tr( "%1 closed: the session ends for everyone." ).arg( name );
}

QString ExternalPluginEndpoint::resolveProgram() const
{
  const QString program = substitute( m_manifest.launch().value( 0 ) );
  if( program.isEmpty() )
    return QString();
  if( QFileInfo( program ).isAbsolute() )
    return program;
  if( program.contains( QLatin1Char( '/' ) ) || program.contains( QLatin1Char( '\\' ) ) )
    return QDir( m_folderPath ).absoluteFilePath( program );
  return QStandardPaths::findExecutable( program ); // a bare name: PATH, as a shell would
}

QString ExternalPluginEndpoint::substitute( QString argument ) const
{
  argument.replace( QStringLiteral( "%ENDPOINT%" ), server().endpoint() );
  argument.replace( QStringLiteral( "%SESSION%" ), sessionId().toString( QUuid::WithoutBraces ) );
  argument.replace( QStringLiteral( "%MODE%" ), mode().id );
  argument.replace( QStringLiteral( "%PLUGIN_DIR%" ), m_folderPath );
  return argument;
}
