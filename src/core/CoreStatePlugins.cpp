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


#include "CoreStatePlugins.h"
#include "Core.h"
#if defined( BEEBEEP_USE_MINI_APPS )
#include "MiniAppPlugin.h"
#endif
#include "PluginHost.h"
#include "PluginInterface.h"

#include <algorithm>

CoreStatePlugins CoreStatePlugins::fromCore( const Core& core )
{
  CoreStatePlugins plugins;
  const PluginHost& host = core.pluginHost();
  plugins.m_readAt.start();
  const QList<PluginSession> sessions = host.sessions();
  plugins.m_sessions.reserve( sessions.size() );
  for( PluginSession session : sessions )
  {
    session.nextSequence = 0;
    if( host.canStartWithAccepted( session.sessionId ) )
      plugins.m_startableWithAccepted.insert( session.sessionId );
    const qint64 elapsed = host.sessionElapsedMsecs( session.sessionId );
    if( elapsed >= 0 )
    {
      Running running;
      running.elapsedMsecs = elapsed;
      running.canMute = host.canMuteSession( session.sessionId );
      running.muted = host.isSessionMuted( session.sessionId );
      running.capturingScreen = host.isCapturingScreen( session.sessionId );
      running.resumeOfferedTo = host.resumeOfferedTo( session.sessionId );
      running.options = host.sessionOptions( session.sessionId );
      running.state = host.sessionState( session.sessionId );
      running.stateHasObjects = host.sessionStateHasObjects( session.sessionId );
      for( const PluginSessionOption& option : std::as_const( running.options ) )
      {
        if( host.isSessionOptionOn( session.sessionId, option.id ) )
          running.optionsOn.insert( option.id );
      }
      plugins.m_running.insert( session.sessionId, std::move( running ) );
    }
    plugins.m_sessions.insert( session.sessionId, session );
  }
  plugins.m_ringingInvitations = host.ringingInvitations();
  const QList<PluginInterface*> loaded = host.plugins();
  for( const PluginInterface* plugin : loaded )
  {
    PluginManifest manifest = plugin->manifest();
    const QString plugin_id = manifest.id;
    plugins.m_pluginOrder.append( plugin_id );
#if defined( BEEBEEP_USE_MINI_APPS )
    if( const auto* bundle = dynamic_cast<const MiniAppPlugin*>( plugin ) )
      plugins.m_bundles.insert( plugin_id, bundle->info() );
#endif
    if( const QString origin = host.pluginOrigin( plugin_id ); !origin.isEmpty() )
      plugins.m_origins.insert( plugin_id, origin );
    if( host.isPluginSigned( plugin_id ) )
      plugins.m_signed.insert( plugin_id );
    if( host.isInstalledFromFile( plugin_id ) )
      plugins.m_installedFromFile.insert( plugin_id );
    if( host.hasActiveLiveSession( plugin_id ) )
      plugins.m_activeLivePlugins.insert( plugin_id );
    plugins.m_manifests.insert( plugin_id, std::move( manifest ) );
  }
  for( const PluginInterface* plugin : host.turnedOffPlugins() )
  {
    const QString plugin_id = plugin->manifest().id;
#if defined( BEEBEEP_USE_MINI_APPS )
    if( const auto* bundle = dynamic_cast<const MiniAppPlugin*>( plugin ) )
      plugins.m_bundles.insert( plugin_id, bundle->info() );
#endif
    if( const QString origin = host.pluginOrigin( plugin_id ); !origin.isEmpty() )
      plugins.m_origins.insert( plugin_id, origin );
    if( host.isPluginSigned( plugin_id ) )
      plugins.m_signed.insert( plugin_id );
    if( host.isInstalledFromFile( plugin_id ) )
      plugins.m_installedFromFile.insert( plugin_id );
    plugins.m_turnedOff.append( plugin->manifest() );
  }
  plugins.m_policy = host.policy();
  plugins.m_gamesTurnedOff = host.areGamesTurnedOff();
  plugins.m_miniAppOpenInBrowser = host.config().miniAppOpenInBrowser != 0;
  plugins.m_loadNotices = host.loadNotices();
  for( const PluginLoadNotice& notice : std::as_const( plugins.m_loadNotices ) )
  {
    if( host.isRemovableFolder( notice.path ) )
      plugins.m_removableNoticeFolders.insert( notice.path );
  }
  return plugins;
}

PluginSession CoreStatePlugins::session( const QUuid& session_id ) const
{
  return m_sessions.value( session_id );
}

QList<PluginSession> CoreStatePlugins::sessions() const
{
  QList<PluginSession> records = m_sessions.values();
  // A fixed tie-break: two records changed in one rebuild keep one order, whatever the hash's.
  std::ranges::sort( records, []( const PluginSession& a, const PluginSession& b )
  {
    if( a.updatedAtMsecs != b.updatedAtMsecs )
      return a.updatedAtMsecs > b.updatedAtMsecs;
    return a.sessionId < b.sessionId;
  } );
  return records;
}

std::optional<PluginManifest> CoreStatePlugins::findManifest( const QString& plugin_id ) const
{
  const auto it = m_manifests.constFind( plugin_id );
  if( it == m_manifests.cend() )
    return std::nullopt;
  return it.value();
}

QList<PluginManifest> CoreStatePlugins::manifests() const
{
  QList<PluginManifest> list;
  list.reserve( m_pluginOrder.size() );
  for( const QString& plugin_id : m_pluginOrder )
    list.append( m_manifests.value( plugin_id ) );
  return list;
}

