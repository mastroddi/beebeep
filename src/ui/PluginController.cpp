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


#include "PluginController.h"
#if defined( BEEBEEP_USE_MINI_APPS )
#include "MiniAppInstaller.h"
#endif
#include "MiniAppViewController.h"
#include "SessionScreenPlacement.h"
#include "CoreClient.h"
#include "MiniAppIcon.h"
#include "MiniAppIconProvider.h"
#include "MiniAppScreenshotProvider.h"
#include "PickedFile.h"
#include "PluginInviteCandidate.h"
#include "PluginInviteOutcome.h"
#include "PluginLoadNotice.h"
#include "PluginManifestFile.h"
#include "PluginSession.h"
#include "PluginGuiPartLink.h"
#include "PluginInterface.h"
#include "PluginSessionMirror.h"
#include "PluginShownName.h"

#include <QFileInfo>
#include <QIcon>
#include <QPixmap>
#include <QQmlEngine>
#include <QWindow>

namespace
{

QString categoryWord( PluginManifest::Category category )
{
  return PluginManifestFile::categoryName( category );
}

/**
 * The plugin's manifest as the interface reads it: a mode the policy removes (PluginPolicy::allowsMode()) is not listed.
 * soloModes and groupModes are what Apps offers: the modes played alone (Play) and the ones this build offers
 * to play with others (Play with...).
 */
QVariantMap manifestMap( const PluginManifest& manifest, const CoreStatePlugins& plugins )
{
  const PluginPolicy& policy = plugins.policy();
  QVariantList modes;
  QVariantList solo_modes;
  QVariantList group_modes;
  for( const PluginMode& mode : manifest.modes )
  {
    if( !policy.allowsMode( mode ) )
      continue;
    const bool solo = SmartPluginInvitePolicy::isSoloMode( mode );
    const QVariantMap mode_map{
      { QStringLiteral( "id" ), mode.id },
      { QStringLiteral( "name" ), mode.name },
      { QStringLiteral( "pace" ), static_cast<int>( mode.pace ) },
      { QStringLiteral( "isLive" ), SmartPluginInvitePolicy::isLiveMode( mode ) },
      { QStringLiteral( "minPlayers" ), mode.minPlayers },
      { QStringLiteral( "maxPlayers" ), mode.maxPlayers },
      { QStringLiteral( "persistent" ), mode.persistent },
      { QStringLiteral( "rings" ), mode.rings },
      { QStringLiteral( "headerAction" ), mode.headerAction },
      { QStringLiteral( "inChatMenu" ), mode.inChatMenu },
      { QStringLiteral( "iconName" ), mode.iconName },
      { QStringLiteral( "needsMicrophone" ), mode.needsMicrophone },
      { QStringLiteral( "offeredHere" ), mode.offeredHere },
      { QStringLiteral( "capturesScreen" ), mode.capturesScreen },
      { QStringLiteral( "solo" ), solo },
    };
    modes.append( mode_map );
    if( solo )
      solo_modes.append( mode_map );
    else if( mode.offeredHere )
      group_modes.append( mode_map );
  }
  // What a mini app's manifest says of it for a person: the info card's; empty for any other plugin.
  const MiniAppInfo info = plugins.miniAppInfo( manifest.id );
  const bool turned_off = plugins.findTurnedOffManifest( manifest.id ).has_value();
  return {
    { QStringLiteral( "id" ), manifest.id },
    { QStringLiteral( "name" ), manifest.name },
    { QStringLiteral( "listName" ), PluginShownName::inList( manifest.id, manifest.name ) },
    { QStringLiteral( "version" ), static_cast<int>( manifest.version ) },
    { QStringLiteral( "category" ), categoryWord( manifest.category ) },
    { QStringLiteral( "bundle" ), plugins.isBundle( manifest.id ) },
    { QStringLiteral( "storeUrl" ), manifest.storeUrl },
    { QStringLiteral( "description" ), info.description },
    { QStringLiteral( "authorName" ), info.authorName },
    { QStringLiteral( "authorUrl" ), info.authorUrl },
    { QStringLiteral( "homepage" ), info.homepage },
    { QStringLiteral( "license" ), info.license },
    { QStringLiteral( "released" ), info.released.isValid() ? info.released.toString( Qt::ISODate ) : QString() },
    { QStringLiteral( "hasIcon" ), !info.iconPng.isEmpty() },
    // Empty: the caller shows the category's icon.
    { QStringLiteral( "iconUrl" ), info.iconPng.isEmpty() ? QString() : MiniAppIconProvider::url( manifest.id, manifest.version ).toString() },
    { QStringLiteral( "hasScreenshot" ), !info.screenshotPath.isEmpty() },
    { QStringLiteral( "screenshotUrl" ), info.screenshotPath.isEmpty() ? QString() : MiniAppScreenshotProvider::url( manifest.id, manifest.version ).toString() },
    { QStringLiteral( "installedFromFile" ), plugins.isInstalledFromFile( manifest.id ) },
    { QStringLiteral( "uninstallable" ), plugins.isInstalledFromFile( manifest.id ) && plugins.isBundle( manifest.id ) && !turned_off },
    // Only a Mini App: a plugin built into BeeBEEP (the call) has no switch.
    { QStringLiteral( "canTurnOff" ), plugins.isBundle( manifest.id ) },
    { QStringLiteral( "turnedOff" ), turned_off },
    { QStringLiteral( "signed" ), plugins.isPluginSigned( manifest.id ) },
    { QStringLiteral( "screenshotCaption" ), info.screenshotCaption },
    { QStringLiteral( "hasSessionScreen" ), !manifest.sessionScreenUrl.isEmpty() },
    { QStringLiteral( "modes" ), modes },
    { QStringLiteral( "soloModes" ), solo_modes },
    { QStringLiteral( "groupModes" ), group_modes },
  };
}

}

PluginController::PluginController( CoreClient& client, QObject* parent )
 : QObject( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "PluginController" ) );

  connect( &m_client, &CoreClient::registryChanged, this, &PluginController::pluginsChanged );
  connect( &m_client, &CoreClient::registryChanged, this, &PluginController::sessionsChanged ); // what a session may do depends on its plugin being here
  connect( &m_client, &CoreClient::loadNoticeAdded, this, &PluginController::loadNoticesChanged );
  connect( &m_client, &CoreClient::loadNoticesRemoved, this, &PluginController::loadNoticesChanged );
  connect( &m_client, &CoreClient::sessionStarted, this, [ this ]( const PluginSession& session )
  {
    syncMirrors(); // before the screen opens: it binds to the mirror at once
    createGuiPart( session );
    emit sessionsChanged();
    emit sessionStarted( session.sessionId.toString( QUuid::WithoutBraces ) );
  } );
  connect( &m_client, &CoreClient::sessionEnded, this, [ this ]( const QUuid& session_id )
  {
    dropGuiPart( session_id );
    syncMirrors();
    emit sessionsChanged();
  } );
  connect( &m_client, &CoreClient::sessionSuspended, this, [ this ]( const QUuid& session_id )
  {
    dropGuiPart( session_id );
    syncMirrors();
    emit sessionsChanged();
  } );
  connect( &m_client, &CoreClient::stateReplaced, this, &PluginController::syncMirrors );
  connect( &m_client, &CoreClient::guiPartMessage, this, [ this ]( const QUuid& session_id, const QVariant& value )
  {
    const auto it = m_guiParts.constFind( session_id );
    if( it != m_guiParts.cend() )
      it->link->deliver( value );
  } );
  connect( &m_client, &CoreClient::invitingStarted, this, &PluginController::sessionsChanged ); // the console's invitations too
  connect( &m_client, &CoreClient::inviteReceived, this, &PluginController::sessionsChanged ); // one waiting for our answer is in progress
  connect( &m_client, &CoreClient::inviteAnswered, this, &PluginController::sessionsChanged );
  connect( &m_client, &CoreClient::participantPresenceChanged, this, &PluginController::sessionsChanged ); // a live table's explicit start needs everybody online
  m_client.setMakesGuiParts( true );
}

PluginController::~PluginController()
{
  m_client.setMakesGuiParts( false );
  const QList<QUuid> session_ids = m_guiParts.keys();
  for( const QUuid& session_id : session_ids )
    dropGuiPart( session_id );
}

QVariantList PluginController::plugins() const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  QVariantList list;
  for( const PluginManifest& manifest : plugins.manifests() )
    list.append( manifestMap( manifest, plugins ) );
  return list;
}

QVariantList PluginController::chatMenuApps() const
{
  QVariantList apps;
  for( const QVariant& entry : sortedForList( plugins() ) )
  {
    const QVariantMap plugin = entry.toMap();
    for( const QVariant& solo_mode : plugin.value( QStringLiteral( "soloModes" ) ).toList() )
    {
      const QVariantMap mode = solo_mode.toMap();
      if( !mode.value( QStringLiteral( "inChatMenu" ) ).toBool() )
        continue;
      apps.append( QVariantMap{
        { QStringLiteral( "id" ), plugin.value( QStringLiteral( "id" ) ) },
        { QStringLiteral( "modeId" ), mode.value( QStringLiteral( "id" ) ) },
        { QStringLiteral( "name" ), plugin.value( QStringLiteral( "listName" ) ) },
        { QStringLiteral( "icon" ), plugin.value( QStringLiteral( "category" ) ).toString() == QLatin1String( "game" ) ? QStringLiteral( "ball" ) : QStringLiteral( "settings" ) },
        { QStringLiteral( "iconUrl" ), plugin.value( QStringLiteral( "iconUrl" ) ) },
      } );
      break; // one row for each app: its first
    }
  }
  return apps;
}