QList<PluginManifest> CoreStatePlugins::turnedOffManifests() const
{
  return m_turnedOff;
}

std::optional<PluginManifest> CoreStatePlugins::findTurnedOffManifest( const QString& plugin_id ) const
{
  for( const PluginManifest& manifest : m_turnedOff )
  {
    if( manifest.id == plugin_id )
      return manifest;
  }
  return std::nullopt;
}

bool CoreStatePlugins::isBundle( const QString& plugin_id ) const
{
  return m_bundles.contains( plugin_id );
}

MiniAppInfo CoreStatePlugins::miniAppInfo( const QString& plugin_id ) const
{
  return m_bundles.value( plugin_id );
}

QString CoreStatePlugins::pluginOrigin( const QString& plugin_id ) const
{
  return m_origins.value( plugin_id );
}

bool CoreStatePlugins::isPluginSigned( const QString& plugin_id ) const
{
  return m_signed.contains( plugin_id );
}

bool CoreStatePlugins::isInstalledFromFile( const QString& plugin_id ) const
{
  return m_installedFromFile.contains( plugin_id );
}

bool CoreStatePlugins::isRemovableNoticeFolder( const QString& path ) const
{
  return m_removableNoticeFolders.contains( path );
}

bool CoreStatePlugins::canStartWithAccepted( const QUuid& session_id ) const
{
  return m_startableWithAccepted.contains( session_id );
}

bool CoreStatePlugins::isInvitationSuppressed( const PluginInvitation& invitation ) const
{
  return m_policy.suppressesInvitation( invitation.category, findManifest( invitation.pluginId ).has_value() );
}

bool CoreStatePlugins::hasActiveLiveSession( const QString& plugin_id ) const
{
  return m_activeLivePlugins.contains( plugin_id );
}

bool CoreStatePlugins::isRunning( const QUuid& session_id ) const
{
  return m_running.contains( session_id );
}

qint64 CoreStatePlugins::sessionElapsedMsecs( const QUuid& session_id ) const
{
  const auto it = m_running.constFind( session_id );
  if( it == m_running.cend() )
    return -1;
  return it->elapsedMsecs + ( m_readAt.isValid() ? m_readAt.elapsed() : 0 );
}

bool CoreStatePlugins::canMuteSession( const QUuid& session_id ) const
{
  return m_running.value( session_id ).canMute;
}

bool CoreStatePlugins::isSessionMuted( const QUuid& session_id ) const
{
  return m_running.value( session_id ).muted;
}

QList<PluginSessionOption> CoreStatePlugins::sessionOptions( const QUuid& session_id ) const
{
  return m_running.value( session_id ).options;
}

bool CoreStatePlugins::isSessionOptionOn( const QUuid& session_id, const QString& option_id ) const
{
  return m_running.value( session_id ).optionsOn.contains( option_id );
}

bool CoreStatePlugins::isCapturingScreen( const QUuid& session_id ) const
{
  return m_running.value( session_id ).capturingScreen;
}

QList<QUuid> CoreStatePlugins::resumeOfferedTo( const QUuid& session_id ) const
{
  return m_running.value( session_id ).resumeOfferedTo;
}

QVariantMap CoreStatePlugins::sessionState( const QUuid& session_id ) const
{
  return m_running.value( session_id ).state;
}

bool CoreStatePlugins::sessionStateHasObjects( const QUuid& session_id ) const
{
  return m_running.value( session_id ).stateHasObjects;
}

QStringList CoreStatePlugins::differences( const CoreStatePlugins& whole ) const
{
  // updatedAtMsecs moves with a send, and a running session's length with time: neither is a change a signal owes.
  const auto without_moving = []( QHash<QUuid, PluginSession> sessions )
  {
    for( PluginSession& session : sessions )
      session.updatedAtMsecs = 0;
    return sessions;
  };
  QStringList differences;
  if( without_moving( m_sessions ) != without_moving( whole.m_sessions ) )
    differences.append( QStringLiteral( "sessions" ) );
  if( m_manifests != whole.m_manifests || m_pluginOrder != whole.m_pluginOrder || m_turnedOff != whole.m_turnedOff || m_bundles != whole.m_bundles || m_origins != whole.m_origins
      || m_signed != whole.m_signed || m_installedFromFile != whole.m_installedFromFile )
    differences.append( QStringLiteral( "manifests" ) );
  if( m_policy != whole.m_policy || m_gamesTurnedOff != whole.m_gamesTurnedOff || m_miniAppOpenInBrowser != whole.m_miniAppOpenInBrowser )
    differences.append( QStringLiteral( "policy" ) );
  if( m_loadNotices != whole.m_loadNotices || m_removableNoticeFolders != whole.m_removableNoticeFolders )
    differences.append( QStringLiteral( "loadNotices" ) );
  if( m_startableWithAccepted != whole.m_startableWithAccepted || m_activeLivePlugins != whole.m_activeLivePlugins )
    differences.append( QStringLiteral( "verdicts" ) );
  if( m_running != whole.m_running )
    differences.append( QStringLiteral( "running" ) );
  return differences;
}

bool CoreStatePlugins::Running::operator==( const Running& other ) const
{
  return canMute == other.canMute && muted == other.muted && capturingScreen == other.capturingScreen && resumeOfferedTo == other.resumeOfferedTo && optionsOn == other.optionsOn && options == other.options
         && state == other.state && stateHasObjects == other.stateHasObjects;
}