QVariantList PluginController::turnedOffPlugins() const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  QVariantList list;
  for( const PluginManifest& manifest : plugins.turnedOffManifests() )
    list.append( manifestMap( manifest, plugins ) );
  return list;
}

QVariantList PluginController::sortedForList( const QVariantList& plugins ) const
{
  return PluginShownName::sortedForList( plugins, QStringLiteral( "listName" ) );
}

bool PluginController::isEmpty() const
{
  return m_client.state().plugins().manifests().isEmpty();
}

bool PluginController::miniAppsAllowed() const
{
  const PluginPolicy& policy = m_client.state().plugins().policy();
  return policy.allows( PluginManifest::Category::Game ) || policy.allows( PluginManifest::Category::Utility );
}

bool PluginController::hasGamesSwitch() const
{
  const PluginPolicy& policy = m_client.state().plugins().policy();
  // What somebody above the person turned off is not shown at all, never greyed; games the administrator wants on keep the row, locked.
  return policy.enabled && ( policy.gamesDecider == PluginPolicy::GamesDecider::Person || policy.allows( PluginManifest::Category::Game ) );
}

bool PluginController::gamesSwitchLocked() const
{
  return m_client.state().plugins().policy().gamesDecider != PluginPolicy::GamesDecider::Person;
}

bool PluginController::gamesOn() const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  return plugins.policy().allows( PluginManifest::Category::Game ) && !plugins.areGamesTurnedOff();
}

int PluginController::gamesUnderWay() const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  int count = 0;
  for( const PluginSession& session : plugins.sessions() )
  {
    const std::optional<PluginManifest> manifest = session.isEnded() ? std::nullopt : plugins.findManifest( session.pluginId );
    if( manifest && manifest->category == PluginManifest::Category::Game )
      ++count;
  }
  return count;
}

QVariantMap PluginController::plugin( const QString& plugin_id ) const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  std::optional<PluginManifest> manifest = plugins.findManifest( plugin_id );
  if( !manifest )
    manifest = plugins.findTurnedOffManifest( plugin_id ); // its card, to turn it on again
  return manifest ? manifestMap( *manifest, plugins ) : QVariantMap();
}

void PluginController::applyMiniAppIcon( QWindow* p_window, const QString& plugin_id ) const
{
  if( p_window == nullptr )
    return;
  // At the bundle's own 256: the windowing system scales it down for a title bar or a taskbar button.
  const QImage icon = MiniAppIcon::fromPng( m_client.state().plugins().miniAppInfo( plugin_id ).iconPng, MiniAppIcon::c_side );
  p_window->setIcon( icon.isNull() ? QIcon() : QIcon( QPixmap::fromImage( icon ) ) ); // a null icon: the application's
}

void PluginController::requestInvitableUsers( const QString& plugin_id, const QString& mode_id )
{
  m_client.askInvitableUsers( plugin_id, mode_id, this, [ this, plugin_id, mode_id ]( const QList<PluginInviteCandidate>& candidates )
  {
    emit invitableUsersReady( plugin_id, mode_id, candidatesList( plugin_id, candidates ) );
  } );
}

QVariantList PluginController::candidatesList( const QString& plugin_id, const QList<PluginInviteCandidate>& candidates ) const
{
  const CoreState& state = m_client.state();
  const std::optional<PluginManifest> manifest = state.plugins().findManifest( plugin_id );
  const QString plugin_name = manifest ? manifest->name : plugin_id;
  const bool is_game = manifest && manifest->category == PluginManifest::Category::Game;
  QVariantList list;
  for( const PluginInviteCandidate& candidate : candidates )
  {
    const User user = state.users().findUserByUuid( candidate.userId );
    if( !user.isValid() )
      continue;
    const QDateTime avatar_modified = user.avatar().lastModified();
    const QString reason = candidate.verdict == SmartPluginInvitePolicy::Verdict::InLiveSession && manifest
                           ? liveSessionBusyText( state.plugins(), plugin_id ) : QString();
    list.append( QVariantMap{
      { QStringLiteral( "userId" ), static_cast<qulonglong>( user.id() ) },
      { QStringLiteral( "displayName" ), user.profile().displayName() },
      { QStringLiteral( "colorHex" ), user.profile().color() },
      { QStringLiteral( "avatarVersion" ), avatar_modified.isValid() ? avatar_modified.toMSecsSinceEpoch() : qint64( 0 ) },
      { QStringLiteral( "isOnline" ), user.status() == User::Online },
      { QStringLiteral( "verdict" ), SmartPluginInvitePolicy::verdictName( candidate.verdict ) },
      { QStringLiteral( "invitable" ), candidate.isInvitable() },
      // Not a contact yet, and picking them adds them ("add and go on"): the row says so, and stays pickable.
      { QStringLiteral( "becomesContact" ), candidate.isInvitable() && !state.users().facts( user.id() ).effectiveContact },
      { QStringLiteral( "reasonText" ), reason.isEmpty() ? reasonText( candidate.verdict, plugin_name, is_game ) : reason },
    } );
  }
  return list;
}

void PluginController::invite( const QString& plugin_id, const QString& mode_id, const QVariantList& user_ids )
{
  QList<QUuid> invitees;
  for( const QVariant& user_id : user_ids )
  {
    const User user = m_client.state().users().findUser( static_cast<VNumber>( user_id.toULongLong() ) );
    if( user.isValid() )
      invitees.append( user.privateUuid() );
  }
  m_client.startInviting( plugin_id, mode_id, invitees, this, [ this, plugin_id, mode_id ]( const PluginInviteOutcome& outcome )
  {
    emit inviteFinished( plugin_id, mode_id, reportInviteOutcome( plugin_id, outcome ) );
  } );
}

QVariantMap PluginController::reportInviteOutcome( const QString& plugin_id, const PluginInviteOutcome& outcome )
{
  const CoreState& state = m_client.state();
  const std::optional<PluginManifest> manifest = state.plugins().findManifest( plugin_id );
  const QString plugin_name = manifest ? manifest->name : plugin_id;
  const bool is_game = manifest && manifest->category == PluginManifest::Category::Game;
  QVariantList invited;
  for( const QUuid& uuid : outcome.invited )
    invited.append( static_cast<qulonglong>( state.users().findUserByUuid( uuid ).id() ) );
  QVariantList refused;
  for( const PluginInviteCandidate& candidate : outcome.refused )
  {
    const User user = state.users().findUserByUuid( candidate.userId );
    refused.append( QVariantMap{
      { QStringLiteral( "userId" ), static_cast<qulonglong>( user.id() ) },
      { QStringLiteral( "displayName" ), user.profile().displayName() },
      { QStringLiteral( "reasonText" ), reasonText( candidate.verdict, plugin_name, is_game ) },
    } );
  }
  if( outcome.isValid() )
    emit sessionsChanged();
  QStringList notices;
  if( const QString added = addedAsContactsText( state.users(), outcome ); !added.isEmpty() )
    notices.append( added );
  if( !refused.isEmpty() )
  {
    QStringList lines;
    for( const QVariant& entry : std::as_const( refused ) )
    {
      const QVariantMap map = entry.toMap();
      lines.append( tr( "%1: %2", "who could not be invited: why" ).arg( map.value( QStringLiteral( "displayName" ) ).toString(), map.value( QStringLiteral( "reasonText" ) ).toString() ) );
    }
    notices.append( tr( "Could not invite %1" ).arg( lines.join( QStringLiteral( "; " ) ) ) );
  }
  if( !notices.isEmpty() )
    emit noticeRequested( notices.join( u'\n' ) );
  return {
    { QStringLiteral( "sessionId" ), outcome.isValid() ? outcome.sessionId.toString( QUuid::WithoutBraces ) : QString() },
    { QStringLiteral( "invited" ), invited },
    { QStringLiteral( "refused" ), refused },
  };
}

QVariantList PluginController::sessions() const
{
  QVariantList list;
  for( const PluginSession& record : m_client.state().plugins().sessions() )
  {
    if( !record.isEnded() )
      list.append( sessionMap( record ) );
  }
  return list;
}

QVariantList PluginController::sessionsForChat( VNumber chat_id ) const
{
  QVariantList list;
  for( const QVariant& session : sessions() )
  {
    if( static_cast<VNumber>( session.toMap().value( QStringLiteral( "chatId" ) ).toULongLong() ) == chat_id )
      list.append( session );
  }
  return list;
}

QVariantMap PluginController::session( const QString& session_id ) const
{
  const PluginSession record = m_client.state().plugins().session( QUuid::fromString( session_id ) );
  return record.isValid() ? sessionMap( record ) : QVariantMap();
}

void PluginController::playAlone( const QString& plugin_id, const QString& mode_id, VNumber chat_id )
{
  // Before the session is there: its screen opens on sessionStarted(), and reads it.
  if( chat_id == ID_INVALID )
    m_openedFromChat.remove( plugin_id );
  else
    m_openedFromChat.insert( plugin_id, chat_id );
  m_client.playAlone( plugin_id, mode_id, this, [ this, plugin_id ]( std::pair<QUuid, bool> answer )
  {
    const auto [ session_id, already_running ] = answer;
    if( already_running )
    {
      emit openSessionRequested( session_id.toString( QUuid::WithoutBraces ) );
      return;
    }
    if( session_id.isNull() )
    {
      const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( plugin_id );
      //: %1 is the game that could not be opened.
      emit noticeRequested( tr( "Could not open %1" ).arg( manifest ? manifest->name : plugin_id ) );
    }
    // New or resumed: its screen opened on sessionStarted(), a signal of the same turn.
  } );
}

void PluginController::startWithAccepted( const QString& session_id )
{
  m_client.startWithAccepted( QUuid::fromString( session_id ) );
}

void PluginController::endSession( const QString& session_id )
{
  m_client.endSession( QUuid::fromString( session_id ) );
}

void PluginController::suspendSession( const QString& session_id )
{
  m_client.suspendSession( QUuid::fromString( session_id ) );
}

void PluginController::resumeSession( const QString& session_id, bool over_its_chat )
{
  const PluginSession record = m_client.state().plugins().session( QUuid::fromString( session_id ) );
  if( !over_its_chat && record.isValid() && record.state == PluginSessionState::Suspended )
    m_openedFromChat.remove( record.pluginId );
  m_client.resumeSession( QUuid::fromString( session_id ) );
}

void PluginController::requestOpenSession( const QString& session_id )
{
  emit openSessionRequested( session_id );
}

QUrl PluginController::sessionScreenUrl( const QString& session_id ) const
{
  const QUuid id = QUuid::fromString( session_id );
  const CoreStatePlugins& plugins = m_client.state().plugins();
  const PluginSession record = plugins.session( id );
  const std::optional<PluginManifest> manifest = record.isValid() ? plugins.findManifest( record.pluginId ) : std::nullopt;
  // The side that shares its screen opens no screen of the session: its bar is its screen, and a window would only
  // stand on what it shares.
  if( !manifest || plugins.isCapturingScreen( id ) )
    return QUrl();
  return QUrl( manifest->sessionScreenUrl );
}

QString PluginController::sessionScreenPlacement( const QString& session_id ) const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  const PluginSession record = plugins.session( QUuid::fromString( session_id ) );
  const std::optional<PluginManifest> manifest = record.isValid() ? plugins.findManifest( record.pluginId ) : std::nullopt;
  if( !manifest )
    return SessionScreenPlacement::placementName( SessionScreenPlacement::Placement::Stack );
  const bool is_bundle = plugins.isBundle( manifest->id );
  const bool web_view_in_use = mp_miniAppView != nullptr && mp_miniAppView->webViewInUse();
  return SessionScreenPlacement::placementName(
    SessionScreenPlacement::place( SessionScreenPlacement::isPhone(), is_bundle, web_view_in_use, manifest->sessionScreenInOwnWindow ) );
}

QObject* PluginController::sessionScreenObject( const QString& session_id ) const
{
  const QUuid id = QUuid::fromString( session_id );
  if( const auto part = m_guiParts.constFind( id ); part != m_guiParts.cend() && part->object )
    return part->object.data();
  return m_mirrors.value( id );
}

void PluginController::syncMirrors()
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  for( auto it = m_mirrors.begin(); it != m_mirrors.end(); )
  {
    if( plugins.isRunning( it.key() ) )
    {
      ++it;
      continue;
    }
    dropGuiPart( it.key() );
    it.value()->deleteLater(); // a screen's binding may be the one reading it now
    it = m_mirrors.erase( it );
  }
  for( const PluginSession& session : plugins.sessions() )
  {
    const QVariantMap state = plugins.sessionState( session.sessionId );
    if( state.isEmpty() && !plugins.sessionStateHasObjects( session.sessionId ) )
      continue;
    PluginSessionMirror*& mirror = m_mirrors[ session.sessionId ];
    if( mirror == nullptr )
    {
      mirror = new PluginSessionMirror( m_client, session.sessionId, this );
      QQmlEngine::setObjectOwnership( mirror, QQmlEngine::CppOwnership );
    }
    mirror->apply( state );
  }
}

void PluginController::createGuiPart( const PluginSession& session )
{
  const QUuid session_id = session.sessionId;
  if( m_guiParts.contains( session_id ) || !m_client.state().plugins().isRunning( session_id ) )
    return;
  m_client.askPluginInterface( session.pluginId, this, [ this, session_id, mode_id = session.modeId ]( PluginInterface* plugin )
  {
    // Gone meanwhile, or made already by an earlier start's answer: nothing to make.
    if( plugin == nullptr || m_guiParts.contains( session_id ) || !m_client.state().plugins().isRunning( session_id ) )
      return;
    GuiPart part;
    part.link = std::make_shared<PluginGuiPartLink>( m_client, session_id, m_mirrors.value( session_id ) );
    part.object = plugin->createGuiPart( session_id, mode_id, part.link.get() );
    if( !part.object )
      return;
    QQmlEngine::setObjectOwnership( part.object.data(), QQmlEngine::CppOwnership );
    m_guiParts.insert( session_id, std::move( part ) );
    emit sessionsChanged(); // a screen open already binds to the GUI part from now on
  } );
}

void PluginController::dropGuiPart( const QUuid& session_id )
{
  const auto it = m_guiParts.find( session_id );
  if( it == m_guiParts.end() )
    return;
  GuiPart part = std::move( it.value() );
  m_guiParts.erase( it );
  delete part.object.data(); // before its link: the part may still talk to it while it goes
}

QStringList PluginController::loadNotices() const
{
  QStringList lines;
  for( const PluginLoadNotice& notice : m_client.state().plugins().loadNotices() )
    lines.append( noticeLine( notice ) );
  return lines;
}

QString PluginController::noticeLine( const PluginLoadNotice& notice )
{
  // The interface's edge: the log and the console keep it in English and with the whole path, a person reads the folder's
  // name -- a phone's container path is four lines of nothing they can use.
  QString line = notice.text.translated();
  if( !notice.path.isEmpty() )
    line.replace( notice.path, QFileInfo( notice.path ).fileName() );
  return line;
}

QVariantList PluginController::loadNoticeItems() const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  QVariantList items;
  for( const PluginLoadNotice& notice : plugins.loadNotices() )
  {
    items.append( QVariantMap{ { QStringLiteral( "text" ), noticeLine( notice ) },
                               { QStringLiteral( "path" ), notice.path },
                               { QStringLiteral( "name" ), QFileInfo( notice.path ).fileName() },
                               { QStringLiteral( "uninstallable" ), mp_bundleInstaller != nullptr && plugins.isRemovableNoticeFolder( notice.path ) } } );
  }
  return items;
}

QString PluginController::addedAsContactsText( const CoreStateUsers& users, const PluginInviteOutcome& outcome )
{
  QStringList names;
  for( const QUuid& uuid : outcome.addedAsContacts )
    names.append( users.findUserByUuid( uuid ).profile().displayName() );
  if( names.isEmpty() )
    return QString();
  if( names.size() == 1 )
    //: The toast after a call, a screen share or an invitation made someone a contact first ("add and go on").
    return tr( "%1 is now one of your contacts" ).arg( names.first() );
  //: The same toast when an invitation added several people: %1 their names, comma-separated.
  return tr( "%1 are now your contacts" ).arg( names.join( QStringLiteral( ", " ) ) );
}

QString PluginController::reasonText( SmartPluginInvitePolicy::Verdict verdict, const QString& plugin_name, bool is_game )
{
  switch( verdict )
  {
  case SmartPluginInvitePolicy::Verdict::Invitable: return QString();
  case SmartPluginInvitePolicy::Verdict::InvitableCapabilityUnknown: return tr( "May not have %1" ).arg( plugin_name );
  case SmartPluginInvitePolicy::Verdict::NoCapability:
    //: A greyed line under a contact who cannot be invited to a game: %1 the game ("BeeChess").
    return is_game ? tr( "Does not have %1, or has games turned off" ).arg( plugin_name ) : tr( "Does not have %1" ).arg( plugin_name );
  //: An invitation picker's row, greyed: no connection has proved who this person is yet.
  case SmartPluginInvitePolicy::Verdict::ContactToVerify: return tr( "Once a connection proves it's really them" );
  case SmartPluginInvitePolicy::Verdict::Blocked: return tr( "Blocked" );
  //: %1 is the plugin that already runs a live session here.
  case SmartPluginInvitePolicy::Verdict::InLiveSession: return tr( "You are using %1: finish it first" ).arg( plugin_name );
  case SmartPluginInvitePolicy::Verdict::Offline:
  case SmartPluginInvitePolicy::Verdict::SendAsMissed: // reached later, as a missed one: what the picker says of it is the day's screen
    return tr( "Offline" );
  case SmartPluginInvitePolicy::Verdict::PathTooWeak: return tr( "The connection is too weak for this" );
  case SmartPluginInvitePolicy::Verdict::TooManyPending: return tr( "Too many invitations pending" );
  case SmartPluginInvitePolicy::Verdict::LegacyPeer: return tr( "Uses BeeBEEP 5.x" );
  case SmartPluginInvitePolicy::Verdict::NotOfferedHere: return tr( "Not available on this device" );
  case SmartPluginInvitePolicy::Verdict::KeyChangeUnconfirmed: return QString(); // the chat's bar says it, with its verbs
  case SmartPluginInvitePolicy::Verdict::NumVerdicts: break;
  }
  return QString();
}

QString PluginController::liveSessionBusyText( const CoreStatePlugins& plugins, const QString& plugin_id )
{
  const std::optional<PluginManifest> manifest = plugins.findManifest( plugin_id );
  if( !manifest )
    return QString();
  for( const PluginSession& record : plugins.sessions() )
  {
    if( record.state != PluginSessionState::Active || record.pluginId != plugin_id )
      continue;
    const PluginMode mode = manifest->mode( record.modeId );
    if( !SmartPluginInvitePolicy::isLiveMode( mode ) )
      continue;
    if( mode.rings )
      return tr( "You are already in a call" );
    if( manifest->category == PluginManifest::Category::Game )
      return tr( "You are already in a session" );
    //: %1 is the plugin that already runs a live session here.
    return tr( "You are using %1: finish it first" ).arg( manifest->name );
  }
  return QString();
}

QVariantMap PluginController::sessionMap( const PluginSession& record ) const
{
  const CoreState& state = m_client.state();
  const CoreStatePlugins& plugins = state.plugins();
  const std::optional<PluginManifest> found = plugins.findManifest( record.pluginId );
  const PluginManifest manifest = found.value_or( PluginManifest() );
  const PluginMode mode = manifest.mode( record.modeId );
  const bool solo = !mode.id.isEmpty() && SmartPluginInvitePolicy::isSoloMode( mode );
  QVariantList participants;
  for( const QUuid& participant : record.participants )
  {
    // PluginHost::sessionParticipants()' names: the local user's own, a remote one's as known here, none for a stranger.
    const bool is_local = participant == state.users().localUser().privateUuid();
    const User user = is_local ? User() : state.users().findUserByUuid( participant );
    const QString display_name = is_local ? state.users().localUser().profile().displayName() : ( user.isValid() ? user.profile().displayName() : QString() );
    const QDateTime avatar_modified = user.avatar().lastModified();
    participants.append( QVariantMap{
      { QStringLiteral( "userId" ), static_cast<qulonglong>( is_local ? ID_LOCAL_USER : user.id() ) },
      { QStringLiteral( "displayName" ), display_name },
      { QStringLiteral( "isLocal" ), is_local },
      { QStringLiteral( "colorHex" ), user.profile().color() },
      { QStringLiteral( "avatarVersion" ), avatar_modified.isValid() ? avatar_modified.toMSecsSinceEpoch() : qint64( 0 ) },
    } );
  }
  // The guests this side, the host, offered to continue the session and waits for: their seats played by the page meanwhile.
  QStringList waiting_for;
  for( const QUuid& guest : plugins.resumeOfferedTo( record.sessionId ) )
  {
    const User user = state.users().findUserByUuid( guest );
    waiting_for.append( user.isValid() ? user.profile().displayName() : guest.toString( QUuid::WithoutBraces ) );
  }
  QVariantList seats;
  for( const PluginInviteRecord& invite : record.invites )
  {
    if( invite.state == PluginInviteRecord::State::Replaced )
      continue; // its seat is listed under whoever took it
    const User user = state.users().findUserByUuid( invite.userId );
    seats.append( QVariantMap{
      { QStringLiteral( "userId" ), static_cast<qulonglong>( user.id() ) },
      { QStringLiteral( "displayName" ), user.isValid() ? user.profile().displayName() : invite.userId.toString( QUuid::WithoutBraces ) },
      { QStringLiteral( "state" ), PluginInviteRecord::stateName( invite.state ) },
    } );
  }
  return {
    { QStringLiteral( "sessionId" ), record.sessionId.toString( QUuid::WithoutBraces ) },
    { QStringLiteral( "pluginId" ), record.pluginId },
    { QStringLiteral( "pluginName" ), found ? manifest.name : record.pluginId },
    { QStringLiteral( "modeId" ), record.modeId },
    { QStringLiteral( "modeName" ), !mode.id.isEmpty() ? mode.name : record.modeId },
    { QStringLiteral( "state" ), PluginSession::stateName( record.state ) },
    { QStringLiteral( "persistent" ), record.persistent },
    { QStringLiteral( "isLive" ), !mode.id.isEmpty() && SmartPluginInvitePolicy::isLiveMode( mode ) },
    { QStringLiteral( "solo" ), solo },
    // A game for one played now and not kept, as cards against the computer: ending it loses it, so it is asked first.
    // One that is kept (a 2048, a chess against the computer) goes on where it was when opened again.
    { QStringLiteral( "endLosesGame" ), solo && SmartPluginInvitePolicy::isLiveMode( mode ) && !mode.persistent },
    { QStringLiteral( "rings" ), !mode.id.isEmpty() && mode.rings },
    { QStringLiteral( "isInviter" ), record.inviterId == state.users().localUser().privateUuid() },
    { QStringLiteral( "hasPlugin" ), found && !mode.id.isEmpty() },
    // As sessionScreenUrl(): the side that shares its screen has none to open.
    { QStringLiteral( "hasScreen" ), !manifest.sessionScreenUrl.isEmpty() && !plugins.isCapturingScreen( record.sessionId ) },
    { QStringLiteral( "isBundle" ), plugins.isBundle( record.pluginId ) },
    { QStringLiteral( "chatId" ), static_cast<qulonglong>( chatIdOf( record ) ) },
    { QStringLiteral( "chatName" ), chatNameOf( record ) },
    { QStringLiteral( "openedFromChat" ), static_cast<qulonglong>( solo ? m_openedFromChat.value( record.pluginId, ID_INVALID ) : ID_INVALID ) },
    { QStringLiteral( "participants" ), participants },
    { QStringLiteral( "seats" ), seats },
    { QStringLiteral( "canStartNow" ), plugins.canStartWithAccepted( record.sessionId ) },
    { QStringLiteral( "waitingFor" ), waiting_for },
  };
}

QString PluginController::chatNameOf( const PluginSession& record ) const
{
  if( record.chatId.isNull() )
    return QString(); // two parties in their private chat, named by the other
  const Group group = m_client.state().users().findGroupByUuid( record.chatId );
  return group.isValid() && group.groupType() != Group::PrivateGroup ? group.name() : QString();
}

VNumber PluginController::chatIdOf( const PluginSession& record ) const
{
  if( !record.chatId.isNull() )
  {
    const Group group = m_client.state().users().findGroupByUuid( record.chatId );
    return group.isValid() ? group.id() : ID_INVALID;
  }
  // Two parties in their private chat, whose id is the other user's
  // own. A bigger table gets its group at the launch: while it is being
  // put together it lives in no chat yet.
  if( record.participants.size() != 2 )
    return ID_INVALID;
  for( const QUuid& participant : record.participants )
  {
    if( participant != m_client.state().users().localUser().privateUuid() )
    {
      const User other = m_client.state().users().findUserByUuid( participant );
      return other.isValid() ? other.id() : ID_INVALID;
    }
  }
  return ID_INVALID;
}

void PluginController::setBundleInstaller( MiniAppInstaller* installer )
{
  mp_bundleInstaller = installer;
#if defined( BEEBEEP_USE_MINI_APPS )
  if( installer != nullptr )
  {
    connect( installer, &MiniAppInstaller::uninstallFinished, this, [ this ]( const MiniAppInstaller::Result& result )
    {
      const QString text = result.message.translated();
      emit noticeRequested( text ); // the snackbar, announced
      emit uninstallFinished( result.status == MiniAppInstaller::Status::Uninstalled, text, result.pluginId );
    } );
    connect( installer, &MiniAppInstaller::installFinished, this, [ this ]( const MiniAppInstaller::Result& result )
    {
      emit bundleInstallFinished( { { QStringLiteral( "ok" ), result.status != MiniAppInstaller::Status::Refused },
                                    { QStringLiteral( "installed" ), result.status == MiniAppInstaller::Status::Installed || result.status == MiniAppInstaller::Status::Replaced },
                                    { QStringLiteral( "message" ), result.message.translated() },
                                    { QStringLiteral( "name" ), result.name }, { QStringLiteral( "pluginId" ), result.pluginId } } );
    } );
  }
#endif
}

void PluginController::startBundleInstall( const QUrl& file )
{
#if defined( BEEBEEP_USE_MINI_APPS )
  if( mp_bundleInstaller != nullptr )
  {
    // Android's picker gives a content:// URL, which QFile opens by its string: toLocalFile() would make it empty.
    // On the installer's thread, Core's: its answer comes back as installFinished().
    MiniAppInstaller* installer = mp_bundleInstaller;
    const QString path = PickedFile::pathOf( file );
    m_client.post( [ installer, path ]( Core& ) { installer->startInstall( path ); } );
    return;
  }
#else
  Q_UNUSED( file )
#endif
  QMetaObject::invokeMethod( this, [ this ]()
  {
    emit bundleInstallFinished( { { QStringLiteral( "ok" ), false }, { QStringLiteral( "message" ), tr( "This version of BeeBEEP cannot install Mini Apps." ) } } );
  }, Qt::QueuedConnection );
}

void PluginController::uninstallBundle( const QString& plugin_id )
{
#if defined( BEEBEEP_USE_MINI_APPS )
  if( MiniAppInstaller* installer = mp_bundleInstaller )
  {
    // On the installer's thread, Core's: its answer comes back as uninstallFinished().
    m_client.post( [ installer, plugin_id ]( Core& ) { [[maybe_unused]] const MiniAppInstaller::Result result = installer->uninstall( plugin_id ); } );
    return;
  }
#endif
  QMetaObject::invokeMethod( this, [ this, plugin_id ]() { emit uninstallFinished( false, tr( "This version of BeeBEEP cannot install Mini Apps." ), plugin_id ); }, Qt::QueuedConnection );
}

void PluginController::setTurnedOff( const QString& plugin_id, bool turned_off )
{
  m_client.setPluginTurnedOff( plugin_id, turned_off );
}

void PluginController::setGamesOn( bool on )
{
  m_client.setGamesTurnedOff( !on );
}

void PluginController::uninstallFolder( const QString& path )
{
#if defined( BEEBEEP_USE_MINI_APPS )
  if( MiniAppInstaller* installer = mp_bundleInstaller )
  {
    m_client.post( [ installer, path ]( Core& ) { [[maybe_unused]] const MiniAppInstaller::Result result = installer->uninstallFolder( path ); } );
    return;
  }
#endif
  Q_UNUSED( path ) // a build without Mini Apps
  QMetaObject::invokeMethod( this, [ this ]() { emit uninstallFinished( false, tr( "This version of BeeBEEP cannot install Mini Apps." ), QString() ); }, Qt::QueuedConnection );
}
