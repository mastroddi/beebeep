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


#include "PluginHost.h"
#include "RcKeys.h"
#if defined( BEEBEEP_USE_MINI_APPS )
#include "MiniAppPlugin.h"
#endif
#include "ChatMessage.h"
#include "Core.h"
#include "Log.h"
#include "LogText.h"
#include "NameCollator.h"
#include "PluginDataFraming.h"
#include "PluginDataPayload.h"
#include "PluginHostSessionEndpoint.h"
#include "PluginInterface.h"
#include "PluginSessionInterface.h"
#include "PluginSessionRuntime.h"
#include "TextRules.h"
#include "UdpLiveChannelTransport.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QThread>

#include <algorithm>
#include <utility>

namespace
{
/** The category name of a plugin: lcPlugins' own name, then the plugin's id. */
QByteArray categoryNameFor( const QString& plugin_id )
{
  return QByteArrayLiteral( "beebeep.plugins." ) + plugin_id.toUtf8();
}

/** The pending send that carries a session's Start: sequence 0, below every data sequence. */
constexpr quint32 c_startSequence = 0;
// Sequences reserved by one save of the record: a restart skips at most this many, far inside the peer's duplicate window.
constexpr quint32 c_sequenceReservation = 64;

/** Milliseconds in a day, for endedSessionKeepDays. */
constexpr qint64 c_msecsPerDay = 24 * 60 * 60 * 1000;

/** The non-contacts whose last notified line PluginHost remembers at most: a peer minting identities pushes out the oldest. */
constexpr qsizetype c_nonContactLinesKept = 1024;

/** @brief The invite record's state an answer maps to. */
PluginInviteRecord::State stateForAnswer( PluginInvitationAnswer::Answer answer )
{
  switch( answer )
  {
  case PluginInvitationAnswer::Answer::Accept: return PluginInviteRecord::State::Accepted;
  case PluginInvitationAnswer::Answer::Decline: return PluginInviteRecord::State::Declined;
  case PluginInvitationAnswer::Answer::Busy: return PluginInviteRecord::State::Busy;
  case PluginInvitationAnswer::Answer::Unavailable: return PluginInviteRecord::State::Unavailable;
  case PluginInvitationAnswer::Answer::NoMicrophone: return PluginInviteRecord::State::NoMicrophone;
  case PluginInvitationAnswer::Answer::NumAnswers: break;
  }
  return PluginInviteRecord::State::Declined;
}

/** @brief True when a guest that lost a session of mode is offered to continue it: resumable, and neither a call's shape (it rings, or it needs the live channel: a call goes on by calling again) nor persistent. */
bool offersToContinue( const PluginMode& mode )
{
  return mode.resumable && !mode.rings && !mode.needsLiveChannel && !mode.persistent && mode.maxPlayers > 1;
}
} // anonymous namespace

PluginHost::PluginHost( Core& core, QObject* parent )
  : QObject( parent )
  , m_core( core )
  , m_nowMsecs( []() { return QDateTime::currentMSecsSinceEpoch(); } )
  , m_liveChannelTransportFactory( []() { return std::make_unique<UdpLiveChannelTransport>(); } )
  , m_liveChannelKeySource( LiveChannelSendKey::systemKeySource() )
{
  setObjectName( QStringLiteral( "PluginHost" ) );
  connect( &m_core, &Core::userConnected, this, &PluginHost::onUserConnected );
  connect( &m_core, &Core::userDisconnected, this, &PluginHost::onUserDisconnected );
  connect( &m_core, &Core::groupInvitationReceived, this, &PluginHost::onGroupInvitationReceived );
  m_ackTimer.setSingleShot( true );
  connect( &m_ackTimer, &QTimer::timeout, this, &PluginHost::flushAcks );
}

PluginHost::~PluginHost()
{
  qDeleteAll( m_sessions ); // each runtime's closer closes its live channel, waiting for the worker
  // The channels still waiting for their deleteLater() go now (Qt drops the pending deferred delete): each deletes its worker on the
  // live channel thread, which must still run -- so the thread stops only after the last of them.
  qDeleteAll( findChildren<UdpLiveChannel*>( Qt::FindDirectChildrenOnly ) );
  if( mp_liveChannelThread )
  {
    mp_liveChannelThread->quit();
    mp_liveChannelThread->wait();
  }
  qDeleteAll( m_records );
  qDeleteAll( m_plugins );
}

void PluginHost::setConfig( const PluginConfig& config )
{
  m_config = config;
}

void PluginHost::setMonotonicClock( std::function<qint64()> now_msecs )
{
  if( now_msecs )
    m_nowMsecs = std::move( now_msecs );
}

void PluginHost::setLiveChannelTransportFactory( std::function<std::unique_ptr<LiveChannelTransportInterface>()> factory )
{
  if( factory )
    m_liveChannelTransportFactory = std::move( factory );
}

void PluginHost::setLiveChannelThreaded( bool threaded )
{
  m_liveChannelThreaded = threaded;
}

void PluginHost::setLiveChannelKeySource( LiveChannelSendKey::KeySource key_source )
{
  if( key_source )
    m_liveChannelKeySource = std::move( key_source );
}

void PluginHost::setPolicy( const PluginPolicy& policy )
{
  m_policy = policy;
}

void PluginHost::answerSuppressedInvitation( VNumber user_id, const PluginInvitation& invitation )
{
  // The office rule: unavailable, and nothing shown -- Core never saved or counted the message, no signal goes out.
  const QUuid inviter = uuidOf( user_id );
  if( !invitation.isValid() || inviter.isNull() )
    return;
  m_core.networkStats().notePluginInviteSuppressed();
  // A non-contact is answered nothing, as in onInvitationReceived(): the answer would tell them the office's rule.
  if( m_core.effectiveRelationship( user_id ) != User::Contact )
    return;
  answerByItself( inviter, invitation.sessionId, PluginInvitationAnswer::Answer::Unavailable );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "answered unavailable to user id" << user_id << "-- plugin" << invitation.pluginId << "is of a category disabled by policy; nothing shown";
}

bool PluginHost::isInvitationSuppressed( const PluginInvitation& invitation ) const
{
  return m_policy.suppressesInvitation( invitation.category, findPlugin( invitation.pluginId ) != nullptr );
}

bool PluginHost::isMissedAttemptSuppressed( const PluginMissedAttempt& attempt ) const
{
  PluginInvitation as_invitation;
  as_invitation.sessionId = attempt.sessionId;
  as_invitation.pluginId = attempt.pluginId;
  as_invitation.category = attempt.category;
  return isInvitationSuppressed( as_invitation );
}

bool PluginHost::isReadOnArrival( const ChatMessage& message ) const
{
  if( message.senderId() == ID_LOCAL_USER )
    return false;
  if( message.isPluginInvitation() )
    return modeOf( message.pluginInvitation().pluginId, message.pluginInvitation().modeId ).rings;
  if( message.isPluginInvitationAnswer() )
  {
    // Our own ring's record knows its mode: the answer names only the session.
    const PluginSession* record = findRecord( message.pluginInvitationAnswer().sessionId );
    return record != nullptr && modeOf( record->pluginId, record->modeId ).rings;
  }
  return false;
}

bool PluginHost::claimMissedAttempt( const QUuid& session_id )
{
  if( session_id.isNull() )
    return false;
  if( m_missedAttemptRows.contains( session_id ) )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "already has its missed-attempt row -- dropping another";
    return false;
  }
  m_missedAttemptRows.insert( session_id, nowEpochMsecs() );
  return true;
}

void PluginHost::addSkippedPlugin( const PluginLoadNotice& skipped )
{
  m_skippedPlugins.append( skipped );
}

void PluginHost::addLoadNotice( const PluginLoadNotice& notice )
{
  // Kept, not raised: the loader runs inside CoreBootstrap::start(), before
  // the GUI or the console listens to anything -- the UI reads loadNotices()
  // when it comes up, the console through list_plugins.
  m_loadNotices.append( notice );
  emit loadNoticeAdded( notice );
}

int PluginHost::removeLoadNotices( const QString& folder )
{
  const QString clean = QDir::cleanPath( folder );
  const qsizetype removed = m_loadNotices.removeIf( [ &clean ]( const PluginLoadNotice& notice )
  {
    const QString path = QDir::cleanPath( notice.path );
    return path == clean || path.startsWith( clean + QLatin1Char( '/' ) );
  } );
  if( removed > 0 )
    emit loadNoticesRemoved();
  return static_cast<int>( removed );
}

// The registry

bool PluginHost::registerPlugin( PluginInterface* plugin )
{
  if( plugin == nullptr )
    return false;

  const PluginManifest manifest = plugin->manifest();
  if( findRegistered( manifest.id ) != nullptr )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refusing a second plugin with id" << manifest.id;
    return false;
  }
  if( !isRegistrable( manifest ) )
    return false;

  RegisteredPlugin* registered = new RegisteredPlugin();
  registered->plugin = plugin;
  registered->turnedOff = m_turnedOffIds.contains( manifest.id );
  registered->categoryName = categoryNameFor( manifest.id );
  registered->category = std::make_unique<QLoggingCategory>( registered->categoryName.constData() );
  m_plugins.append( registered );

  for( const PluginMode& mode : manifest.modes )
  {
    if( mode.resumable && !offersToContinue( mode ) )
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "plugin" << manifest.id << "mode" << mode.id << "says resumable -- ignored: it rings, needs the live channel, is persistent or is for one";
  }
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "registered plugin" << manifest.id << "version" << manifest.version << "with" << manifest.modes.size() << "mode(s)";
  announceCapabilities();
  emit registryChanged();
  return true;
}

bool PluginHost::isRegistrable( const PluginManifest& manifest ) const
{
  if( manifest.id.isEmpty() || manifest.modes.isEmpty() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refusing a plugin with no id or no mode:" << manifest.id;
    return false;
  }
  for( const PluginMode& mode : manifest.modes )
  {
    if( mode.needsLiveChannel && ( mode.pace == PluginMode::Pace::Correspondence || mode.persistent ) )
    {
      // A channel per live session (one per plugin at a time; a second one binds an ephemeral port): correspondence sessions
      // are many at once and never count as live. And the keys live and die with the running session: a suspended one would
      // come back with new keys that no Start carries.
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refusing plugin" << manifest.id << "-- its correspondence or persistent mode" << mode.id << "asks for the live channel";
      return false;
    }
    if( mode.rings && ( mode.pace == PluginMode::Pace::Correspondence || mode.persistent ) )
    {
      // A ring is answered now or missed: someone waits, live, and its in-call bar, its one-at-a-time Busy and its badge
      // all count on a live session that ends -- never one put aside, nor a second running beside it.
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refusing plugin" << manifest.id << "-- its mode" << mode.id << "rings but is not a live, non-persistent mode";
      return false;
    }
  }
  if( !m_policy.allows( manifest.category ) )
  {
    // The office rule's last line: whoever brings the plugin, a disabled category never registers.
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refusing plugin" << manifest.id << "-- its category is disabled by policy";
    return false;
  }
  if( std::ranges::none_of( manifest.modes, [ this ]( const PluginMode& mode ) { return m_policy.allowsMode( mode ); } ) )
  {
    // Nothing left to offer: announced, it would only make the peers invite to a mode answered unavailable.
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refusing plugin" << manifest.id << "-- every mode of it captures the screen, which the policy forbids";
    return false;
  }
  return true;
}

void PluginHost::pluginChanged( const QString& plugin_id )
{
  const RegisteredPlugin* registered = findRegistered( plugin_id );
  if( registered == nullptr )
    return;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "plugin" << plugin_id << "is now version" << registered->plugin->manifest().version << "-- its sessions go on";
  announceCapabilities();
  emit registryChanged();
}

bool PluginHost::unregisterPlugin( const QString& plugin_id )
{
  for( qsizetype i = 0; i < m_plugins.size(); ++i )
  {
    if( m_plugins.at( i )->plugin->manifest().id != plugin_id )
      continue;

    for( const QUuid& session_id : sessionIds() )
    {
      const PluginSessionRuntime* runtime = findRuntime( session_id );
      if( runtime != nullptr && runtime->record->pluginId == plugin_id )
        endSession( session_id, PluginSessionControlPayload::Reason::Unavailable );
    }

    delete m_plugins.takeAt( i );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "unregistered plugin" << plugin_id;
    announceCapabilities();
    emit registryChanged();
    return true;
  }
  return false;
}

void PluginHost::setPluginOrigin( const QString& plugin_id, const QString& origin )
{
  for( RegisteredPlugin* registered : std::as_const( m_plugins ) )
  {
    if( registered->plugin->manifest().id == plugin_id )
    {
      registered->origin = origin;
      return;
    }
  }
}

QString PluginHost::pluginOrigin( const QString& plugin_id ) const
{
  const RegisteredPlugin* registered = findRegistered( plugin_id );
  return registered != nullptr ? registered->origin : QString();
}

void PluginHost::setPluginSigned( const QString& plugin_id, bool is_signed )
{
  for( RegisteredPlugin* registered : std::as_const( m_plugins ) )
  {
    if( registered->plugin->manifest().id == plugin_id )
    {
      registered->isSigned = is_signed;
      return;
    }
  }
}

bool PluginHost::isPluginSigned( const QString& plugin_id ) const
{
  const RegisteredPlugin* registered = findRegistered( plugin_id );
  return registered != nullptr && registered->isSigned;
}

void PluginHost::setInstallFolder( const QString& folder )
{
  m_installFolder = folder.isEmpty() ? QString() : QDir::cleanPath( QDir( folder ).absolutePath() );
}

bool PluginHost::isInstalledFromFile( const QString& plugin_id ) const
{
  const RegisteredPlugin* registered = findRegistered( plugin_id );
  if( registered == nullptr || m_installFolder.isEmpty() || registered->origin.isEmpty() )
    return false;
  // A direct child only, compared as written: the loader and the installer name it from the same folder.
  return QFileInfo( QDir::cleanPath( registered->origin ) ).absolutePath() == m_installFolder;
}

bool PluginHost::isRemovableFolder( const QString& folder ) const
{
  const QFileInfo info( folder );
  if( m_installFolder.isEmpty() || folder.isEmpty() || !info.exists() || info.isSymLink() || !info.isDir() || info.fileName().startsWith( QLatin1Char( '.' ) ) )
    return false;
  const QString clean = QDir::cleanPath( info.absoluteFilePath() );
  if( QFileInfo( clean ).absolutePath() != m_installFolder )
    return false;
  for( const RegisteredPlugin* registered : m_plugins )
  {
    if( QDir::cleanPath( registered->origin ) == clean )
      return false;
  }
  return true;
}

QList<QUuid> PluginHost::dataWaitingFrom( const QUuid& session_id ) const
{
  QList<QUuid> senders = m_heldNoticeHighWater.value( session_id ).keys();
  std::sort( senders.begin(), senders.end() );
  return senders;
}

bool PluginHost::isWaitingDataNews( const QUuid& session_id ) const
{
  const PluginSession* record = findRecord( session_id );
  if( record == nullptr || record->state != PluginSessionState::Suspended )
    return false;
  const PluginMode mode = modeOf( record->pluginId, record->modeId );
  return !mode.id.isEmpty() && mode.pace == PluginMode::Pace::Correspondence && !mode.rings;
}

void PluginHost::setTurnedOffIds( const QSet<QString>& plugin_ids )
{
  m_turnedOffIds = plugin_ids;
}

bool PluginHost::setPluginTurnedOff( const QString& plugin_id, bool turned_off, int* sessions_ended )
{
  if( sessions_ended != nullptr )
    *sessions_ended = 0;
  RegisteredPlugin* registered = nullptr;
  for( RegisteredPlugin* candidate : std::as_const( m_plugins ) )
  {
    if( candidate->plugin->manifest().id == plugin_id )
      registered = candidate;
  }
  if( registered == nullptr || registered->turnedOff == turned_off )
    return false;

  int ended = 0;
  if( turned_off )
  {
    ended = endSessionsUnderWay( [ &plugin_id ]( const PluginSession& session ) { return session.pluginId == plugin_id; } );
    m_turnedOffIds.insert( plugin_id );
    if( sessions_ended != nullptr )
      *sessions_ended = ended;
  }
  else
  {
    m_turnedOffIds.remove( plugin_id );
  }
  registered->turnedOff = turned_off;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "plugin" << plugin_id << ( turned_off ? "turned off --" : "turned on" )
                       << ( turned_off ? QString::number( ended ) + QStringLiteral( " session(s) ended" ) : QString() );
  announceCapabilities();
  emit registryChanged();
  emit pluginTurnedOffChanged( plugin_id, turned_off );
  return true;
}

bool PluginHost::isPluginTurnedOff( const QString& plugin_id ) const
{
  const RegisteredPlugin* registered = findRegistered( plugin_id );
  return registered != nullptr && isOff( *registered );
}

bool PluginHost::isOff( const RegisteredPlugin& registered ) const
{
  return registered.turnedOff || ( m_gamesTurnedOff && registered.plugin->manifest().category == PluginManifest::Category::Game );
}

int PluginHost::endSessionsUnderWay( const std::function<bool( const PluginSession& )>& matches )
{
  // As an uninstall: every session under way ends for everybody, as a plugin missing here would.
  int ended = 0;
  for( const PluginSession& session : sessions() )
  {
    if( matches( session ) && ( session.state == PluginSessionState::Inviting || session.state == PluginSessionState::Active
                                || session.state == PluginSessionState::Suspended )
        && endSession( session.sessionId, PluginSessionControlPayload::Reason::Unavailable ) )
      ++ended;
  }
  return ended;
}

bool PluginHost::setGamesTurnedOff( bool turned_off, int* sessions_ended )
{
  if( sessions_ended != nullptr )
    *sessions_ended = 0;
  if( m_gamesTurnedOff == turned_off )
    return false;
  int ended = 0;
  if( turned_off )
  {
    ended = endSessionsUnderWay( [ this ]( const PluginSession& session )
    {
      const RegisteredPlugin* registered = findRegistered( session.pluginId );
      return registered != nullptr && registered->plugin->manifest().category == PluginManifest::Category::Game;
    } );
    if( sessions_ended != nullptr )
      *sessions_ended = ended;
  }
  m_gamesTurnedOff = turned_off;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "the games turned" << ( turned_off ? "off --" : "on" )
                       << ( turned_off ? QString::number( ended ) + QStringLiteral( " session(s) ended" ) : QString() );
  announceCapabilities();
  emit registryChanged();
  emit gamesTurnedOffChanged( turned_off );
  return true;
}

QList<PluginInterface*> PluginHost::registeredPlugins() const
{
  QList<PluginInterface*> plugins;
  plugins.reserve( m_plugins.size() );
  for( const RegisteredPlugin* registered : m_plugins )
    plugins.append( registered->plugin );
  return plugins;
}

QList<PluginInterface*> PluginHost::turnedOffPlugins() const
{
  QList<PluginInterface*> plugins;
  for( const RegisteredPlugin* registered : m_plugins )
  {
    const bool with_all_the_games = m_gamesTurnedOff && registered->plugin->manifest().category == PluginManifest::Category::Game;
    if( registered->turnedOff && !with_all_the_games )
      plugins.append( registered->plugin );
  }
  return plugins;
}

int PluginHost::sessionsUnderWay( const QString& plugin_id ) const
{
  int count = 0;
  for( const PluginSession& session : sessions() )
  {
    if( session.pluginId == plugin_id && ( session.state == PluginSessionState::Inviting || session.state == PluginSessionState::Active
                                           || session.state == PluginSessionState::Suspended ) )
      ++count;
  }
  return count;
}

QList<PluginInterface*> PluginHost::plugins() const
{
  QList<PluginInterface*> plugins;
  plugins.reserve( m_plugins.size() );
  for( const RegisteredPlugin* registered : m_plugins )
  {
    if( !isOff( *registered ) )
      plugins.append( registered->plugin );
  }
  return plugins;
}

PluginInterface* PluginHost::findPlugin( const QString& plugin_id ) const
{
  const RegisteredPlugin* registered = findRegistered( plugin_id );
  return registered != nullptr && !isOff( *registered ) ? registered->plugin : nullptr;
}

PluginInterface* PluginHost::findRegisteredPlugin( const QString& plugin_id ) const
{
  const RegisteredPlugin* registered = findRegistered( plugin_id );
  return registered != nullptr ? registered->plugin : nullptr;
}

QList<PluginCapability> PluginHost::capabilities() const
{
  QList<PluginCapability> capabilities;
  capabilities.reserve( m_plugins.size() );
  for( const RegisteredPlugin* registered : m_plugins )
  {
    if( isOff( *registered ) )
      continue;
    const PluginManifest manifest = registered->plugin->manifest();
    capabilities.append( PluginCapability{ manifest.id, manifest.version } );
  }
  return capabilities;
}

void PluginHost::announceCapabilities()
{
  if( m_quitting )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "quitting -- the plugins' capabilities are not announced again, the Bye says it";
    return;
  }
  UserPreferences preferences = m_core.userManager().localUser().preferences();
  const QList<PluginCapability> capabilities = this->capabilities();
  if( preferences.pluginCapabilities() == capabilities )
    return;
  preferences.setPluginCapabilities( capabilities );
  m_core.updateLocalPreferences( preferences ); // saved and announced to every online peer, like any preference change
}

const PluginHost::RegisteredPlugin* PluginHost::findRegistered( const QString& plugin_id ) const
{
  for( const RegisteredPlugin* registered : m_plugins )
  {
    if( registered->plugin->manifest().id == plugin_id )
      return registered;
  }
  return nullptr;
}

PluginMode PluginHost::modeOf( const QString& plugin_id, const QString& mode_id ) const
{
  const PluginInterface* plugin = findPlugin( plugin_id );
  if( plugin == nullptr )
    return PluginMode();
  // A mode the office removed does not exist here: never opened, an invitation to it answered unavailable, a Start refused.
  const PluginMode mode = plugin->manifest().mode( mode_id );
  return m_policy.allowsMode( mode ) ? mode : PluginMode();
}

// The invite flow

SmartPluginInvitePolicy::Facts PluginHost::factsAbout( const QUuid& user_uuid, const QString& plugin_id, bool counting_an_add ) const
{
  SmartPluginInvitePolicy::Facts facts;
  const User user = m_core.userManager().findUserByUuid( user_uuid );
  if( !user.isValid() || user.id() == ID_LOCAL_USER )
    return facts;
  for( const PluginCapability& capability : user.preferences().pluginCapabilities() )
    facts.hasPlugin = facts.hasPlugin || capability.pluginId == plugin_id;
  facts.isBlocked = m_core.isUserBlocked( user_uuid );
  facts.keyChangeUnconfirmed = user.isE2eKeyChangeUnconfirmed();
  facts.isContact = m_core.effectiveRelationship( user.id() ) == User::Contact;
  facts.becomesContact = counting_an_add && !facts.isContact && user.relationship() != User::Contact && m_core.wouldCountAsContact( user.id() );
  facts.isLegacy = m_core.isPluginPeerRefused( user.id() );
  // A peer whose preferences never reached us directly (never linked, or linked for the first time a moment ago): what it has is unknown.
  facts.capabilitiesKnown = m_core.knowsPreferencesOf( user.id() );
  facts.online = user.status() == User::Online;
  facts.pathKind = pathTo( user_uuid ).kind;
  facts.maxPendingInvitesPerPlugin = m_config.maxPendingInvitesPerPlugin;
  return facts;
}

int PluginHost::pendingInvitesSentFor( const QString& plugin_id ) const
{
  int pending = 0;
  for( const PluginSession* record : m_records )
  {
    if( !record->isInviting() || record->inviterId != localUserId() || record->pluginId != plugin_id )
      continue;
    for( const PluginInviteRecord& invite : record->invites )
      pending += invite.isPending() ? 1 : 0;
  }
  return pending;
}

int PluginHost::pendingInvitesReceivedFrom( const QUuid& inviter, const QString& plugin_id ) const
{
  int pending = 0;
  for( const PluginSession* record : m_records )
  {
    if( !record->isInviting() || record->inviterId != inviter || record->pluginId != plugin_id )
      continue;
    const PluginInviteRecord* own = record->findInvite( localUserId() );
    pending += own != nullptr && own->isPending() ? 1 : 0;
  }
  return pending;
}

SmartPluginInvitePolicy::Verdict PluginHost::inviteVerdict( const QString& plugin_id, const QString& mode_id, const QUuid& user_uuid ) const
{
  const PluginMode mode = modeOf( plugin_id, mode_id );
  if( mode.id.isEmpty() )
    return SmartPluginInvitePolicy::Verdict::NoCapability;
  return verdictOn( plugin_id, mode, user_uuid, pendingInvitesSentFor( plugin_id ), hasActiveLiveSession( plugin_id ), true );
}

SmartPluginInvitePolicy::Verdict PluginHost::verdictOn( const QString& plugin_id, const PluginMode& mode, const QUuid& user_uuid, int pending_for_plugin, bool live_session_active, bool counting_an_add ) const
{
  SmartPluginInvitePolicy::Facts facts = factsAbout( user_uuid, plugin_id, counting_an_add );
  facts.pendingInvitesForPlugin = pending_for_plugin;
  facts.localLiveSessionActive = live_session_active;
  facts.missedInvitationWaiting = m_missedInvitationsWaiting.contains( { plugin_id, user_uuid } );
  return SmartPluginInvitePolicy::verdict( mode, facts );
}

QList<PluginInviteCandidate> PluginHost::invitableUsers( const QString& plugin_id, const QString& mode_id ) const
{
  QList<PluginInviteCandidate> candidates;
  const PluginMode mode = modeOf( plugin_id, mode_id );
  if( mode.id.isEmpty() )
    return candidates;
  // What every line shares, read once: the picker runs over the whole contact list.
  const int pending_for_plugin = pendingInvitesSentFor( plugin_id );
  const bool live_session_active = hasActiveLiveSession( plugin_id );
  QList<User> users = m_core.userManager().remoteUsers().toList();
  const QCollator collator = NameCollator::create();
  std::ranges::sort( users, [ &collator ]( const User& a, const User& b )
  {
    if( const int by_name = collator.compare( a.profile().displayName(), b.profile().displayName() ); by_name != 0 )
      return by_name < 0;
    return a.privateUuid() < b.privateUuid();
  } );
  for( const User& user : std::as_const( users ) )
    candidates.append( PluginInviteCandidate{ user.privateUuid(), verdictOn( plugin_id, mode, user.privateUuid(), pending_for_plugin, live_session_active, true ) } );
  return candidates;
}

PluginInvitation PluginHost::invitationFor( const PluginSession& record, const PluginMode& mode ) const
{
  const PluginInterface* plugin = findPlugin( record.pluginId );
  PluginInvitation invitation;
  invitation.sessionId = record.sessionId;
  invitation.pluginId = record.pluginId;
  invitation.pluginVersion = record.pluginVersion;
  invitation.pluginName = plugin != nullptr ? plugin->manifest().name : record.pluginId;
  invitation.modeId = record.modeId;
  invitation.modeName = mode.name;
  invitation.storeUrl = plugin != nullptr ? plugin->manifest().storeUrl : QString();
  if( plugin != nullptr )
    invitation.category = plugin->manifest().category;
  invitation.seats = static_cast<quint32>( record.participants.size() );
  const int expiry_secs = mode.rings                                   ? m_config.ringingInviteExpirySecs
                          : SmartPluginInvitePolicy::isLiveMode( mode ) ? m_config.liveInviteExpirySecs
                                                                        : m_config.correspondenceInviteExpirySecs;
  invitation.expiresAt = QDateTime::fromMSecsSinceEpoch( nowEpochMsecs() ).addSecs( expiry_secs );
  return invitation;
}

bool PluginHost::sendInvitation( PluginSession& record, const PluginMode& mode, const QUuid& user_uuid )
{
  const VNumber user_id = userIdOf( user_uuid );
  if( user_id == ID_INVALID )
    return false;
  const PluginInvitation invitation = invitationFor( record, mode );
  const ChatMessage message = m_core.sendPluginInvitation( user_id, invitation );
  if( !message.isPluginInvitation() )
    return false;

  PluginInviteRecord invite;
  invite.userId = user_uuid;
  invite.state = PluginInviteRecord::State::Pending;
  invite.sentAtMsecs = nowEpochMsecs();
  invite.expiresAtMsecs = invitation.expiresAt.toMSecsSinceEpoch();
  invite.messageUuid = message.messageUuid();
  record.invites.append( invite );
  m_core.networkStats().notePluginInviteSent();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "invited user id" << user_id << "to session" << qPrintable( record.sessionId.toString( QUuid::WithoutBraces ) )
                        << "of plugin" << record.pluginId << "mode" << record.modeId;
  return true;
}

PluginMissedAttempt PluginHost::missedAttemptFor( const QString& plugin_id, const QString& mode_id, const QUuid& session_id, qint64 attempt_at_msecs, PluginMissedAttempt::Reason reason ) const
{
  const PluginInterface* plugin = findPlugin( plugin_id );
  PluginMissedAttempt attempt;
  attempt.sessionId = session_id;
  attempt.pluginId = plugin_id;
  attempt.modeId = mode_id;
  attempt.pluginName = plugin != nullptr ? plugin->manifest().name : plugin_id;
  attempt.modeName = plugin != nullptr ? plugin->manifest().mode( mode_id ).name : QString();
  if( plugin != nullptr )
    attempt.category = plugin->manifest().category;
  attempt.attemptAt = QDateTime::fromMSecsSinceEpoch( attempt_at_msecs );
  attempt.setReason( reason );
  return attempt;
}

bool PluginHost::sendMissedAttempt( PluginSession& record, const PluginMode& mode, const QUuid& user_uuid )
{
  const VNumber user_id = userIdOf( user_uuid );
  if( user_id == ID_INVALID )
    return false;
  // Never an invitation: what lands later can never ring, whatever the
  // receiver's clock says -- it says that someone tried, and when.
  const ChatMessage message = m_core.sendPluginMissedAttempt( user_id, missedAttemptFor( record.pluginId, mode.id, record.sessionId, nowEpochMsecs(), PluginMissedAttempt::Reason::Unreachable ) );
  if( !message.isPluginMissedAttempt() )
    return false;

  PluginInviteRecord invite;
  invite.userId = user_uuid;
  invite.state = PluginInviteRecord::State::Unavailable;
  invite.sentAtMsecs = nowEpochMsecs();
  invite.answeredAtMsecs = invite.sentAtMsecs;
  invite.messageUuid = message.messageUuid();
  record.invites.append( invite );
  m_missedInvitationsWaiting.insert( { record.pluginId, user_uuid } );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "sent a missed attempt at session" << qPrintable( record.sessionId.toString( QUuid::WithoutBraces ) )
                        << "to" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) ) << "-- not reachable now";
  return true;
}

bool PluginHost::takeNonContactNotice( const QUuid& user_uuid )
{
  // Bounded: what is past the window is forgotten, and a peer minting identities pushes out the oldest.
  const qint64 now = nowEpochMsecs();
  const qint64 window = static_cast<qint64>( m_config.nonContactAttemptLineSecs ) * 1000;
  for( auto it = m_nonContactLineAt.begin(); it != m_nonContactLineAt.end(); )
    it = now - it.value() >= window ? m_nonContactLineAt.erase( it ) : std::next( it );

  if( m_nonContactLineAt.contains( user_uuid ) )
  {
    m_core.networkStats().notePluginNonContactAttemptQuiet();
    return false;
  }
  if( m_nonContactLineAt.size() >= c_nonContactLinesKept )
    m_nonContactLineAt.erase( std::ranges::min_element( m_nonContactLineAt.begin(), m_nonContactLineAt.end() ) );
  m_nonContactLineAt.insert( user_uuid, now );
  return true;
}

void PluginHost::writeNonContactLine( const QUuid& inviter_uuid, const PluginInvitation& invitation, qint64 attempt_at_msecs )
{
  const PluginMode mode = modeOf( invitation.pluginId, invitation.modeId );
  if( mode.id.isEmpty() || SmartPluginInvitePolicy::isSoloMode( mode ) )
    return; // a mode this side lacks, or one never played with someone: its saved message says so, and nobody could be added to play it

  // A share's or a game's invitation, beside its line, is the unread row; a call's is stored read, so its line is.
  const bool read_already = !mode.rings || !takeNonContactNotice( inviter_uuid );
  writeMissedAttempt( inviter_uuid, missedAttemptFor( invitation.pluginId, invitation.modeId, invitation.sessionId, attempt_at_msecs, PluginMissedAttempt::Reason::NotAContact ), read_already );
}

void PluginHost::writeMissedAttempt( const QUuid& inviter_uuid, const PluginMissedAttempt& attempt, bool read_already )
{
  const VNumber inviter_id = userIdOf( inviter_uuid );
  if( inviter_id == ID_INVALID || inviter_id == ID_LOCAL_USER )
    return;
  if( !claimMissedAttempt( attempt.sessionId ) )
    return;
  const QUuid message_uuid = PluginMissedAttempt::messageUuidFor( attempt.sessionId, localUserId() ); // the invitee is this side
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "writing the missed attempt at session" << qPrintable( attempt.sessionId.toString( QUuid::WithoutBraces ) ) << "from user id" << inviter_id
                        << "--" << qPrintable( PluginMissedAttempt::reasonName( attempt.reason() ) );
  m_core.addPluginMissedAttempt( inviter_id, attempt, message_uuid, read_already );
}

PluginInviteOutcome PluginHost::startInviting( const QString& plugin_id, const QString& mode_id, const QList<QUuid>& invitees )
{
  PluginInviteOutcome outcome;
  const PluginInterface* plugin = findPlugin( plugin_id );
  const PluginMode mode = modeOf( plugin_id, mode_id );
  if( plugin == nullptr || mode.id.isEmpty() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot invite to unknown plugin" << plugin_id << "or mode" << mode_id;
    return outcome;
  }
  if( SmartPluginInvitePolicy::isLiveMode( mode ) && hasActiveLiveSession( plugin_id ) )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot invite to a live mode while a live session of" << plugin_id << "is active here";
    return outcome;
  }

  QList<QUuid> wanted;
  for( const QUuid& invitee : invitees )
  {
    if( !invitee.isNull() && invitee != localUserId() && !wanted.contains( invitee ) )
      wanted.append( invitee );
  }
  if( wanted.size() + 1 < mode.minPlayers || wanted.size() + 1 > mode.maxPlayers )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot invite" << wanted.size() << "user(s) to mode" << mode_id << "-- it takes" << mode.minPlayers << "to" << mode.maxPlayers << "players";
    return outcome;
  }

  PluginSession record;
  record.sessionId = QUuid::createUuid();
  record.pluginId = plugin_id;
  record.pluginVersion = plugin->manifest().version;
  record.modeId = mode_id;
  record.inviterId = localUserId();
  record.participants.append( localUserId() );
  record.state = PluginSessionState::Inviting;
  record.persistent = mode.persistent;
  record.createdAtMsecs = nowEpochMsecs();
  record.updatedAtMsecs = record.createdAtMsecs;

  int pending_now = pendingInvitesSentFor( plugin_id ); // the invites of this very call count toward the cap too
  const bool live_session_active = hasActiveLiveSession( plugin_id );
  QList<QUuid> as_missed;
  for( const QUuid& invitee : std::as_const( wanted ) )
  {
    // Never counting an add: whoever starts this added them first ("add and go on"), or they are no contact to invite.
    const SmartPluginInvitePolicy::Verdict verdict = verdictOn( plugin_id, mode, invitee, pending_now, live_session_active, false );
    if( SmartPluginInvitePolicy::isSentAsMissed( verdict ) )
    {
      as_missed.append( invitee );
      continue;
    }
    if( !SmartPluginInvitePolicy::isInvitable( verdict ) )
    {
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "not inviting" << qPrintable( invitee.toString( QUuid::WithoutBraces ) ) << "to plugin" << plugin_id << "--" << qPrintable( SmartPluginInvitePolicy::verdictName( verdict ) );
      outcome.refused.append( PluginInviteCandidate{ invitee, verdict } );
      continue;
    }
    record.participants.append( invitee );
    ++pending_now;
  }
  if( record.participants.size() < 2 && as_missed.isEmpty() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "nobody could be invited to plugin" << plugin_id << "mode" << mode_id;
    return outcome;
  }

  PluginSession& kept = *keepRecord( record );
  for( qsizetype i = 1; i < kept.participants.size(); ++i )
  {
    const QUuid invitee = kept.participants.at( i );
    if( sendInvitation( kept, mode, invitee ) )
      outcome.invited.append( invitee );
  }
  for( const QUuid& invitee : std::as_const( as_missed ) )
  {
    if( sendMissedAttempt( kept, mode, invitee ) )
      outcome.sentAsMissed.append( invitee );
  }
  kept.participants = { localUserId() };
  for( const PluginInviteRecord& invite : std::as_const( kept.invites ) )
  {
    if( invite.state != PluginInviteRecord::State::Unavailable )
      kept.participants.append( invite.userId );
  }
  touchRecord( kept );
  outcome.sessionId = kept.sessionId;
  if( outcome.invited.isEmpty() )
  {
    // Nobody to ring: the session never was; the missed attempts sent stay, in the outbox and the chat.
    closeRecord( kept, outcome.sentAsMissed.isEmpty() ? PluginSessionControlPayload::Reason::Error : PluginSessionControlPayload::Reason::Unavailable );
    if( outcome.sentAsMissed.isEmpty() )
      outcome.sessionId = QUuid();
  }
  else
  {
    emit invitingStarted( kept.sessionId );
  }
  return outcome;
}

PluginInviteOutcome PluginHost::replaceParticipant( const QUuid& session_id, const QUuid& old_user, const QUuid& new_user )
{
  PluginInviteOutcome outcome;
  PluginSession* record = findRecord( session_id );
  if( record == nullptr || !record->isInviting() || record->inviterId != localUserId() )
    return outcome;
  PluginInviteRecord* old_invite = record->findInvite( old_user );
  if( old_invite == nullptr || old_invite->isOpen() || old_invite->state == PluginInviteRecord::State::Replaced )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot replace a seat that is pending, accepted, already replaced or unknown in session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) );
    return outcome;
  }
  const PluginMode mode = modeOf( record->pluginId, record->modeId );
  const PluginInviteRecord* new_invite = record->findInvite( new_user );
  const SmartPluginInvitePolicy::Verdict verdict = verdictOn( record->pluginId, mode, new_user, pendingInvitesSentFor( record->pluginId ), hasActiveLiveSession( record->pluginId ), false );
  if( new_user == localUserId() || ( new_invite != nullptr && new_invite->isOpen() ) || !SmartPluginInvitePolicy::isInvitable( verdict ) )
  {
    outcome.refused.append( PluginInviteCandidate{ new_user, verdict } );
    return outcome;
  }

  old_invite->state = PluginInviteRecord::State::Replaced;
  old_invite->answeredAtMsecs = nowEpochMsecs();
  old_invite = nullptr; // sendInvitation() appends to the list it points into
  emit inviteAnswered( session_id, old_user, PluginInviteRecord::State::Replaced );
  record = findRecord( session_id ); // a slot may have ended the session
  if( record == nullptr || !record->isInviting() )
    return outcome;
  if( !sendInvitation( *record, mode, new_user ) )
  {
    touchRecord( *record );
    outcome.refused.append( PluginInviteCandidate{ new_user, verdict } );
    return outcome;
  }
  record->participants.removeAll( old_user );
  record->participants.append( new_user );
  touchRecord( *record );
  outcome.sessionId = session_id;
  outcome.invited.append( new_user );
  advanceInviting( *record ); // the table may be complete now
  return outcome;
}

void PluginHost::onInvitationReceived( VNumber user_id, const ChatMessage& message )
{
  const PluginInvitation& invitation = message.pluginInvitation();
  const QUuid inviter = uuidOf( user_id );
  if( !invitation.isValid() || inviter.isNull() )
    return;
  m_core.networkStats().notePluginInviteReceived();

  const PluginSession* known = findRecord( invitation.sessionId );
  if( known != nullptr && !known->isEnded() )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "invitation to session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) ) << "received again -- already known";
    return;
  }
  const qint64 attempt_at = message.timestamp().isValid() ? message.timestamp().toMSecsSinceEpoch() : nowEpochMsecs();
  // **The one check of a non-contact's invitation** -- a call, a screen
  // share, a game, expired or not: nothing kept, nothing rung, no card, and
  // **deliberately no answer of any kind**, not even the ones BeeBEEP gives
  // a contact by itself: busy would say we are in a call now, unavailable
  // which plugins are installed, no microphone what this computer lacks --
  // facts for contacts or for nobody. The inviter's own expiry ends it
  // there, as when nobody picks up. Its line in the private chat offers to
  // add them (writeNonContactLine()). Before anything below, so nobody but
  // a contact reaches a session of ours.
  if( m_core.effectiveRelationship( user_id ) != User::Contact )
  {
    writeNonContactLine( inviter, invitation, attempt_at );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "invitation from user id" << user_id << "to session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) )
                          << "of plugin" << invitation.pluginId << "-- not a contact: a line, no ring, no answer";
    return;
  }

  // An Ended one (expired here, declined) is invited again: the same session, a fresh invite.
  if( invitation.expiresAt.isValid() && invitation.expiresAt.toMSecsSinceEpoch() <= nowEpochMsecs() )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "invitation to session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) ) << "from user id" << user_id << "already expired by our clock";
    // A ring that came too late to ring: its one row is the missed attempt, of a reason of its own -- it never rang, so it is
    // notified with its sound. This side's clock decides only that it does not ring, never what the line says of a ring.
    if( modeOf( invitation.pluginId, invitation.modeId ).rings )
      writeMissedAttempt( inviter, missedAttemptFor( invitation.pluginId, invitation.modeId, invitation.sessionId, attempt_at, PluginMissedAttempt::Reason::ArrivedLate ) );
    return;
  }

  if( m_config.maxPendingInvitesFromContact > 0 && pendingInvitesReceivedFrom( inviter, invitation.pluginId ) >= m_config.maxPendingInvitesFromContact )
  {
    // The anti-spam limit: dropped silently, counted; the inviter's own expiry closes it there.
    m_core.networkStats().notePluginInviteDropped();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping an invitation from user id" << user_id << "to plugin" << invitation.pluginId << "--" << m_config.maxPendingInvitesFromContact << "already pending from them";
    return;
  }

  const PluginMode mode = modeOf( invitation.pluginId, invitation.modeId );
  if( !mode.id.isEmpty() && SmartPluginInvitePolicy::isLiveMode( mode ) )
  {
    // The inviter's own one-live rule lets nobody invite to a live mode of a plugin while in a live session of it: the one it
    // shares with us here is gone on its side (a phone ended and started again) -- never a reason to answer it "busy".
    QUuid lost;
    for( const PluginSessionRuntime* runtime : std::as_const( m_sessions ) )
    {
      if( runtime->isLiveMode && runtime->record->pluginId == invitation.pluginId && runtime->record->hasParticipant( inviter ) )
        lost = runtime->record->sessionId;
    }
    if( !lost.isNull() )
      onParticipantLostSession( lost, inviter );
  }
  QString auto_answer;
  if( mode.id.isEmpty() || SmartPluginInvitePolicy::isSoloMode( mode ) )
  {
    // The readable fallback stays in the chat (the message is saved); the inviter learns at once. A mode for one is
    // never played with someone: an invitation to it is as good as one to a mode this side lacks.
    auto_answer = answerByItself( inviter, invitation.sessionId, PluginInvitationAnswer::Answer::Unavailable );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "answered unavailable to user id" << user_id << "-- no plugin" << invitation.pluginId << "mode" << invitation.modeId << "to play with others here";
  }
  else if( SmartPluginInvitePolicy::isLiveMode( mode ) && hasActiveLiveSession( invitation.pluginId ) )
  {
    // Busy is BeeBEEP's own answer, given without disturbing the player.
    auto_answer = answerByItself( inviter, invitation.sessionId, PluginInvitationAnswer::Answer::Busy );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "answered busy to user id" << user_id << "-- a live session of" << invitation.pluginId << "is active here";
    // It never rang: the user learns of it from the missed attempt alone.
    if( mode.rings )
      writeMissedAttempt( inviter, missedAttemptFor( invitation.pluginId, invitation.modeId, invitation.sessionId, attempt_at, PluginMissedAttempt::Reason::Busy ) );
  }
  else if( mode.needsMicrophone && m_microphoneMissing )
  {
    // Nothing to answer with: the caller reads why within a second instead of waiting out a ring, this side learns of it
    // from the missed attempt.
    auto_answer = answerByItself( inviter, invitation.sessionId, PluginInvitationAnswer::Answer::NoMicrophone );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "answered noMicrophone to user id" << user_id << "-- mode" << invitation.modeId << "of" << invitation.pluginId
                          << "needs a microphone and the interface lists none";
    writeMissedAttempt( inviter, missedAttemptFor( invitation.pluginId, invitation.modeId, invitation.sessionId, attempt_at, PluginMissedAttempt::Reason::NoMicrophone ) );
  }
  else
  {
    PluginSession* kept = keepRecord( recordFromInvitation( inviter, invitation, mode, attempt_at ) );
    kept->invitationMessageUuid = message.messageUuid();
    if( mode.rings )
      m_ringingInvitationMessages.insert( invitation.sessionId, message ); // a fact, for an interface that was not listening yet
    touchRecord( *kept );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "invited by user id" << user_id << "to session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) )
                          << "of plugin" << invitation.pluginId << "mode" << invitation.modeId;
  }
  emit inviteReceived( message, auto_answer );
}

QString PluginHost::answerByItself( const QUuid& inviter_uuid, const QUuid& session_id, PluginInvitationAnswer::Answer answer )
{
  PluginInvitationAnswer own;
  own.sessionId = session_id;
  own.answer = answer;
  own.answeredAt = QDateTime::fromMSecsSinceEpoch( nowEpochMsecs() );
  sendAnswer( inviter_uuid, own );
  return PluginInvitationAnswer::answerName( answer );
}

PluginSession PluginHost::recordFromInvitation( const QUuid& inviter_uuid, const PluginInvitation& invitation, const PluginMode& mode, qint64 sent_at_msecs ) const
{
  const PluginInterface* plugin = findPlugin( invitation.pluginId );
  PluginSession record;
  record.sessionId = invitation.sessionId;
  record.pluginId = invitation.pluginId;
  record.pluginVersion = plugin != nullptr ? plugin->manifest().version : invitation.pluginVersion;
  record.modeId = invitation.modeId;
  record.inviterId = inviter_uuid;
  record.participants = { inviter_uuid, localUserId() };
  PluginInviteRecord own;
  own.userId = localUserId();
  own.sentAtMsecs = sent_at_msecs;
  own.expiresAtMsecs = invitation.expiresAt.isValid() ? invitation.expiresAt.toMSecsSinceEpoch() : 0;
  record.invites.append( own );
  record.state = PluginSessionState::Inviting;
  record.persistent = mode.persistent;
  record.createdAtMsecs = nowEpochMsecs();
  return record;
}

bool PluginHost::answerInvitation( const QUuid& inviter_uuid, const PluginInvitation& invitation, bool accept )
{
  const VNumber inviter_id = userIdOf( inviter_uuid );
  if( !invitation.isValid() || inviter_id == ID_INVALID || inviter_id == ID_LOCAL_USER )
    return false;
  if( invitation.expiresAt.isValid() && invitation.expiresAt.toMSecsSinceEpoch() <= nowEpochMsecs() )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "refusing to answer an invitation to session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) ) << "-- expired";
    return false;
  }

  const PluginMode mode = modeOf( invitation.pluginId, invitation.modeId );
  if( accept && m_core.userManager().findUser( inviter_id ).isE2eKeyChangeUnconfirmed() )
  {
    // Whoever holds the new key could hear the person's voice or see their screen.
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "cannot accept session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) )
                          << "-- the inviter's key change is not confirmed";
    return false;
  }
  if( accept && ( mode.id.isEmpty() || SmartPluginInvitePolicy::isSoloMode( mode ) || ( SmartPluginInvitePolicy::isLiveMode( mode ) && hasActiveLiveSession( invitation.pluginId ) ) ) )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "cannot accept session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) )
                          << ( mode.id.isEmpty() || SmartPluginInvitePolicy::isSoloMode( mode ) ? "-- no such plugin or mode to play with others here" : "-- a live session of the plugin is active here" );
    return false;
  }
  PluginSession* record = findRecord( invitation.sessionId );
  if( record == nullptr )
  {
    // A live invite after a restart, or one this side never kept: the block is enough to answer -- but an acceptance
    // over the per-contact cap would let a dropped invitation in through the chat's own card.
    if( accept && m_config.maxPendingInvitesFromContact > 0 && pendingInvitesReceivedFrom( inviter_uuid, invitation.pluginId ) >= m_config.maxPendingInvitesFromContact )
    {
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "cannot accept session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) ) << "--" << m_config.maxPendingInvitesFromContact << "invitations already pending from this contact";
      return false;
    }
    record = keepRecord( recordFromInvitation( inviter_uuid, invitation, mode, nowEpochMsecs() ) );
  }
  PluginInviteRecord* own = record->findInvite( localUserId() );
  if( !record->isInviting() || record->inviterId != inviter_uuid || own == nullptr || !own->isPending() )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) ) << "is not waiting for our answer";
    return false;
  }

  PluginInvitationAnswer answer;
  answer.sessionId = invitation.sessionId;
  answer.answer = accept ? PluginInvitationAnswer::Answer::Accept : PluginInvitationAnswer::Answer::Decline;
  answer.answeredAt = QDateTime::fromMSecsSinceEpoch( nowEpochMsecs() );
  if( !sendAnswer( inviter_uuid, answer ) )
    return false;
  record = findRecord( invitation.sessionId ); // Core's signals fired in there: a slot may have reached back
  own = record != nullptr ? record->findInvite( localUserId() ) : nullptr;
  if( own == nullptr || !own->isPending() )
    return true; // answered; what the slot did to the session stands

  own->state = accept ? PluginInviteRecord::State::Accepted : PluginInviteRecord::State::Declined;
  own->answeredAtMsecs = nowEpochMsecs();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << ( accept ? "accepted" : "declined" ) << "the invitation to session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) ) << "from user id" << inviter_id;
  if( accept )
    touchRecord( *record ); // Start will come
  else
    closeRecord( *record, PluginSessionControlPayload::Reason::Declined );
  return true;
}

bool PluginHost::sendAnswer( const QUuid& inviter_uuid, const PluginInvitationAnswer& answer )
{
  const VNumber inviter_id = userIdOf( inviter_uuid );
  if( inviter_id == ID_INVALID )
    return false;
  return m_core.sendPluginInvitationAnswer( inviter_id, answer ).isPluginInvitationAnswer();
}

void PluginHost::onInvitationAnswerReceived( VNumber user_id, const ChatMessage& message )
{
  const PluginInvitationAnswer& answer = message.pluginInvitationAnswer();
  const QUuid sender = uuidOf( user_id );
  PluginSession* record = answer.isValid() ? findRecord( answer.sessionId ) : nullptr;
  if( record == nullptr || record->inviterId != localUserId() )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "ignoring an answer from user id" << user_id << "for a session this side is not putting together";
    return;
  }
  if( const PluginSessionRuntime* runtime = findRuntime( record->sessionId ); runtime != nullptr && runtime->resumeOffers.contains( sender ) )
  {
    answerToResumeOffer( record->sessionId, sender, answer.answer == PluginInvitationAnswer::Answer::Accept );
    return;
  }
  PluginInviteRecord* invite = record->findInvite( sender );
  if( !record->isInviting() || invite == nullptr || !invite->isPending() )
  {
    // Answered after the session started, ended, the seat expired or went to someone else: an acceptance leaves a record there, which closes on this End
    // (a decline, busy or unavailable left none).
    if( invite != nullptr && answer.answer == PluginInvitationAnswer::Answer::Accept )
      sendEnd( record->sessionId, user_id, PluginSessionControlPayload::Reason::Expired );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "late answer from user id" << user_id << "for session" << qPrintable( answer.sessionId.toString( QUuid::WithoutBraces ) ) << "-- not pending";
    return;
  }

  invite->state = stateForAnswer( answer.answer );
  invite->answeredAtMsecs = nowEpochMsecs();
  // No system line here: the answer is a persisted chat message, which the UI draws as the line
  // ("Paola declined the invitation to Chess (Blitz)") on both sides, a restart included.
  if( invite->state != PluginInviteRecord::State::Accepted )
    record->participants.removeAll( sender );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "user id" << user_id << "answered" << qPrintable( PluginInviteRecord::stateName( invite->state ) )
                        << "to session" << qPrintable( record->sessionId.toString( QUuid::WithoutBraces ) );
  touchRecord( *record );
  emit inviteAnswered( record->sessionId, sender, invite->state );
  advanceInviting( *record );
}

bool PluginHost::canStart( PluginSession& record, const PluginMode& mode, bool ignore_refused )
{
  int accepted = 0;
  QList<QUuid> gone_away; // told after the loop: a slot of inviteAnswered() may reach back into the record
  for( PluginInviteRecord& invite : record.invites )
  {
    if( invite.isPending() )
      return false;
    if( invite.state != PluginInviteRecord::State::Accepted )
      continue;
    if( SmartPluginInvitePolicy::isLiveMode( mode ) && m_core.userManager().findUserByUuid( invite.userId ).status() != User::Online )
    {
      // Everybody at the table now: a seat gone away is free again.
      invite.state = PluginInviteRecord::State::Unavailable;
      invite.answeredAtMsecs = nowEpochMsecs();
      record.participants.removeAll( invite.userId );
      gone_away.append( invite.userId );
      continue;
    }
    ++accepted;
  }
  if( !gone_away.isEmpty() )
  {
    touchRecord( record );
    for( const QUuid& user_uuid : std::as_const( gone_away ) )
    {
      // Told, so that its Accepted record closes (it waits in the outbox until the user is back): a fresh invitation may then reopen it.
      const VNumber user_id = userIdOf( user_uuid );
      if( user_id != ID_INVALID )
        sendEnd( record.sessionId, user_id, PluginSessionControlPayload::Reason::Unavailable );
      //: %1 is the person who had accepted the invitation, %2 the shared app.
      writeInviteLine( user_uuid, tr( "%1 is offline and cannot join %2 now." ).arg( nameOf( user_uuid ), readableNameOf( record ) ) );
      emit inviteAnswered( record.sessionId, user_uuid, PluginInviteRecord::State::Unavailable );
    }
  }
  if( !ignore_refused )
  {
    for( const PluginInviteRecord& invite : std::as_const( record.invites ) )
    {
      if( !invite.isOpen() && invite.state != PluginInviteRecord::State::Replaced )
        return false; // a refusal not replaced: the user picks somebody else, starts with the accepted, or the expiry ends it
    }
  }
  return accepted + 1 >= mode.minPlayers;
}

bool PluginHost::canStartWithAccepted( const QUuid& session_id ) const
{
  const PluginSession* record = findRecord( session_id );
  if( record == nullptr || !record->isInviting() || record->inviterId != localUserId() )
    return false;
  const PluginMode mode = modeOf( record->pluginId, record->modeId );
  if( mode.id.isEmpty() )
    return false;
  int accepted = 0;
  for( const PluginInviteRecord& invite : std::as_const( record->invites ) )
  {
    if( invite.isPending() )
      return false;
    if( invite.state != PluginInviteRecord::State::Accepted )
      continue;
    if( SmartPluginInvitePolicy::isLiveMode( mode ) && m_core.userManager().findUserByUuid( invite.userId ).status() != User::Online )
      continue; // canStart() marks it Unavailable on the start itself
    ++accepted;
  }
  return accepted + 1 >= mode.minPlayers;
}

bool PluginHost::startWithAccepted( const QUuid& session_id )
{
  if( !canStartWithAccepted( session_id ) )
    return false;
  PluginSession* record = findRecord( session_id );
  const PluginMode mode = modeOf( record->pluginId, record->modeId );
  if( !canStart( *record, mode, true ) )
    return false; // an accepted invitee went offline meanwhile (marked Unavailable there)
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "starting session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "with whoever accepted, on the inviter's word";
  launch( *record );
  return true;
}

void PluginHost::advanceInviting( PluginSession& record )
{
  if( !record.isInviting() || record.inviterId != localUserId() )
    return;
  const PluginMode mode = modeOf( record.pluginId, record.modeId );
  if( mode.id.isEmpty() )
    return;
  // A mode that rings starts with whoever answered: a seat that got a missed attempt, or declined, never holds the call.
  if( canStart( record, mode, mode.rings ) )
  {
    launch( record );
    return;
  }

  // Nothing pending, cannot start, and the latest expiry passed: it came to nothing.
  qint64 latest_expiry = 0;
  for( const PluginInviteRecord& invite : std::as_const( record.invites ) )
  {
    if( invite.isPending() )
      return;
    latest_expiry = std::max( latest_expiry, invite.expiresAtMsecs );
  }
  if( nowEpochMsecs() < latest_expiry )
    return;
  const QUuid session_id = record.sessionId;
  for( const PluginInviteRecord& invite : std::as_const( record.invites ) )
  {
    if( invite.state == PluginInviteRecord::State::Accepted )
    {
      const VNumber user_id = userIdOf( invite.userId );
      if( user_id != ID_INVALID )
      {
        sendEnd( session_id, user_id, PluginSessionControlPayload::Reason::Expired );
        writeInviteLine( invite.userId, tr( "%1 did not start: the other invitations came to nothing." ).arg( readableNameOf( record ) ) );
      }
    }
  }
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "came to nothing: expired";
  closeRecord( record, PluginSessionControlPayload::Reason::Expired );
}

QUuid PluginHost::groupChatFor( const QList<QUuid>& participants, const QString& group_name )
{
  VNumberSet members;
  for( const QUuid& participant : participants )
  {
    const VNumber user_id = participant == localUserId() ? ID_LOCAL_USER : userIdOf( participant );
    if( user_id == ID_INVALID )
      return QUuid();
    members.add( user_id );
  }
  for( const Group& group : m_core.groupManager().customGroups() )
  {
    if( group.usersId() == members )
      return group.privateUuid(); // "tressette on Thursdays": reused
  }
  QList<VNumber> invitees;
  for( VNumber member_id : members )
  {
    if( member_id != ID_LOCAL_USER )
      invitees.append( member_id );
  }
  const QString name = TextRules::validateName( group_name ) == TextRules::NameProblem::None ? group_name : QStringLiteral( "Game" );
  const Group created = m_core.createCustomGroup( name, QString(), invitees, QString() );
  return created.privateUuid();
}

void PluginHost::launch( PluginSession& record )
{
  QList<QUuid> participants = { localUserId() };
  for( const PluginInviteRecord& invite : std::as_const( record.invites ) )
  {
    if( invite.state == PluginInviteRecord::State::Accepted )
      participants.append( invite.userId );
  }
  record.participants = participants;
  record.chatId = participants.size() > 2 ? groupChatFor( participants, findPlugin( record.pluginId )->manifest().name ) : QUuid();
  record.state = PluginSessionState::Active;
  if( !startSession( record ) )
  {
    // The plugin refused: whoever accepted holds a record waiting for the Start, and must hear it is over.
    record.state = PluginSessionState::Inviting;
    sendEndToAll( record.sessionId, participants, PluginSessionControlPayload::Reason::Error );
    closeRecord( record, PluginSessionControlPayload::Reason::Error );
    return;
  }
  PluginSessionRuntime* runtime = findRuntime( record.sessionId );
  if( runtime == nullptr )
    return; // ended by the plugin inside onStarted()
  writeSessionLine( record, tr( "%1 started." ).arg( readableNameOf( record ) ) ); // the invited side writes its own on the Start
  for( const QUuid& participant : std::as_const( participants ) )
  {
    if( participant != localUserId() )
      sendStart( *runtime, participant );
  }
}

Message PluginHost::startMessageFor( const PluginSessionRuntime& runtime, const QUuid& participant ) const
{
  PluginSessionControlPayload control;
  control.setSessionId( runtime.record->sessionId );
  control.setAction( PluginSessionControlPayload::Action::Start );
  control.setChatId( runtime.record->chatId );
  control.setParticipants( runtime.record->participants );
  // The key leaves only on a link of our own: through a relay it would be read, E2E or not the relay path is not the channel's for now.
  if( runtime.liveChannel && isDirectlyLinked( participant ) )
    runtime.liveChannel->writeMaterialInto( participant, control );
  return Message( Message::Type::PluginData, packPluginData( PluginDataKind::SessionControl, control.toByteArray() ) );
}

void PluginHost::sendStart( PluginSessionRuntime& runtime, const QUuid& participant )
{
  for( const PluginSessionRuntime::PendingSend& pending : std::as_const( runtime.pending ) )
  {
    if( pending.sequence == c_startSequence && pending.recipientId == participant )
      return; // already on its way, re-posted by the tick
  }
  PluginSessionRuntime::PendingSend pending;
  pending.sequence = c_startSequence;
  pending.recipientId = participant;
  pending.deliveryClass = DeliveryClass::Durable; // no message kept: postPending() builds it at every post
  runtime.pending.append( pending );
  postPending( runtime, runtime.pending.last(), true );
}

void PluginHost::sendEndToAll( const QUuid& session_id, const QList<QUuid>& participants, PluginSessionControlPayload::Reason reason )
{
  // A refusal of a Start we were invited to goes to everybody the Start named, not to the inviter alone: at a table of
  // three or more the inviter closes its session on our End without relaying it (a peer's End is the peer's to spread),
  // so we spread ours. **Each person once**: the list may be a peer's own, naming one of them 256 times.
  QSet<QUuid> told;
  for( const QUuid& participant : participants )
  {
    if( told.contains( participant ) )
      continue;
    told.insert( participant );
    const VNumber user_id = userIdOf( participant );
    if( participant != localUserId() && user_id != ID_INVALID )
      sendEnd( session_id, user_id, reason );
  }
}

void PluginHost::sendEnd( const QUuid& session_id, VNumber user_id, PluginSessionControlPayload::Reason reason )
{
  PluginSessionControlPayload control;
  control.setSessionId( session_id );
  control.setAction( PluginSessionControlPayload::Action::End );
  control.setReason( reason );
  m_core.postPluginMessage( user_id, Message( Message::Type::PluginData, packPluginData( PluginDataKind::SessionControl, control.toByteArray() ) ), SmartOutbox::Kind::Fresh );
}

bool PluginHost::hasActiveLiveSession( const QString& plugin_id ) const
{
  for( const PluginSessionRuntime* runtime : m_sessions )
  {
    if( runtime->isLiveMode && runtime->record != nullptr && runtime->record->pluginId == plugin_id )
      return true;
  }
  return false;
}

QUuid PluginHost::activeSoloSession( const QString& plugin_id ) const
{
  for( const PluginSessionRuntime* runtime : m_sessions )
  {
    if( runtime->record == nullptr || runtime->record->pluginId != plugin_id )
      continue;
    if( SmartPluginInvitePolicy::isSoloMode( modeOf( plugin_id, runtime->record->modeId ) ) )
      return runtime->record->sessionId;
  }
  return QUuid();
}

QUuid PluginHost::playAlone( const QString& plugin_id, const QString& mode_id, bool* already_running )
{
  if( already_running != nullptr )
    *already_running = false;
  const QUuid running = activeSoloSession( plugin_id );
  if( !running.isNull() )
  {
    if( already_running != nullptr )
      *already_running = true;
    return running;
  }
  for( const PluginSession* record : std::as_const( m_records ) )
  {
    if( record->pluginId != plugin_id || record->state != PluginSessionState::Suspended || !SmartPluginInvitePolicy::isSoloMode( modeOf( plugin_id, record->modeId ) ) )
      continue;
    const QUuid aside = record->sessionId;
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "picks up session" << qPrintable( aside.toString( QUuid::WithoutBraces ) ) << "of" << plugin_id << "played alone, put aside";
    return resumeSession( aside ) ? aside : QUuid();
  }
  return openSession( plugin_id, mode_id, {}, QUuid() );
}

bool PluginHost::isBusyFor( const QString& plugin_id, const PluginMode& mode ) const
{
  if( SmartPluginInvitePolicy::isSoloMode( mode ) )
    return !activeSoloSession( plugin_id ).isNull();
  return SmartPluginInvitePolicy::isLiveMode( mode ) && hasActiveLiveSession( plugin_id );
}

QString PluginHost::readableNameOf( const PluginSession& record ) const
{
  const PluginInterface* plugin = findPlugin( record.pluginId );
  if( plugin == nullptr )
    return QStringLiteral( "%1 (%2)" ).arg( record.pluginId, record.modeId );
  const PluginMode mode = plugin->manifest().mode( record.modeId );
  const QString mode_name = mode.id.isEmpty() ? record.modeId : mode.name;
  if( mode_name == plugin->manifest().name )
    return mode_name; // one name, never "Screen sharing (Screen sharing)"
  return QStringLiteral( "%1 (%2)" ).arg( plugin->manifest().name, mode_name );
}

QString PluginHost::nameOf( const QUuid& user_uuid ) const
{
  const User user = user_uuid == localUserId() ? m_core.userManager().localUser() : m_core.userManager().findUserByUuid( user_uuid );
  return user.isValid() && !user.profile().displayName().isEmpty() ? user.profile().displayName() : user_uuid.toString( QUuid::WithoutBraces );
}

void PluginHost::writeInviteLine( const QUuid& user_uuid, const QString& text )
{
  const VNumber user_id = userIdOf( user_uuid );
  if( user_id != ID_INVALID )
    m_core.addPluginSystemLine( user_id, text );
}

void PluginHost::writeCallLength( const PluginSession& record, qint64 length )
{
  // **The row, not the record**: a call's record is never saved, so after a restart its card reads what is known from here.
  if( record.startedAtMsecs <= 0 || !modeOf( record.pluginId, record.modeId ).rings )
    return;
  if( record.inviterId == localUserId() )
  {
    for( const PluginInviteRecord& invite : record.invites )
    {
      if( invite.state == PluginInviteRecord::State::Accepted && !invite.messageUuid.isNull() )
        m_core.writeCallLength( userIdOf( invite.userId ), invite.messageUuid, length );
    }
    return;
  }
  m_core.writeCallLength( userIdOf( record.inviterId ), record.invitationMessageUuid, length );
}

void PluginHost::writeSessionLine( const PluginSession& record, const QString& text )
{
  // A mode that rings has one row per session, its card: started, ended and how long are the card's to say.
  if( modeOf( record.pluginId, record.modeId ).rings )
    return;
  if( !record.chatId.isNull() )
  {
    const Group group = m_core.groupManager().findGroupByUuid( record.chatId );
    if( group.isValid() )
      m_core.addPluginSystemLine( group.id(), text );
    return;
  }
  for( const QUuid& participant : record.participants )
  {
    if( participant != localUserId() )
      writeInviteLine( participant, text );
  }
}

// The records

PluginSession* PluginHost::keepRecord( const PluginSession& record )
{
  PluginSession* kept = m_records.value( record.sessionId, nullptr );
  if( kept == nullptr )
  {
    kept = new PluginSession( record );
    m_records.insert( record.sessionId, kept );
  }
  else
  {
    *kept = record;
  }
  emit recordChanged( record.sessionId );
  return kept;
}

PluginSession* PluginHost::findRecord( const QUuid& session_id ) const
{
  return m_records.value( session_id, nullptr );
}

void PluginHost::touchRecord( PluginSession& record )
{
  saveRecord( record );
  emit recordChanged( record.sessionId );
}

void PluginHost::saveRecord( PluginSession& record )
{
  record.updatedAtMsecs = nowEpochMsecs();
  if( record.persistent )
    emit sessionSaveRequested( record );
}

void PluginHost::closeRecord( PluginSession& record, PluginSessionControlPayload::Reason reason )
{
  const QUuid session_id = record.sessionId;
  // The close on the run's own monotonic clock when it ran here: a wall clock corrected during a call never makes its length.
  const PluginSessionRuntime* running = findRuntime( session_id );
  const qint64 ended_at = running != nullptr ? running->startedAtEpochMsecs + std::max<qint64>( 0, m_nowMsecs() - running->startedAtMonotonicMsecs ) : nowEpochMsecs();
  // An offer to continue still standing is for a table that is gone: its invitation, if still queued, is withdrawn below.
  QList<std::pair<QUuid, QUuid>> offers_to_withdraw; // guest, message
  if( running != nullptr )
  {
    for( auto it = running->resumeOffers.constBegin(); it != running->resumeOffers.constEnd(); ++it )
    {
      if( !it->messageUuid.isNull() )
        offers_to_withdraw.append( { it.key(), it->messageUuid } );
    }
  }
  if( m_sessions.contains( session_id ) )
    stopRuntime( session_id, false, reason );
  for( qsizetype i = m_savedOutbox.size() - 1; i >= 0; --i )
  {
    if( m_savedOutbox.at( i ).sessionId != session_id )
      continue;
    emit outboxEntryRemovalRequested( session_id, m_savedOutbox.at( i ).recipientId, m_savedOutbox.at( i ).sequence );
    m_savedOutbox.removeAt( i );
  }
  m_heldNoticeHighWater.remove( session_id );
  m_ringingInvitationMessages.remove( session_id );
  record.state = PluginSessionState::Ended;
  record.endedAtMsecs = ended_at;
  record.endReason = reason;
  touchRecord( record );
  if( record.startedAtMsecs > 0 && record.endedAtMsecs >= record.startedAtMsecs )
    writeCallLength( record, record.endedAtMsecs - record.startedAtMsecs );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "ended:" << qPrintable( PluginSessionControlPayload::reasonToString( reason ) );
  emit sessionEnded( session_id, reason );
  // Core's signals fire in there: after the record is closed, never inside a loop over the offers.
  for( const auto& [ guest, message_uuid ] : std::as_const( offers_to_withdraw ) )
  {
    if( m_core.withdrawUndeliveredChatMessage( userIdOf( guest ), message_uuid ) )
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "withdrew the undelivered offer to continue" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "to" << qPrintable( guest.toString( QUuid::WithoutBraces ) );
  }
}

void PluginHost::forgetRecord( const QUuid& session_id )
{
  PluginSession* record = m_records.take( session_id );
  if( record == nullptr )
    return;
  if( record->persistent )
    emit sessionRemovalRequested( session_id );
  m_heldNoticeHighWater.remove( session_id );
  m_ringingInvitationMessages.remove( session_id );
  delete record;
  emit recordChanged( session_id );
}

QList<ChatMessage> PluginHost::ringingInvitations() const
{
  QList<QPair<qint64, ChatMessage>> ringing;
  for( auto it = m_ringingInvitationMessages.cbegin(); it != m_ringingInvitationMessages.cend(); ++it )
  {
    const PluginSession* record = findRecord( it.key() );
    if( record == nullptr || !record->isInviting() || record->inviterId == localUserId() )
      continue; // started, ended, or never ours to answer: the entry waits for the record's end
    if( isOwnInvitationExpired( *record, nowEpochMsecs() ) )
      continue; // past its expiry by our clock: the heartbeat closes it next
    ringing.append( { record->createdAtMsecs, it.value() } );
  }
  std::ranges::sort( ringing, []( const auto& a, const auto& b ) { return a.first < b.first; } );
  QList<ChatMessage> messages;
  for( const auto& entry : std::as_const( ringing ) )
    messages.append( entry.second );
  return messages;
}

bool PluginHost::isOwnInvitationExpired( const PluginSession& record, qint64 now_msecs ) const
{
  const PluginInviteRecord* own = record.findInvite( localUserId() );
  return own != nullptr && own->isPending() && own->expiresAtMsecs != 0 && own->expiresAtMsecs <= now_msecs;
}

qint64 PluginHost::nowEpochMsecs() const
{
  return m_core.clockGuard().nowUtc().toMSecsSinceEpoch();
}

// Sessions

QUuid PluginHost::openSession( const QString& plugin_id, const QString& mode_id, const QList<QUuid>& participants, const QUuid& chat_id, const QUuid& session_id )
{
  const PluginInterface* plugin = findPlugin( plugin_id );
  const PluginMode mode = modeOf( plugin_id, mode_id );
  if( plugin == nullptr || mode.id.isEmpty() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot open a session of unknown plugin" << plugin_id << "or mode" << mode_id;
    return QUuid();
  }
  if( !mode.offeredHere )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot open a session of" << plugin_id << "mode" << mode_id << "-- this build only joins it when invited";
    return QUuid();
  }
  const bool alone = std::ranges::all_of( participants, [ this ]( const QUuid& participant ) { return participant.isNull() || participant == localUserId(); } );
  if( SmartPluginInvitePolicy::isSoloMode( mode ) != alone )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot open a session of" << plugin_id << "mode" << mode_id
                           << ( alone ? "-- it is played with others, and nobody else takes part" : "-- it is played alone, and others were named" );
    return QUuid();
  }
  if( isBusyFor( plugin_id, mode ) )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot open a session of" << plugin_id << "mode" << mode_id << "while another of its kind is active";
    return QUuid();
  }
  if( SmartPluginInvitePolicy::isLiveMode( mode ) && hasUnconfirmedKeyAmong( participants ) )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot open a live session of" << plugin_id << "-- a participant's key change is not confirmed";
    return QUuid();
  }

  PluginSession record;
  record.sessionId = session_id.isNull() ? QUuid::createUuid() : session_id;
  record.pluginId = plugin_id;
  record.pluginVersion = plugin->manifest().version;
  record.modeId = mode_id;
  record.chatId = alone ? QUuid() : chat_id; // a session for one lives in no conversation
  record.inviterId = localUserId();
  if( !alone )
    record.participants = participants;
  if( !record.participants.contains( localUserId() ) )
    record.participants.prepend( localUserId() );
  record.state = PluginSessionState::Active;
  record.persistent = mode.persistent;
  record.createdAtMsecs = nowEpochMsecs();
  record.updatedAtMsecs = record.createdAtMsecs;

  const PluginSession* existing = findRecord( record.sessionId );
  if( existing != nullptr && !existing->isEnded() && existing->state != PluginSessionState::Inviting )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( record.sessionId.toString( QUuid::WithoutBraces ) ) << "is already open";
    return QUuid();
  }
  const std::optional<PluginSession> previous = existing != nullptr ? std::optional<PluginSession>( *existing ) : std::nullopt;
  PluginSession& kept = *keepRecord( record );
  if( !startSession( kept ) )
  {
    restoreOrForget( kept.sessionId, previous ); // the record that was there (Inviting, Ended) stays as it was
    return QUuid();
  }
  return record.sessionId;
}

bool PluginHost::adoptSession( const PluginSession& record )
{
  if( !record.isValid() || !record.hasParticipant( localUserId() ) )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refusing to adopt an invalid session record, or one this user is not part of";
    return false;
  }
  const PluginMode mode = modeOf( record.pluginId, record.modeId );
  if( mode.id.isEmpty() || SmartPluginInvitePolicy::isSoloMode( mode ) )
    return false; // a mode for one is never started by someone else
  if( SmartPluginInvitePolicy::isLiveMode( mode ) && hasActiveLiveSession( record.pluginId ) )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot adopt a live session of" << record.pluginId << "while another is active";
    return false;
  }
  if( SmartPluginInvitePolicy::isLiveMode( mode ) && hasUnconfirmedKeyAmong( record.participants ) )
  {
    // Accepted before the change, started after it: whoever holds the new key could hear or see the person.
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot adopt a live session of" << record.pluginId << "-- a participant's key change is not confirmed";
    return false;
  }
  const PluginSession* existing = findRecord( record.sessionId );
  if( existing != nullptr && existing->state == PluginSessionState::Active )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( record.sessionId.toString( QUuid::WithoutBraces ) ) << "is already open";
    return false;
  }
  const std::optional<PluginSession> previous = existing != nullptr ? std::optional<PluginSession>( *existing ) : std::nullopt;
  PluginSession active = record;
  active.state = PluginSessionState::Active;
  active.persistent = mode.persistent;
  if( active.createdAtMsecs == 0 )
    active.createdAtMsecs = nowEpochMsecs();
  PluginSession& kept = *keepRecord( active );
  if( !startSession( kept ) )
  {
    restoreOrForget( kept.sessionId, previous ); // never an Active record with no runtime
    return false;
  }
  return true;
}

void PluginHost::restoreOrForget( const QUuid& session_id, const std::optional<PluginSession>& previous )
{
  if( previous.has_value() )
    touchRecord( *keepRecord( *previous ) );
  else
    forgetRecord( session_id );
}

bool PluginHost::startSession( PluginSession& record )
{
  if( m_sessions.contains( record.sessionId ) )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( record.sessionId.toString( QUuid::WithoutBraces ) ) << "is already open";
    return false;
  }

  PluginInterface* plugin = findPlugin( record.pluginId );
  const PluginMode mode = plugin != nullptr ? plugin->manifest().mode( record.modeId ) : PluginMode();
  if( plugin == nullptr || mode.id.isEmpty() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot start a session of plugin" << record.pluginId << "mode" << record.modeId << "-- unknown here";
    return false;
  }

  std::unique_ptr<PluginSessionRuntime> runtime = std::make_unique<PluginSessionRuntime>(); // owned by m_sessions once started, freed on any refusal below
  runtime->record = &record;
  runtime->isLiveMode = SmartPluginInvitePolicy::isLiveMode( mode ) && !SmartPluginInvitePolicy::isSoloMode( mode );
  runtime->endpoint = std::make_unique<PluginHostSessionEndpoint>( *this, record.sessionId );
  runtime->session.reset( plugin->createSession( record.sessionId, record.modeId, runtime->endpoint.get() ) );
  if( !runtime->session )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "plugin" << record.pluginId << "refused a session in mode" << record.modeId;
    return false;
  }
  if( QObject* state_object = runtime->session->stateObject(); state_object != nullptr )
  {
    runtime->stateWatch = std::make_unique<PluginSessionStateWatch>( state_object, m_nowMsecs );
    connect( runtime->stateWatch.get(), &PluginSessionStateWatch::maybeChanged, this,
             [ this, session_id = record.sessionId ]() { emit sessionStateMaybeChanged( session_id ); } );
  }

  // The rows saved for this session before this run, or put aside by a suspend: theirs again, in the order they were sent.
  for( qsizetype i = 0; i < m_savedOutbox.size(); ++i )
  {
    const PluginOutboxEntry entry = m_savedOutbox.at( i ); // a copy: a slot of the removal below may reach back
    if( entry.sessionId != record.sessionId )
      continue;
    bool ok = false;
    const Message message( Message::Type::PluginData, entry.messageBytes );
    PluginDataKind kind = PluginDataKind::Data;
    const QByteArray payload_bytes = unpackPluginData( entry.messageBytes, &kind, &ok );
    if( ok && kind == PluginDataKind::Data )
    {
      PluginSessionRuntime::PendingSend pending;
      pending.sequence = entry.sequence;
      pending.recipientId = entry.recipientId;
      pending.deliveryClass = DeliveryClass::Durable;
      pending.message = message;
      runtime->pending.append( pending );
      record.nextSequence = std::max( record.nextSequence, entry.sequence + 1 );
    }
    else
    {
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "dropping an unreadable plugin_outbox row of session" << qPrintable( record.sessionId.toString( QUuid::WithoutBraces ) )
                             << "sequence" << entry.sequence << "-- its row goes too";
      emit outboxEntryRemovalRequested( entry.sessionId, entry.recipientId, entry.sequence );
    }
  }
  m_savedOutbox.removeIf( [ &record ]( const PluginOutboxEntry& entry ) { return entry.sessionId == record.sessionId; } );

  if( mode.needsLiveChannel )
    openLiveChannel( *runtime );

  record.state = PluginSessionState::Active;
  runtime->startedAtEpochMsecs = nowEpochMsecs();
  runtime->startedAtMonotonicMsecs = m_nowMsecs();
  if( record.startedAtMsecs == 0 )
    record.startedAtMsecs = runtime->startedAtEpochMsecs;
  touchRecord( record );
  writeCallLength( record, ChatMessage::c_callInterrupted ); // until its end writes the length: a call BeeBEEP never closed reads "Interrupted"
  m_heldNoticeHighWater.remove( record.sessionId );
  const qsizetype pending_count = runtime->pending.size();
  const bool runtime_is_live = runtime->isLiveMode;
  m_sessions.insert( record.sessionId, runtime.release() );

  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( record.sessionId.toString( QUuid::WithoutBraces ) ) << "of plugin" << record.pluginId
                        << "mode" << record.modeId << "started with" << record.participants.size() << "participant(s), " << pending_count << "durable message(s) pending";

  if( runtime_is_live )
  {
    // Before sessionStarted(): nothing waiting behind this ring may ring for a moment once it is answered.
    closeOtherLiveInvitations( record.sessionId );
    if( findRuntime( record.sessionId ) == nullptr )
      return true; // a slot of Core's, reached back in there, ended it
  }

  const PluginSession snapshot = record;
  emit sessionStarted( snapshot );

  // A slot of sessionStarted() may end or suspend the session (the UI refusing it): the runtime is looked up again before the first callback,
  // and from here on after each one, since any callback may end the session too.
  PluginSessionRuntime* just_started = findRuntime( snapshot.sessionId );
  if( just_started == nullptr )
    return true;
  just_started->session->onStarted( sessionParticipants( snapshot.sessionId ) );
  if( findRuntime( snapshot.sessionId ) == nullptr )
    return true; // ended by the plugin inside onStarted(): sessionEnded() already went out
  for( const QUuid& participant : snapshot.participants )
  {
    if( participant != localUserId() && !tellPathIfChanged( snapshot.sessionId, participant ) )
      return true;
  }
  PluginSessionRuntime* still_open = findRuntime( snapshot.sessionId );
  if( still_open != nullptr )
  {
    for( PluginSessionRuntime::PendingSend& pending : still_open->pending )
      postPending( *still_open, pending, false );
  }
  return true;
}

void PluginHost::closeOtherLiveInvitations( const QUuid& started_session_id )
{
  const PluginSession* started = findRecord( started_session_id );
  if( started == nullptr )
    return;
  const QString plugin_id = started->pluginId;
  // Collected first: an answer and a missed attempt fire Core's signals, whose slots may reach back into the records.
  // Only the same plugin's: a screen share being offered stays open when a call starts.
  QList<QUuid> session_ids;
  for( const PluginSession* record : std::as_const( m_records ) )
  {
    if( record->sessionId != started_session_id && record->pluginId == plugin_id && record->isInviting()
        && SmartPluginInvitePolicy::isLiveMode( modeOf( record->pluginId, record->modeId ) ) )
      session_ids.append( record->sessionId );
  }
  for( const QUuid& session_id : std::as_const( session_ids ) )
  {
    PluginSession* record = findRecord( session_id );
    if( record == nullptr || !record->isInviting() )
      continue;
    if( record->inviterId == localUserId() )
    {
      // Ours, still putting its table together: it could never start beside this one.
      QList<QUuid> seated;
      for( const PluginInviteRecord& invite : std::as_const( record->invites ) )
      {
        if( invite.isOpen() )
          seated.append( invite.userId );
      }
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "ends its own invitation to session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "-- a live session started here";
      sendEndToAll( session_id, seated, PluginSessionControlPayload::Reason::Busy );
      closeRecord( *record, PluginSessionControlPayload::Reason::Busy );
      continue;
    }
    PluginInviteRecord* own = record->findInvite( localUserId() );
    if( own == nullptr || !own->isOpen() )
      continue;
    const QUuid inviter = record->inviterId;
    const PluginMode mode = modeOf( record->pluginId, record->modeId );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "answers busy to session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "-- a live session started here";
    if( own->isPending() )
    {
      // The same answer as to one arriving now; the ring it was is told by its missed attempt.
      const QString mode_id = record->modeId;
      const qint64 sent_at_msecs = own->sentAtMsecs;
      answerByItself( inviter, session_id, PluginInvitationAnswer::Answer::Busy );
      record = findRecord( session_id ); // Core's signals fired in there: a slot may have reached back
      own = record != nullptr ? record->findInvite( localUserId() ) : nullptr;
      if( own == nullptr || !record->isInviting() )
        continue;
      own->state = PluginInviteRecord::State::Busy;
      own->answeredAtMsecs = nowEpochMsecs();
      if( mode.rings )
      {
        writeMissedAttempt( inviter, missedAttemptFor( plugin_id, mode_id, session_id, sent_at_msecs, PluginMissedAttempt::Reason::Busy ) );
        record = findRecord( session_id ); // Core's signals fired in there
        if( record == nullptr || !record->isInviting() )
          continue;
      }
    }
    else if( const VNumber inviter_id = userIdOf( inviter ); inviter_id != ID_INVALID )
      sendEnd( session_id, inviter_id, PluginSessionControlPayload::Reason::Busy ); // accepted, its Start not here yet
    closeRecord( *record, PluginSessionControlPayload::Reason::Busy );
  }
}

void PluginHost::stopRuntime( const QUuid& session_id, bool keep_durables, PluginSessionControlPayload::Reason reason )
{
  std::unique_ptr<PluginSessionRuntime> stopped( m_sessions.take( session_id ) );
  if( !stopped )
    return;
  for( const PluginSessionRuntime::PendingSend& pending : std::as_const( stopped->pending ) )
  {
    if( pending.deliveryClass != DeliveryClass::Durable || pending.sequence == c_startSequence )
      continue;
    if( keep_durables )
    {
      PluginOutboxEntry entry;
      entry.sessionId = session_id;
      entry.recipientId = pending.recipientId;
      entry.sequence = pending.sequence;
      entry.messageBytes = pending.message.data();
      entry.createdAtMsecs = nowEpochMsecs();
      m_savedOutbox.append( entry ); // its row is still there: claimed again on resume
    }
    else
    {
      emit outboxEntryRemovalRequested( session_id, pending.recipientId, pending.sequence );
    }
  }
  if( stopped->liveChannel )
  {
    stopped->liveChannel.reset(); // closed now (nothing sent or received after this), deleted on the next event-loop turn
    if( stopped->liveChannelReadyTold )
      stopped->session->onLiveChannelClosed();
  }
  if( keep_durables )
    stopped->session->onSuspended();
  else
    stopped->session->onEnded( reason );
  stopped.reset(); // the session object and its endpoint go together, after the last call
}

bool PluginHost::endSession( const QUuid& session_id, PluginSessionControlPayload::Reason reason )
{
  return endSessionSaying( session_id, reason, QString() );
}

bool PluginHost::endSessionSaying( const QUuid& session_id, PluginSessionControlPayload::Reason reason, const QString& line )
{
  PluginSession* record = findRecord( session_id );
  if( record == nullptr || record->isEnded() )
    return false;

  // A mode that rings: a pending invitee is ringing, and must stop now, not at the expiry.
  const bool rings = modeOf( record->pluginId, record->modeId ).rings;
  for( const QUuid& participant : std::as_const( record->participants ) )
  {
    const VNumber user_id = userIdOf( participant );
    if( participant == localUserId() || user_id == ID_INVALID )
      continue;
    if( record->isInviting() && record->inviterId == localUserId() )
    {
      const PluginInviteRecord* invite = record->findInvite( participant );
      const bool ringing = rings && invite != nullptr && invite->isPending();
      if( !ringing && ( invite == nullptr || invite->state != PluginInviteRecord::State::Accepted ) )
        continue; // a pending invitee holds nothing to end; a late answer is told then
    }
    sendEnd( session_id, user_id, reason );
  }
  if( record->state == PluginSessionState::Active || record->state == PluginSessionState::Suspended )
    writeSessionLine( *record, line.isEmpty() ? tr( "%1 ended." ).arg( readableNameOf( *record ) ) : line );
  record->endedHere = true;
  closeRecord( *record, reason );
  return true;
}

bool PluginHost::suspendSession( const QUuid& session_id )
{
  PluginSession* record = findRecord( session_id );
  if( record == nullptr || record->state != PluginSessionState::Active || !record->persistent || !m_sessions.contains( session_id ) )
    return false;
  stopRuntime( session_id, true, PluginSessionControlPayload::Reason::None );
  record->state = PluginSessionState::Suspended;
  touchRecord( *record );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "suspended";
  emit sessionSuspended( session_id );
  return true;
}

bool PluginHost::resumeSession( const QUuid& session_id )
{
  PluginSession* record = findRecord( session_id );
  if( record == nullptr || record->state != PluginSessionState::Suspended )
    return false;
  const PluginMode mode = modeOf( record->pluginId, record->modeId );
  if( mode.id.isEmpty() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot resume session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "-- plugin" << record->pluginId << "is not here";
    return false;
  }
  if( isBusyFor( record->pluginId, mode ) )
    return false;
  if( !startSession( *record ) )
    return false;
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime != nullptr && record->inviterId == localUserId() )
  {
    // Whoever never got the Start gets it now; whoever has the session acks it again.
    for( const QUuid& participant : std::as_const( record->participants ) )
    {
      if( participant != localUserId() )
        sendStart( *runtime, participant );
    }
  }
  return true;
}

QList<PluginSession> PluginHost::sessions() const
{
  QList<PluginSession> records;
  records.reserve( m_records.size() );
  for( const PluginSession* record : m_records )
    records.append( *record );
  std::ranges::sort( records, []( const PluginSession& a, const PluginSession& b ) { return a.createdAtMsecs < b.createdAtMsecs; } );
  return records;
}

PluginSession PluginHost::session( const QUuid& session_id ) const
{
  const PluginSession* record = findRecord( session_id );
  return record != nullptr ? *record : PluginSession();
}

QUuid PluginHost::localUserId() const
{
  return m_core.userManager().localUser().privateUuid();
}

QObject* PluginHost::sessionStateObject( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  return runtime != nullptr && runtime->session ? runtime->session->stateObject() : nullptr;
}

QVariantMap PluginHost::sessionState( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  return runtime != nullptr && runtime->stateWatch ? runtime->stateWatch->state() : QVariantMap();
}

bool PluginHost::sessionStateHasObjects( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  return runtime != nullptr && runtime->stateWatch && runtime->stateWatch->hasObjectProperties();
}

bool PluginHost::refreshSessionStates()
{
  bool changed = false;
  for( PluginSessionRuntime* runtime : std::as_const( m_sessions ) )
  {
    if( runtime->stateWatch && runtime->stateWatch->refresh() )
      changed = true;
  }
  return changed;
}

PluginInvokeResult PluginHost::invokeSessionMethod( const QUuid& session_id, const QString& name, const QVariantList& args )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || !runtime->stateWatch )
  {
    PluginInvokeResult refused;
    refused.refusal = QStringLiteral( "the session does not run here" );
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refused to call" << qPrintable( name ) << "in session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) )
                           << "--" << qPrintable( refused.refusal );
    return refused;
  }
  return runtime->stateWatch->invoke( name, args );
}

void PluginHost::sendToGuiPart( const QUuid& session_id, const QVariant& value )
{
  if( findRuntime( session_id ) != nullptr )
    emit guiPartMessage( session_id, value );
}

void PluginHost::deliverGuiPartMessage( const QUuid& session_id, const QVariant& value )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime != nullptr && runtime->session )
    runtime->session->onGuiPartMessage( value );
}

qint64 PluginHost::sessionElapsedMsecs( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  return runtime != nullptr ? std::max<qint64>( 0, m_nowMsecs() - runtime->startedAtMonotonicMsecs ) : -1;
}

bool PluginHost::canMuteSession( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  return runtime != nullptr && runtime->session && runtime->session->canMute();
}

bool PluginHost::hasPendingDataFor( const QUuid& user_uuid ) const
{
  for( const PluginSessionRuntime* runtime : m_sessions )
  {
    if( std::ranges::any_of( runtime->pending, [ &user_uuid ]( const PluginSessionRuntime::PendingSend& pending ) { return pending.recipientId == user_uuid; } ) )
      return true;
  }
  return false;
}

bool PluginHost::isSessionMuted( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  return runtime != nullptr && runtime->session && runtime->session->canMute() && runtime->session->isMuted();
}

bool PluginHost::isCapturingScreen( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || runtime->record == nullptr || runtime->record->state != PluginSessionState::Active )
    return false;
  return runtime->record->inviterId == localUserId() && modeOf( runtime->record->pluginId, runtime->record->modeId ).capturesScreen;
}

bool PluginHost::setSessionMuted( const QUuid& session_id, bool muted )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || !runtime->session || !runtime->session->canMute() )
    return false;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << ( muted ? "mutes" : "unmutes" ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) );
  runtime->session->setMuted( muted );
  if( findRuntime( session_id ) != nullptr ) // any callback may end the session
    emit sessionMutedChanged( session_id );
  return true;
}

QList<PluginSessionOption> PluginHost::sessionOptions( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || !runtime->session || runtime->record == nullptr )
    return {};
  return modeOf( runtime->record->pluginId, runtime->record->modeId ).sessionOptions;
}

bool PluginHost::isSessionOptionOn( const QUuid& session_id, const QString& option_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  const QList<PluginSessionOption> options = sessionOptions( session_id );
  const bool declared = std::any_of( options.cbegin(), options.cend(), [ &option_id ]( const PluginSessionOption& option ) { return option.id == option_id; } );
  return declared && runtime->session->isSessionOptionOn( option_id );
}

bool PluginHost::setSessionOption( const QUuid& session_id, const QString& option_id, bool on )
{
  const QList<PluginSessionOption> options = sessionOptions( session_id );
  if( std::none_of( options.cbegin(), options.cend(), [ &option_id ]( const PluginSessionOption& option ) { return option.id == option_id; } ) )
    return false;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "turns option" << option_id << ( on ? "on" : "off" ) << "in session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) );
  findRuntime( session_id )->session->setSessionOption( option_id, on );
  if( findRuntime( session_id ) != nullptr ) // any callback may end the session
    emit sessionOptionChanged( session_id, option_id );
  return true;
}

void PluginHost::notifySessionMutedChanged( const QUuid& session_id )
{
  if( findRuntime( session_id ) != nullptr )
    emit sessionMutedChanged( session_id );
}

QList<PluginParticipant> PluginHost::sessionParticipants( const QUuid& session_id ) const
{
  const PluginSession* record = findRecord( session_id );
  if( record == nullptr )
    return {};

  QList<PluginParticipant> participants;
  participants.reserve( record->participants.size() );
  for( const QUuid& participant : record->participants )
  {
    const User user = participant == localUserId() ? m_core.userManager().localUser() : m_core.userManager().findUserByUuid( participant );
    participants.append( PluginParticipant{ participant, user.isValid() ? user.profile().displayName() : QString() } );
  }
  return participants;
}

QUuid PluginHost::sessionInviter( const QUuid& session_id ) const
{
  const PluginSession* record = findRecord( session_id );
  return record != nullptr ? record->inviterId : QUuid();
}

QList<QUuid> PluginHost::sessionIds() const
{
  return m_sessions.keys();
}

PluginSessionRuntime* PluginHost::findRuntime( const QUuid& session_id ) const
{
  return m_sessions.value( session_id, nullptr );
}

QUuid PluginHost::uuidOf( VNumber user_id ) const
{
  return m_core.userManager().findUser( user_id ).privateUuid();
}

VNumber PluginHost::userIdOf( const QUuid& user_uuid ) const
{
  if( user_uuid == localUserId() )
    return ID_LOCAL_USER;
  const User user = m_core.userManager().findUserByUuid( user_uuid );
  return user.isValid() ? user.id() : ID_INVALID;
}

// What a session asks

quint32 PluginHost::sendFromSession( const QUuid& session_id, const QUuid& recipient_id, const QByteArray& bytes, DeliveryClass delivery_class, quint32 deadline_msecs, SendPriority priority )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr )
    return 0;
  PluginSession& record = *runtime->record;
  if( !recipient_id.isNull() && ( recipient_id == localUserId() || !record.hasParticipant( recipient_id ) ) )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "asked to send to a user outside it -- refused";
    return 0;
  }

  QList<QUuid> recipients;
  if( recipient_id.isNull() )
  {
    for( const QUuid& participant : std::as_const( record.participants ) )
    {
      if( participant != localUserId() )
        recipients.append( participant );
    }
  }
  else
  {
    recipients.append( recipient_id );
  }
  // A session for one: nobody to send to, and no sequence spent on nothing.
  if( recipients.isEmpty() )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "asked to send with nobody else in it -- nothing sent";
    return 0;
  }

  const quint32 sequence = record.nextSequence++;
  // **Saved before the frame leaves**, whatever the class: a Fresh or a Bounded spends a number as a Durable does, and a
  // number the row does not cover would be handed out again after a restart -- a duplicate to the peer, dropped and acked.
  if( sequence >= record.sequenceReservedUpTo )
  {
    record.sequenceReservedUpTo = sequence + c_sequenceReservation;
    saveRecord( record );
  }
  const PluginDataPayload payload( session_id, sequence, delivery_class, delivery_class == DeliveryClass::Bounded ? deadline_msecs : 0, bytes );
  const Message message( Message::Type::PluginData, packPluginData( PluginDataKind::Data, payload.toByteArray() ) );

  for( const QUuid& recipient : std::as_const( recipients ) )
  {
    if( delivery_class == DeliveryClass::Fresh )
    {
      const VNumber user_id = userIdOf( recipient );
      if( user_id != ID_INVALID )
        m_core.postPluginMessage( user_id, message, SmartOutbox::Kind::Fresh, priority );
      continue;
    }

    PluginSessionRuntime::PendingSend pending;
    pending.sequence = sequence;
    pending.recipientId = recipient;
    pending.deliveryClass = delivery_class;
    pending.priority = priority;
    pending.message = message;
    if( delivery_class == DeliveryClass::Bounded )
      pending.deadlineAtMsecs = m_nowMsecs() + deadline_msecs;
    else
    {
      PluginOutboxEntry entry;
      entry.sessionId = session_id;
      entry.recipientId = recipient;
      entry.sequence = sequence;
      entry.messageBytes = message.data();
      entry.createdAtMsecs = nowEpochMsecs();
      emit outboxEntrySaveRequested( entry ); // before the first try: a restart finds it
    }
    runtime->pending.append( pending );
    postPending( *runtime, runtime->pending.last(), true );
  }

  if( delivery_class == DeliveryClass::Durable )
    saveRecord( record ); // the sequence counter is part of the persisted record: a restart must never reuse one
  return sequence;
}

bool PluginHost::postPending( const PluginSessionRuntime& runtime, PluginSessionRuntime::PendingSend& pending, bool first_try )
{
  const User recipient = m_core.userManager().findUserByUuid( pending.recipientId );
  if( !recipient.isValid() )
    return false; // never met: the tick and onUserConnected() try again

  // A retry goes only to a peer that is Online: for an offline one the outbox already holds the copy the first
  // try queued (and asked a dial for), and every further post would queue one more to leave all at once on reconnect.
  if( !first_try && pending.everPosted && recipient.status() != User::Online )
    return false;

  const SmartOutbox::Kind kind = pending.deliveryClass == DeliveryClass::Bounded || first_try ? SmartOutbox::Kind::Fresh : SmartOutbox::Kind::Backlog;
  m_core.postPluginMessage( recipient.id(), pending.sequence == c_startSequence ? startMessageFor( runtime, pending.recipientId ) : pending.message, kind, pending.priority );
  pending.lastTryAtMsecs = m_nowMsecs();
  pending.everPosted = true;
  return true;
}

PluginParticipantPath PluginHost::pathInSession( const QUuid& session_id, const QUuid& participant_id ) const
{
  const PluginSession* record = findRecord( session_id );
  if( record == nullptr || !record->hasParticipant( participant_id ) || participant_id == localUserId() )
    return PluginParticipantPath();
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  return runtime != nullptr ? sessionPathTo( *runtime, participant_id ) : pathTo( participant_id );
}

PluginParticipantPath PluginHost::sessionPathTo( const PluginSessionRuntime& runtime, const QUuid& participant ) const
{
  PluginParticipantPath path = pathTo( participant );
  if( runtime.liveChannel )
    path.channel = runtime.liveChannel->pathTo( participant );
  return path;
}

PluginParticipantPath PluginHost::pathTo( const QUuid& user_uuid ) const
{
  PluginParticipantPath path;
  const User user = m_core.userManager().findUserByUuid( user_uuid );
  if( !user.isValid() )
    return path;

  if( user.status() == User::Online )
  {
    const QList<PeerLink> links = m_core.peerLinks( user.id() );
    int non_bluetooth_links = 0;
    for( const PeerLink& link : links )
    {
      if( link.linkClass == PeerLink::Class::Bluetooth )
        continue;
      ++non_bluetooth_links;
      if( link.rttMsecs >= 0.0 && ( path.rttMsecs < 0.0 || link.rttMsecs < path.rttMsecs ) )
        path.rttMsecs = link.rttMsecs;
    }
    path.kind = non_bluetooth_links == 0 && !links.isEmpty() ? PluginParticipantPath::Kind::Bluetooth : PluginParticipantPath::Kind::Direct;
    return path;
  }

  if( m_core.hasRelayRouteTo( user.id() ) )
  {
    path.kind = PluginParticipantPath::Kind::Relay;
    path.hopCount = 1;
  }
  return path;
}

void PluginHost::setSessionDataHeld( const QUuid& session_id, bool held )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || runtime->dataHeld == held )
    return;
  runtime->dataHeld = held;
  if( held )
    return;

  // Handed over in arrival order; the plugin may end the session, or hold again, from inside any of these calls.
  QList<PluginSessionRuntime::HeldData> backlog = std::exchange( runtime->heldData, {} );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "takes data again --"
                        << backlog.size() << "held datum(s) handed over";
  while( !backlog.isEmpty() )
  {
    runtime = findRuntime( session_id );
    if( runtime == nullptr )
      return;
    if( runtime->dataHeld )
    {
      backlog.append( runtime->heldData );
      runtime->heldData = backlog;
      return;
    }
    const PluginSessionRuntime::HeldData entry = backlog.takeFirst();
    if( entry.data.deliveryClass() == DeliveryClass::Bounded && m_nowMsecs() - entry.heldAtMsecs >= entry.data.deadlineMsecs() )
    {
      // Past its deadline while held: its sender has reported it failed already, so it must not land now.
      m_core.networkStats().notePluginBridgeBacklogDropped();
      continue;
    }
    acceptSessionData( *runtime, entry.userId, entry.senderId, entry.data );
  }
}

void PluginHost::notifyFromSession( const QUuid& session_id, const QString& title, const QString& text )
{
  const PluginSession* record = findRecord( session_id );
  if( record != nullptr )
    emit notificationRequested( session_id, record->pluginId, title, text );
}

QString PluginHost::settingsGroupForSession( const QUuid& session_id ) const
{
  const PluginSession* record = findRecord( session_id );
  return record != nullptr ? QLatin1String( RcKeys::c_pluginSectionPrefix ) + record->pluginId : QString();
}

void PluginHost::setSettingsFiles( const QString& rc_file_path, const QString& user_file_path )
{
  m_rcFilePath = rc_file_path;
  m_userSettingsFilePath = user_file_path;
  m_rcFile = RcFile::read( m_rcFilePath );
  mp_userSettings.reset();
  if( !m_userSettingsFilePath.isEmpty() )
    mp_userSettings = std::make_unique<QSettings>( m_userSettingsFilePath, QSettings::IniFormat );
}

QVariant PluginHost::settingForSession( const QUuid& session_id, const QString& key, const QVariant& default_value ) const
{
  const QString group = settingsGroupForSession( session_id );
  if( group.isEmpty() || key.isEmpty() )
    return default_value;
  const QString full_key = group + QLatin1Char( '/' ) + key;
  // The administrator's word first, as for every rc number; then the user's.
  if( m_rcFile.contains( full_key ) )
    return m_rcFile.value( full_key );
  if( mp_userSettings != nullptr && mp_userSettings->contains( full_key ) )
    return mp_userSettings->value( full_key );
  return default_value;
}

void PluginHost::setSettingForSession( const QUuid& session_id, const QString& key, const QVariant& value )
{
  const QString group = settingsGroupForSession( session_id );
  if( group.isEmpty() || key.isEmpty() || mp_userSettings == nullptr )
    return;
  // The user's file only: an administrator's value for the key still wins at the next read.
  mp_userSettings->setValue( group + QLatin1Char( '/' ) + key, value );
  mp_userSettings->sync();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "remembers" << qPrintable( group + QLatin1Char( '/' ) + key ) << "for its plugin";
}

const QLoggingCategory& PluginHost::logCategoryForSession( const QUuid& session_id ) const
{
  const PluginSession* record = findRecord( session_id );
  const RegisteredPlugin* registered = record != nullptr ? findRegistered( record->pluginId ) : nullptr;
  return registered != nullptr ? *registered->category : lcPlugins();
}

// What Core forwards

void PluginHost::onPluginDataReceived( VNumber user_id, const Message& message )
{
  bool ok = false;
  PluginDataKind kind = PluginDataKind::SessionControl;
  const QByteArray payload_bytes = unpackPluginData( message.data(), &kind, &ok );
  if( !ok )
  {
    m_core.networkStats().notePluginDataDropped();
    if( message.data().isEmpty() )
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "dropping an empty PluginData from user id" << user_id;
    else
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "dropping a PluginData of kind" << static_cast<quint8>( message.data().at( 0 ) )
                             << "that this build does not know, from user id" << user_id;
    return;
  }

  switch( kind )
  {
  case PluginDataKind::SessionControl:
  {
    const PluginSessionControlPayload control = PluginSessionControlPayload::fromByteArray( payload_bytes, &ok );
    if( !ok )
      break;
    if( !control.hasKnownAction() )
    {
      // Decoded as-is, refused here: the reader's job.
      m_core.networkStats().notePluginDataDropped();
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "dropping a session control with action" << control.rawAction()
                             << "that this build does not know, from user id" << user_id;
      return;
    }
    onSessionControlReceived( user_id, control );
    return;
  }
  case PluginDataKind::Data:
  {
    const PluginDataPayload data = PluginDataPayload::fromByteArray( payload_bytes, &ok );
    if( !ok )
      break;
    if( !data.hasKnownDeliveryClass() )
    {
      m_core.networkStats().notePluginDataDropped();
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "dropping plugin data with delivery class" << data.rawDeliveryClass()
                             << "that this build does not know, from user id" << user_id;
      return;
    }
    onSessionDataReceived( user_id, data );
    return;
  }
  case PluginDataKind::NumPluginDataKinds:
    break; // unpackPluginData() never returns it
  }

  m_core.networkStats().notePluginDataDropped();
  qCWarning( lcPlugins ) << qPrintable( objectName() ) << "dropping a malformed PluginData of kind" << static_cast<int>( kind ) << "from user id" << user_id;
}

void PluginHost::onSessionControlReceived( VNumber user_id, const PluginSessionControlPayload& control )
{
  const QUuid sender = uuidOf( user_id );
  PluginSessionRuntime* runtime = findRuntime( control.sessionId() );

  switch( control.action() )
  {
  case PluginSessionControlPayload::Action::Ack:
  {
    if( runtime == nullptr )
    {
      const PluginSession* record = findRecord( control.sessionId() );
      if( record == nullptr )
      {
        m_core.networkStats().notePluginDataDropped();
        answerNotHere( control.sessionId(), user_id );
        return;
      }
      if( record->isEnded() && record->hasParticipant( sender ) )
      {
        // The sender missed the End: told again, as for its data.
        m_core.networkStats().notePluginDataDropped();
        sendEnd( control.sessionId(), user_id, PluginSessionControlPayload::Reason::Ended );
        return;
      }
      break;
    }
    if( !runtime->record->hasParticipant( sender ) )
      break;
    if( control.ackedSequence() == c_startSequence && isLiveMaterialRefused( control, user_id ) )
      return; // not taken at all: the Start goes again, until a proven path carries the answer
    m_core.networkStats().notePluginDataReceived();
    settleAcked( *runtime, sender, control.ackedSequence() );
    if( control.ackedSequence() != c_startSequence )
    {
      // Format 4: the burst the one receipt covers, bit i the sequence i + 1 below the one named.
      for( quint32 bit = 0; bit < 32 && bit + 1 < control.ackedSequence(); ++bit )
      {
        if( ( control.ackBitmap() >> bit ) & 1u )
          settleAcked( *runtime, sender, control.ackedSequence() - 1 - bit );
      }
    }
    if( control.ackedSequence() == c_startSequence && takeLiveMaterial( control.sessionId(), sender, control ) )
      announceLiveChannel( control.sessionId() ); // the participant's half of the pair
    return;
  }
  case PluginSessionControlPayload::Action::Start:
    onStartReceived( user_id, control );
    return;
  case PluginSessionControlPayload::Action::End:
    onEndReceived( user_id, control );
    return;
  case PluginSessionControlPayload::Action::NumActions:
    break;
  }

  m_core.networkStats().notePluginDataDropped();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping a" << qPrintable( PluginSessionControlPayload::actionToString( control.action() ) )
                        << "for session" << qPrintable( control.sessionId().toString( QUuid::WithoutBraces ) ) << "from user id" << user_id
                        << "-- no such session here, or the sender is not a participant";
}

void PluginHost::onStartReceived( VNumber user_id, const PluginSessionControlPayload& control )
{
  const QUuid sender = uuidOf( user_id );
  const QUuid session_id = control.sessionId();
  PluginSession* record = findRecord( session_id );
  m_core.networkStats().notePluginDataReceived();

  if( record == nullptr )
  {
    // Never invited, or a live invite forgotten by a restart: the sender stops re-posting and ends it. **Its sender
    // alone is told**: the people it names are its word, and anybody linked could have us write to them without end.
    // At a table of three or more the host tells the players it seated (onEndReceived()).
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "Start for unknown session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "from user id" << user_id << "-- answered unavailable";
    sendEnd( session_id, user_id, PluginSessionControlPayload::Reason::Unavailable );
    return;
  }
  if( record->inviterId != sender )
  {
    m_core.networkStats().notePluginDataDropped();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping a Start for session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "from user id" << user_id << "-- not its inviter";
    return;
  }
  if( isLiveMaterialRefused( control, user_id ) )
    return; // not taken at all, not acked: the inviter posts it again, until a proven path carries it

  switch( record->state )
  {
  case PluginSessionState::Active:
  case PluginSessionState::Suspended:
    sendAck( session_id, user_id, c_startSequence ); // we have it: the sender may have missed the first ack
    return;
  case PluginSessionState::Ended:
    sendEnd( session_id, user_id, PluginSessionControlPayload::Reason::Ended );
    return;
  case PluginSessionState::Inviting:
    break;
  case PluginSessionState::NumPluginSessionStates:
    return;
  }

  const PluginInviteRecord* own = record->findInvite( localUserId() );
  if( own == nullptr || own->state != PluginInviteRecord::State::Accepted || !control.participants().contains( localUserId() ) )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "Start for session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "this side did not accept -- answered unavailable";
    sendEndToAll( session_id, control.participants(), PluginSessionControlPayload::Reason::Unavailable );
    closeRecord( *record, PluginSessionControlPayload::Reason::Unavailable );
    return;
  }
  const PluginMode mode = modeOf( record->pluginId, record->modeId );
  if( mode.id.isEmpty() || SmartPluginInvitePolicy::isSoloMode( mode ) || ( SmartPluginInvitePolicy::isLiveMode( mode ) && hasActiveLiveSession( record->pluginId ) ) )
  {
    const PluginSessionControlPayload::Reason reason = mode.id.isEmpty() || SmartPluginInvitePolicy::isSoloMode( mode ) ? PluginSessionControlPayload::Reason::Unavailable
                                                                                                                       : PluginSessionControlPayload::Reason::Busy;
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "cannot start session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "-- answered" << qPrintable( PluginSessionControlPayload::reasonToString( reason ) );
    sendEndToAll( session_id, control.participants(), reason );
    closeRecord( *record, reason );
    return;
  }

  record->participants = control.participants();
  record->chatId = control.chatId();
  if( !startSession( *record ) )
  {
    sendEndToAll( session_id, control.participants(), PluginSessionControlPayload::Reason::Error );
    closeRecord( *record, PluginSessionControlPayload::Reason::Error );
    return;
  }
  writeSessionLine( *record, tr( "%1 started." ).arg( readableNameOf( *record ) ) );
  const bool paired = takeLiveMaterial( session_id, sender, control ); // the inviter's half first: ours rides the Ack only if it is here
  sendAck( session_id, user_id, c_startSequence );
  if( paired )
    announceLiveChannel( session_id );
  if( !record->chatId.isNull() && m_groupInvitationsAwaitingStart.contains( record->chatId ) )
  {
    const ChatMessage group_invitation = m_groupInvitationsAwaitingStart.take( record->chatId );
    if( uuidOf( group_invitation.senderId() ) == sender )
      acceptGameGroupInvitation( group_invitation );
  }
}

void PluginHost::onEndReceived( VNumber user_id, const PluginSessionControlPayload& control )
{
  const QUuid sender = uuidOf( user_id );
  PluginSession* record = findRecord( control.sessionId() );
  if( record == nullptr || record->isEnded() || !record->hasParticipant( sender ) )
  {
    m_core.networkStats().notePluginDataDropped();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping an End for session" << qPrintable( control.sessionId().toString( QUuid::WithoutBraces ) ) << "from user id" << user_id
                          << "-- no such open session here, or the sender is not a participant";
    return;
  }
  if( record->isInviting() && record->inviterId == localUserId() )
  {
    // An invitee ending what has not started: its seat, not the table.
    PluginInviteRecord* invite = record->findInvite( sender );
    if( invite != nullptr && invite->isOpen() )
    {
      invite->state = PluginInviteRecord::State::Declined;
      invite->answeredAtMsecs = nowEpochMsecs();
      record->participants.removeAll( sender );
      touchRecord( *record );
      emit inviteAnswered( record->sessionId, sender, invite->state );
      advanceInviting( *record );
    }
    m_core.networkStats().notePluginDataReceived();
    return;
  }
  m_core.networkStats().notePluginDataReceived();
  if( control.hasKnownReason() && control.reason() == PluginSessionControlPayload::Reason::NotHere && !record->isInviting() )
  {
    onParticipantLostSession( control.sessionId(), sender );
    return;
  }
  // NotHere is the wire's word between two hosts: a plugin and the console hear an End as any other.
  const PluginSessionControlPayload::Reason reason = control.hasKnownReason() && control.reason() != PluginSessionControlPayload::Reason::NotHere
                                                     ? control.reason() : PluginSessionControlPayload::Reason::Ended;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "user id" << user_id << "ended session" << qPrintable( control.sessionId().toString( QUuid::WithoutBraces ) )
                        << qPrintable( PluginSessionControlPayload::reasonToString( reason ) );
  // Hung up while it rang here, or answered and hung up before its Start: its one row is the missed attempt.
  const PluginInviteRecord* own = record->findInvite( localUserId() );
  if( record->isInviting() && record->inviterId == sender && own != nullptr && own->isOpen() && modeOf( record->pluginId, record->modeId ).rings )
  {
    const QUuid session_id = record->sessionId;
    writeMissedAttempt( sender, missedAttemptFor( record->pluginId, record->modeId, session_id, own->sentAtMsecs, PluginMissedAttempt::Reason::Cancelled ) );
    record = findRecord( session_id ); // Core's signals fired in there: a slot may have reached back
    if( record == nullptr || record->isEnded() )
      return;
  }
  // The peer already knows: no End back to it; the others hear it from it as we did. A ring has said it already: its missed attempt.
  if( record->isInviting() )
  {
    if( !modeOf( record->pluginId, record->modeId ).rings )
      writeInviteLine( sender, tr( "%1 did not start: %2." ).arg( readableNameOf( *record ), PluginSessionControlPayload::reasonToString( reason ).toLower() ) );
  }
  else
  {
    // **A guest that does not know the session tells its host alone**: the host tells the others, those it seated itself.
    if( record->inviterId == localUserId() && reason == PluginSessionControlPayload::Reason::Unavailable )
    {
      QList<QUuid> others = record->participants;
      others.removeAll( sender );
      sendEndToAll( control.sessionId(), others, reason );
      record = findRecord( control.sessionId() ); // Core's signals fired in there: a slot may have reached back
      if( record == nullptr || record->isEnded() )
        return;
    }
    writeSessionLine( *record, tr( "%1 ended by %2." ).arg( readableNameOf( *record ), nameOf( sender ) ) );
  }
  closeRecord( *record, reason );
}

void PluginHost::onParticipantLostSession( const QUuid& session_id, const QUuid& participant )
{
  const PluginSession* record = findRecord( session_id );
  if( record == nullptr || record->isEnded() || !record->hasParticipant( participant ) )
    return;
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime != nullptr && participant != record->inviterId && offersToContinue( modeOf( record->pluginId, record->modeId ) ) )
  {
    if( record->inviterId != localUserId() )
    {
      // Another guest's loss is the host's to decide (it holds the table): nothing ends here, and the host's End closes it if it
      // ends. What the one back sends from now on starts again at 1.
      forgetReceivedFrom( *runtime, participant );
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "guest" << qPrintable( participant.toString( QUuid::WithoutBraces ) ) << "is back without session"
                            << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "-- the host decides, its window forgotten here";
      return;
    }
    if( runtime->resumeOffers.contains( participant ) )
    {
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "guest" << qPrintable( participant.toString( QUuid::WithoutBraces ) ) << "is back without session"
                            << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "-- offered to continue already";
      return;
    }
    if( m_config.miniAppResumeSecs > 0 && offerToContinue( session_id, participant ) )
      return;
  }
  //: A session's line in the chat when a participant lost it (its app closed, its link gone): %1 is who left.
  endForLostParticipant( session_id, participant, tr( "%1 left: the session ended." ).arg( nameOf( participant ) ) );
}

void PluginHost::endForLostParticipant( const QUuid& session_id, const QUuid& participant, const QString& line )
{
  PluginSession* record = findRecord( session_id );
  if( record == nullptr || record->isEnded() )
    return;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "participant" << qPrintable( participant.toString( QUuid::WithoutBraces ) ) << "lost session"
                        << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "-- ended here and for the others";
  QList<QUuid> others = record->participants;
  others.removeAll( participant );
  sendEndToAll( session_id, others, PluginSessionControlPayload::Reason::Ended );
  record = findRecord( session_id ); // Core's signals fired in there: a slot may have reached back
  if( record == nullptr || record->isEnded() )
    return;
  if( record->state == PluginSessionState::Active || record->state == PluginSessionState::Suspended )
    writeSessionLine( *record, line );
  record = findRecord( session_id ); // Core's signals fired in there: a slot may have reached back
  if( record != nullptr && !record->isEnded() )
    closeRecord( *record, PluginSessionControlPayload::Reason::Ended );
}

bool PluginHost::offerToContinue( const QUuid& session_id, const QUuid& guest )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  const VNumber guest_id = userIdOf( guest );
  if( runtime == nullptr || guest_id == ID_INVALID )
    return false;
  PluginInvitation invitation = invitationFor( *runtime->record, modeOf( runtime->record->pluginId, runtime->record->modeId ) );
  invitation.continuesSession = true;
  invitation.expiresAt = QDateTime::fromMSecsSinceEpoch( nowEpochMsecs() ).addSecs( m_config.miniAppResumeSecs );
  // What the guest never acked was for the session it lost: the snapshot its page asks for at its return replaces it.
  dropPendingTo( *runtime, guest );
  forgetReceivedFrom( *runtime, guest );
  // Kept before the send: a slot of Core's signals may reach back, and a second loss of the same guest must find the offer made.
  runtime->resumeOffers.insert( guest, PluginSessionRuntime::ResumeOffer{ m_nowMsecs() + static_cast<qint64>( m_config.miniAppResumeSecs ) * 1000, QUuid() } );
  const ChatMessage message = m_core.sendPluginInvitation( guest_id, invitation );
  runtime = findRuntime( session_id );
  if( runtime == nullptr )
    return true; // ended in there: nothing left to decide
  if( !message.isPluginInvitation() )
  {
    runtime->resumeOffers.remove( guest );
    return false;
  }
  runtime->resumeOffers[ guest ].messageUuid = message.messageUuid();
  m_core.networkStats().notePluginInviteSent();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "offered guest user id" << guest_id << "to continue session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) )
                        << "for" << m_config.miniAppResumeSecs << "s";
  tellSessionPresence( session_id, guest, false );
  return true;
}

void PluginHost::answerToResumeOffer( const QUuid& session_id, const QUuid& guest, bool accepted )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || !runtime->resumeOffers.contains( guest ) )
    return;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "guest" << qPrintable( guest.toString( QUuid::WithoutBraces ) ) << ( accepted ? "accepted" : "refused" )
                        << "to continue session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) );
  if( accepted )
  {
    readmitParticipant( session_id, guest );
    return;
  }
  runtime->resumeOffers.remove( guest );
  const PluginSession* record = findRecord( session_id );
  if( record != nullptr )
    endForLostParticipant( session_id, guest, tr( "%1 ended by %2." ).arg( readableNameOf( *record ), nameOf( guest ) ) );
}

void PluginHost::readmitParticipant( const QUuid& session_id, const QUuid& guest )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr )
    return;
  runtime->resumeOffers.remove( guest );
  // Its new session numbers its data from 1 again, and what it was sent meanwhile never reached a session: the snapshot replaces it.
  forgetReceivedFrom( *runtime, guest );
  dropPendingTo( *runtime, guest );
  sendStart( *runtime, guest );
  if( findRuntime( session_id ) != nullptr )
    tellSessionPresence( session_id, guest, true );
}

void PluginHost::expireResumeOffers()
{
  const qint64 now = m_nowMsecs();
  for( const QUuid& session_id : sessionIds() )
  {
    PluginSessionRuntime* runtime = findRuntime( session_id );
    if( runtime == nullptr || runtime->resumeOffers.isEmpty() )
      continue;
    for( auto it = runtime->resumeOffers.constBegin(); it != runtime->resumeOffers.constEnd(); ++it )
    {
      if( it->expiresAtMsecs > now )
        continue;
      const QUuid guest = it.key();
      const QUuid message_uuid = it->messageUuid;
      runtime->resumeOffers.remove( guest ); // the iterator is not used after this
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "guest" << qPrintable( guest.toString( QUuid::WithoutBraces ) ) << "did not answer the offer to continue session"
                            << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "in" << m_config.miniAppResumeSecs << "s";
      // A copy still queued for a guest gone again would only land expired.
      if( !message_uuid.isNull() )
        m_core.withdrawUndeliveredChatMessage( userIdOf( guest ), message_uuid );
      //: The host's line in the chat when a guest offered to continue a session never answered: %1 is the guest.
      endForLostParticipant( session_id, guest, tr( "The session ended: no answer from %1." ).arg( nameOf( guest ) ) );
      break; // the session is over: no other offer of it is left to expire
    }
  }
}

void PluginHost::forgetReceivedFrom( PluginSessionRuntime& runtime, const QUuid& participant )
{
  runtime.highestDeliveredFrom.remove( participant );
  runtime.recentlyDeliveredFrom.remove( participant );
  runtime.acksOwed.remove( participant );
  runtime.heldData.removeIf( [ &participant ]( const PluginSessionRuntime::HeldData& held ) { return held.senderId == participant; } );
}

void PluginHost::dropPendingTo( PluginSessionRuntime& runtime, const QUuid& participant )
{
  const QUuid session_id = runtime.record->sessionId;
  runtime.pending.removeIf( [ this, &participant, &session_id ]( const PluginSessionRuntime::PendingSend& pending )
  {
    if( pending.recipientId != participant )
      return false;
    if( pending.deliveryClass == DeliveryClass::Durable && pending.sequence != c_startSequence )
      emit outboxEntryRemovalRequested( session_id, participant, pending.sequence );
    return true;
  } );
}

QList<QUuid> PluginHost::resumeOfferedTo( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr )
    return {};
  QList<QUuid> guests = runtime->resumeOffers.keys();
  std::sort( guests.begin(), guests.end() );
  return guests;
}

void PluginHost::answerNotHere( const QUuid& session_id, VNumber user_id )
{
  const QUuid peer = uuidOf( user_id );
  if( peer.isNull() || session_id.isNull() )
    return;
  if( m_notHereAnswered.contains( { session_id, peer } ) )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "plugin traffic for session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "from user id" << user_id
                          << "-- not here, answered already";
    return;
  }
  m_notHereAnswered.insert( { session_id, peer } );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "plugin traffic for session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "from user id" << user_id
                        << "-- not here, answered End( NotHere )";
  sendEnd( session_id, user_id, PluginSessionControlPayload::Reason::NotHere );
}

void PluginHost::endSessionsWhoseHostStaysGone()
{
  if( m_hostGoneSinceMsecs.isEmpty() )
    return;
  const qint64 now = m_nowMsecs();
  const qint64 grace_msecs = static_cast<qint64>( std::max( 0, m_config.liveHostGoneSecs ) ) * 1000;
  const QList<QUuid> session_ids = m_hostGoneSinceMsecs.keys();
  for( const QUuid& session_id : session_ids )
  {
    const PluginSessionRuntime* runtime = findRuntime( session_id );
    if( runtime == nullptr )
    {
      m_hostGoneSinceMsecs.remove( session_id );
      continue;
    }
    const VNumber host_id = userIdOf( runtime->record->inviterId );
    if( host_id != ID_INVALID && ( m_core.userManager().findUser( host_id ).status() == User::Online || m_core.hasRelayRouteTo( host_id ) ) )
    {
      m_hostGoneSinceMsecs.insert( session_id, now ); // reached again, through a relay: the grace starts over if that goes too
      continue;
    }
    if( now - m_hostGoneSinceMsecs.value( session_id ) < grace_msecs )
      continue;
    m_hostGoneSinceMsecs.remove( session_id );
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "the host of live session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "is gone for"
                          << m_config.liveHostGoneSecs << "s -- ended here";
    // The table lived in the host's memory alone.
    endSessionSaying( session_id, PluginSessionControlPayload::Reason::Error, tr( "%1 left: the session ended." ).arg( nameOf( runtime->record->inviterId ) ) );
  }
}

void PluginHost::onSessionDataReceived( VNumber user_id, const PluginDataPayload& data )
{
  const QUuid sender = uuidOf( user_id );
  PluginSessionRuntime* runtime = findRuntime( data.sessionId() );
  if( runtime == nullptr )
  {
    const PluginSession* record = findRecord( data.sessionId() );
    if( record != nullptr && !record->isEnded() && record->hasParticipant( sender ) )
    {
      // Known but not running (waiting for its Start, or Suspended): neither delivered nor acked -- the sender's
      // Durable comes again in durableResendMsecs, and finds the session once it runs. "Your move", once.
      m_core.networkStats().notePluginDataHeld();
      quint32& high_water = m_heldNoticeHighWater[ data.sessionId() ][ sender ];
      if( data.sequence() > high_water )
      {
        high_water = data.sequence();
        emit dataWaitingForSession( data.sessionId(), sender );
      }
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "holding plugin data for session" << qPrintable( data.sessionId().toString( QUuid::WithoutBraces ) ) << "from user id" << user_id << "-- not running here";
      return;
    }
    m_core.networkStats().notePluginDataDropped();
    if( record == nullptr )
    {
      answerNotHere( data.sessionId(), user_id );
      return;
    }
    if( record->isEnded() && record->hasParticipant( sender ) )
    {
      // The sender missed the End (offline then): told again, or its Durable would come back every durableResendMsecs for good.
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "plugin data for ended session" << qPrintable( data.sessionId().toString( QUuid::WithoutBraces ) ) << "from user id" << user_id << "-- answered End";
      sendEnd( data.sessionId(), user_id, PluginSessionControlPayload::Reason::Ended );
      return;
    }
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping plugin data for session" << qPrintable( data.sessionId().toString( QUuid::WithoutBraces ) )
                          << "from user id" << user_id << "-- no such session here, or the sender is not a participant";
    return;
  }
  if( !runtime->record->hasParticipant( sender ) )
  {
    m_core.networkStats().notePluginDataDropped();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping plugin data for session" << qPrintable( data.sessionId().toString( QUuid::WithoutBraces ) )
                          << "from user id" << user_id << "-- the sender is not a participant";
    return;
  }

  acceptSessionData( *runtime, user_id, sender, data );
}

void PluginHost::acceptSessionData( PluginSessionRuntime& runtime, VNumber user_id, const QUuid& sender, const PluginDataPayload& data )
{
  // A duplicate is a sequence already handed over, or one so far below the highest that it is out of the window
  // kept per sender; a lower one inside the window and not seen arrived late (a relayed path reorders) and is delivered.
  const bool wants_ack = data.deliveryClass() != DeliveryClass::Fresh;
  const quint32 highest = runtime.highestDeliveredFrom.value( sender, 0 );
  QSet<quint32>& recent = runtime.recentlyDeliveredFrom[ sender ];
  const bool below_window = highest > PluginSessionRuntime::c_duplicateWindow && data.sequence() <= highest - PluginSessionRuntime::c_duplicateWindow;
  if( below_window || recent.contains( data.sequence() ) )
  {
    m_core.networkStats().notePluginDataDuplicate();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping a duplicate of sequence" << data.sequence() << "from user id" << user_id
                          << "in session" << qPrintable( data.sessionId().toString( QUuid::WithoutBraces ) ) << "-- acked again";
    if( wants_ack )
      queueAck( runtime, sender, data.sequence(), data.deliveryClass() == DeliveryClass::Bounded );
    return;
  }

  if( runtime.dataHeld )
  {
    // Kept unacked until the session takes data again: nothing is acked before the plugin (the bridge's app) has it. A repeat
    // of a held sequence -- the sender's resend while it waits for the ack -- is kept once, and not acked either.
    for( const PluginSessionRuntime::HeldData& held : std::as_const( runtime.heldData ) )
    {
      if( held.senderId == sender && held.data.sequence() == data.sequence() )
      {
        m_core.networkStats().notePluginDataDuplicate();
        return;
      }
    }
    if( runtime.heldData.size() >= m_config.bridgeBacklogMax )
    {
      // The oldest goes: never acked, so a Durable comes again from its sender and a Bounded fails there at its deadline.
      runtime.heldData.removeFirst();
      m_core.networkStats().notePluginBridgeBacklogDropped();
    }
    runtime.heldData.append( PluginSessionRuntime::HeldData{ user_id, sender, data, m_nowMsecs() } );
    m_core.networkStats().notePluginDataHeld();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "holding sequence" << data.sequence() << "from user id" << user_id
                          << "for session" << qPrintable( data.sessionId().toString( QUuid::WithoutBraces ) ) << "-- the session holds its data";
    return;
  }

  const QUuid session_id = data.sessionId();
  runtime.session->onDataReceived( sender, data.sequence(), data.bytes() ); // may end the session, or hold its data: runtime is not used after this

  // **Acked only once the session took it**: a session that held its data inside the call (the bridge's app gone, or too
  // busy to take more) did not -- the datum goes back first in line, unacked and not seen, and comes again at the release.
  PluginSessionRuntime* after = findRuntime( session_id );
  if( after != nullptr && after->dataHeld )
  {
    if( after->heldData.size() >= m_config.bridgeBacklogMax )
      m_core.networkStats().notePluginBridgeBacklogDropped(); // it would be the oldest held: the one that goes
    else
      after->heldData.prepend( PluginSessionRuntime::HeldData{ user_id, sender, data, m_nowMsecs() } );
    m_core.networkStats().notePluginDataHeld();
    return;
  }
  if( after != nullptr )
  {
    QSet<quint32>& seen = after->recentlyDeliveredFrom[ sender ];
    seen.insert( data.sequence() );
    if( data.sequence() > highest )
    {
      after->highestDeliveredFrom.insert( sender, data.sequence() );
      // Forget what fell out of the window: the set stays as big as the window at most.
      if( data.sequence() > PluginSessionRuntime::c_duplicateWindow )
      {
        const quint32 floor = data.sequence() - PluginSessionRuntime::c_duplicateWindow;
        seen.removeIf( [ floor ]( quint32 remembered ) { return remembered <= floor; } );
      }
    }
  }
  m_core.networkStats().notePluginDataReceived();
  if( wants_ack && after != nullptr )
    queueAck( *after, sender, data.sequence(), data.deliveryClass() == DeliveryClass::Bounded );
  else if( wants_ack )
    sendAck( session_id, user_id, data.sequence() ); // the session ended in the call: its datum was taken all the same
  emit dataReceived( session_id, sender, data.sequence(), data.bytes() );
}

void PluginHost::queueAck( PluginSessionRuntime& runtime, const QUuid& sender, quint32 sequence, bool urgent )
{
  runtime.acksOwed[ sender ].insert( sequence );
  if( urgent || m_config.ackDelayMsecs <= 0 )
  {
    flushAcksOf( runtime, sender ); // a Bounded play is acked inside its deadline, and takes the burst waiting with it
    return;
  }
  if( !m_ackTimer.isActive() )
    m_ackTimer.start( m_config.ackDelayMsecs );
}

void PluginHost::flushAcks()
{
  m_ackTimer.stop();
  for( const QUuid& session_id : sessionIds() )
  {
    PluginSessionRuntime* runtime = findRuntime( session_id );
    if( runtime == nullptr )
      continue;
    const QList<QUuid> senders = runtime->acksOwed.keys();
    for( const QUuid& sender : senders )
    {
      runtime = findRuntime( session_id );
      if( runtime == nullptr )
        break;
      flushAcksOf( *runtime, sender );
    }
  }
}

void PluginHost::flushAcksOf( PluginSessionRuntime& runtime, const QUuid& sender )
{
  QList<quint32> owed = runtime.acksOwed.take( sender ).values();
  const VNumber user_id = userIdOf( sender );
  if( owed.isEmpty() || user_id == ID_INVALID )
    return;
  std::sort( owed.begin(), owed.end(), std::greater<quint32>() );
  const QUuid session_id = runtime.record->sessionId;
  qsizetype next = 0;
  while( next < owed.size() )
  {
    const quint32 highest = owed.at( next++ );
    quint32 bitmap = 0;
    while( next < owed.size() && highest - owed.at( next ) <= 32 )
      bitmap |= 1u << ( highest - owed.at( next++ ) - 1 );
    sendAck( session_id, user_id, highest, bitmap );
  }
}

void PluginHost::settleAcked( PluginSessionRuntime& runtime, const QUuid& sender, quint32 sequence )
{
  for( qsizetype i = 0; i < runtime.pending.size(); ++i )
  {
    const PluginSessionRuntime::PendingSend& pending = runtime.pending.at( i );
    if( pending.recipientId != sender || pending.sequence != sequence )
      continue;
    if( pending.deliveryClass == DeliveryClass::Durable && pending.sequence != c_startSequence )
      emit outboxEntryRemovalRequested( runtime.record->sessionId, sender, pending.sequence );
    runtime.pending.removeAt( i );
    return;
  }
}

void PluginHost::sendAck( const QUuid& session_id, VNumber user_id, quint32 sequence, quint32 bitmap )
{
  PluginSessionControlPayload ack;
  ack.setSessionId( session_id );
  ack.setAction( PluginSessionControlPayload::Action::Ack );
  ack.setAckedSequence( sequence );
  ack.setAckBitmap( bitmap );
  if( sequence == c_startSequence )
  {
    // Our half only when the inviter's half is here (a pair works both ways or not at all) and on a link of our own; the same key for a
    // repeated Start: the same pair object.
    const PluginSessionRuntime* runtime = findRuntime( session_id );
    const QUuid peer = uuidOf( user_id );
    if( runtime != nullptr && runtime->liveChannel && runtime->liveChannel->hasMaterialFrom( peer ) && isDirectlyLinked( peer ) )
      runtime->liveChannel->writeMaterialInto( peer, ack );
  }
  m_core.postPluginMessage( user_id, Message( Message::Type::PluginData, packPluginData( PluginDataKind::SessionControl, ack.toByteArray() ) ), SmartOutbox::Kind::Fresh );
}

void PluginHost::onTick()
{
  const qint64 now = m_nowMsecs();
  for( const QUuid& session_id : sessionIds() )
  {
    PluginSessionRuntime* runtime = findRuntime( session_id );
    if( runtime == nullptr )
      continue;

    // **Deliberately forward, the expired removed after**: a receiver that has not acked gets the resends in the order they were sent.
    QList<quint32> failed;
    const auto is_expired = [ now ]( const PluginSessionRuntime::PendingSend& pending )
    {
      return pending.deliveryClass == DeliveryClass::Bounded && now >= pending.deadlineAtMsecs;
    };
    for( PluginSessionRuntime::PendingSend& pending : runtime->pending )
    {
      if( is_expired( pending ) )
      {
        failed.append( pending.sequence );
        continue;
      }
      if( pending.deliveryClass == DeliveryClass::Bounded )
      {
        if( !pending.everPosted || now - pending.lastTryAtMsecs >= m_config.boundedRetryMsecs )
          postPending( *runtime, pending, false );
      }
      else if( !pending.everPosted || now - pending.lastTryAtMsecs >= m_config.durableResendMsecs )
      {
        postPending( *runtime, pending, false );
      }
    }
    runtime->pending.removeIf( is_expired );

    // Every callback below may end the session: the runtime is looked up again after each one.
    for( const quint32 sequence : std::as_const( failed ) )
    {
      runtime = findRuntime( session_id );
      if( runtime == nullptr )
        break;
      m_core.networkStats().notePluginDeliveryFailed();
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "bounded sequence" << sequence << "of session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "reached its deadline unacked";
      runtime->session->onDeliveryFailed( sequence );
      emit deliveryFailed( session_id, sequence );
    }

    runtime = findRuntime( session_id );
    if( runtime == nullptr )
      continue;
    if( runtime->liveChannel )
    {
      runtime->liveChannel->evaluate(); // its own timer does it too; here it follows the host's clock (and a test's)
      runtime = findRuntime( session_id );
      if( runtime == nullptr )
        continue; // a path told ended the session
    }
    const QList<QUuid> participants = runtime->record->participants;
    for( const QUuid& participant : participants )
    {
      if( participant != localUserId() && !tellPathIfChanged( session_id, participant ) )
        break;
    }
  }

  endSessionsWhoseHostStaysGone();
  expireResumeOffers();
  expireInvitations();
}

void PluginHost::expireInvitations()
{
  const qint64 now = nowEpochMsecs();
  const QList<QUuid> session_ids = m_records.keys();
  for( const QUuid& session_id : session_ids )
  {
    PluginSession* record = findRecord( session_id );
    if( record == nullptr || !record->isInviting() )
      continue;
    if( record->inviterId != localUserId() )
    {
      // The invited side: our own unanswered invitation past its expiry closes by itself; an accepted one waits for the Start until the inviter says otherwise.
      if( isOwnInvitationExpired( *record, now ) )
      {
        const PluginInviteRecord* own = record->findInvite( localUserId() );
        // A ring nobody answered here: its one row is the missed attempt.
        if( modeOf( record->pluginId, record->modeId ).rings )
          writeMissedAttempt( record->inviterId, missedAttemptFor( record->pluginId, record->modeId, record->sessionId, own->sentAtMsecs, PluginMissedAttempt::Reason::NotAnswered ) );
        record = findRecord( session_id ); // Core's signals fired in there: a slot may have reached back
        if( record != nullptr )
          closeRecord( *record, PluginSessionControlPayload::Reason::Expired );
      }
      continue;
    }
    QList<QUuid> expired; // told after the loop: a slot of inviteAnswered() may reach back into the record
    QList<std::pair<QUuid, QUuid>> to_withdraw; // user, message: Core's signals fire in withdrawUndeliveredChatMessage(), never inside this loop
    const bool rings = modeOf( record->pluginId, record->modeId ).rings;
    for( PluginInviteRecord& invite : record->invites )
    {
      if( !invite.isPending() || invite.expiresAtMsecs == 0 || invite.expiresAtMsecs > now )
        continue;
      invite.state = PluginInviteRecord::State::Expired;
      invite.answeredAtMsecs = now;
      record->participants.removeAll( invite.userId );
      expired.append( invite.userId );
      if( !invite.messageUuid.isNull() )
        to_withdraw.append( { invite.userId, invite.messageUuid } );
    }
    // The copy still queued for an offline invitee is withdrawn: it would only land already expired. A ring that never
    // reached its invitee leaves the pager's missed attempt in its place (one per contact until it connects, as the pager's).
    const PluginSession expired_record = *record;
    for( const auto& [ user_uuid, message_uuid ] : std::as_const( to_withdraw ) )
    {
      if( !m_core.withdrawUndeliveredChatMessage( userIdOf( user_uuid ), message_uuid ) )
        continue;
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "withdrew the undelivered invitation message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "to" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) );
      if( rings && !m_missedInvitationsWaiting.contains( { expired_record.pluginId, user_uuid } )
          && m_core.sendPluginMissedAttempt( userIdOf( user_uuid ), missedAttemptFor( expired_record.pluginId, expired_record.modeId, session_id, nowEpochMsecs(), PluginMissedAttempt::Reason::Unreachable ) ).isPluginMissedAttempt() )
        m_missedInvitationsWaiting.insert( { expired_record.pluginId, user_uuid } );
    }
    record = findRecord( session_id ); // Core's chatMessageAdded fired in there: a slot may have reached back
    if( record == nullptr )
      continue;
    if( !expired.isEmpty() )
    {
      touchRecord( *record );
      for( const QUuid& user_uuid : std::as_const( expired ) )
      {
        // A ring's card says it already ("No answer"): no line beside it.
        if( !rings )
          writeInviteLine( user_uuid, tr( "The invitation to %1 sent to %2 expired." ).arg( readableNameOf( *record ), nameOf( user_uuid ) ) );
        emit inviteAnswered( session_id, user_uuid, PluginInviteRecord::State::Expired );
      }
    }
    if( findRecord( session_id ) != nullptr )
      advanceInviting( *record );
  }
}

void PluginHost::onHousekeepingTick()
{
  const qint64 now = nowEpochMsecs();
  const qint64 keep_msecs = static_cast<qint64>( std::max( 0, m_config.endedSessionKeepDays ) ) * c_msecsPerDay;
  m_notHereAnswered.clear(); // a NotHere lost on the way is given again at the sender's next resend
  const QList<QUuid> session_ids = m_records.keys();
  for( const QUuid& session_id : session_ids )
  {
    const PluginSession* record = findRecord( session_id );
    if( record != nullptr && record->isEnded() && now - record->updatedAtMsecs >= keep_msecs )
      forgetRecord( session_id );
  }
  pruneSavedOutbox();
  m_missedAttemptRows.removeIf( [ now, keep_msecs ]( const QHash<QUuid, qint64>::iterator& it ) { return now - it.value() >= keep_msecs; } );
  const qint64 stash_msecs = static_cast<qint64>( std::max( 0, m_config.correspondenceInviteExpirySecs ) ) * 1000;
  m_groupInvitationsAwaitingStart.removeIf( [ now, stash_msecs ]( const std::pair<const QUuid&, const ChatMessage&>& kept )
  {
    return !kept.second.timestamp().isValid() || now - kept.second.timestamp().toMSecsSinceEpoch() >= stash_msecs;
  } );
}

void PluginHost::loadSavedOutbox( const QList<PluginOutboxEntry>& entries )
{
  for( const PluginOutboxEntry& entry : entries )
  {
    if( entry.isValid() )
      m_savedOutbox.append( entry );
  }
  pruneSavedOutbox();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "loaded" << m_savedOutbox.size() << "durable plugin message(s) awaiting their sessions";
}

void PluginHost::pruneSavedOutbox()
{
  // A row no session will ever claim -- a live session killed before its Ack, a record pruned while the process was down -- would otherwise
  // be reloaded for good: aged out on endedSessionKeepDays, the same span a finished session's record is kept.
  const qint64 now = nowEpochMsecs();
  const qint64 keep_msecs = static_cast<qint64>( std::max( 0, m_config.endedSessionKeepDays ) ) * c_msecsPerDay;
  for( qsizetype i = m_savedOutbox.size() - 1; i >= 0; --i )
  {
    const PluginOutboxEntry& entry = m_savedOutbox.at( i );
    if( entry.createdAtMsecs == 0 || now - entry.createdAtMsecs < keep_msecs )
      continue; // 0: never stamped, its age unknown -- every row the host writes is stamped
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping a plugin_outbox row of session" << qPrintable( entry.sessionId.toString( QUuid::WithoutBraces ) ) << "sequence" << entry.sequence
                          << "-- unclaimed for" << m_config.endedSessionKeepDays << "day(s)";
    emit outboxEntryRemovalRequested( entry.sessionId, entry.recipientId, entry.sequence );
    m_savedOutbox.removeAt( i );
  }
}

void PluginHost::loadSavedSessions( const QList<PluginSession>& records )
{
  const qint64 now = nowEpochMsecs();
  const qint64 keep_msecs = static_cast<qint64>( std::max( 0, m_config.endedSessionKeepDays ) ) * c_msecsPerDay;
  int loaded = 0;
  for( const PluginSession& saved : records )
  {
    if( !saved.isValid() || findRecord( saved.sessionId ) != nullptr )
      continue;
    if( saved.isEnded() && now - saved.updatedAtMsecs >= keep_msecs )
    {
      emit sessionRemovalRequested( saved.sessionId );
      continue;
    }
    PluginSession record = saved;
    record.persistent = true; // it came from the table
    if( record.state == PluginSessionState::Active )
      record.state = PluginSessionState::Suspended; // the plugin is not running with it: the user resumes it
    keepRecord( record );
    ++loaded;
  }
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "loaded" << loaded << "plugin session record(s)";
}

// The game's own group

void PluginHost::onGroupInvitationReceived( const ChatMessage& message )
{
  const QUuid sender = uuidOf( message.senderId() );
  const QUuid group_uuid = message.invitation().groupUuid;
  if( sender.isNull() || group_uuid.isNull() )
    return;
  for( const PluginSession* record : std::as_const( m_records ) )
  {
    if( record->isEnded() || record->inviterId != sender )
      continue;
    if( record->chatId == group_uuid )
    {
      acceptGameGroupInvitation( message ); // Start came first (a group reused, or a slow invitation)
      return;
    }
    const PluginInviteRecord* own = record->findInvite( localUserId() );
    if( record->isInviting() && own != nullptr && own->state == PluginInviteRecord::State::Accepted )
    {
      // The usual order: the group's invitation, then the Start naming it. The invited side does not know the seat count,
      // so every group invitation from the inviter of an accepted seat is kept aside; one no Start ever names ages out.
      m_groupInvitationsAwaitingStart.insert( group_uuid, message );
      return;
    }
  }
}

void PluginHost::acceptGameGroupInvitation( const ChatMessage& message )
{
  const ChatMessage answer = m_core.answerGroupInvitation( message.senderId(), message.invitation(), true );
  if( !answer.isInvitationAnswer() )
    return;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "accepted the invitation to group" << qPrintable( LogText::quoted( message.invitation().groupName ) ) << "by itself -- the game's own group";
  m_core.addPluginSystemLine( message.senderId(), tr( "You joined the group %1 for the Mini App." ).arg( message.invitation().groupName ) );
}

// Presence and path

void PluginHost::onUserConnected( VNumber user_id )
{
  const QUuid user_uuid = uuidOf( user_id );
  tellPresence( user_uuid, true );
  // Back: the missed invitations waiting for it are on their way; a new one may wait again.
  for( auto it = m_missedInvitationsWaiting.begin(); it != m_missedInvitationsWaiting.end(); )
    it = it->second == user_uuid ? m_missedInvitationsWaiting.erase( it ) : std::next( it );
  // And its traffic for a session not here is answered again: a NotHere lost with the link that went is given at the next ask.
  for( auto it = m_notHereAnswered.begin(); it != m_notHereAnswered.end(); )
    it = it->second == user_uuid ? m_notHereAnswered.erase( it ) : std::next( it );
  for( PluginSessionRuntime* runtime : std::as_const( m_sessions ) )
  {
    for( PluginSessionRuntime::PendingSend& pending : runtime->pending )
    {
      if( pending.recipientId == user_uuid && !pending.everPosted )
        postPending( *runtime, pending, false ); // never posted: the recipient was unknown when sent
    }
  }
  // Back: each live session it takes part in hears from this side first, the Ack of the Start again -- harmless to one that holds
  // it (the same material, a repeated Ack), answered NotHere by one that lost it (a phone ended and started again).
  for( const QUuid& session_id : sessionIds() )
  {
    const PluginSessionRuntime* runtime = findRuntime( session_id );
    if( runtime == nullptr || !runtime->isLiveMode || user_uuid.isNull() || !runtime->record->hasParticipant( user_uuid ) )
      continue;
    if( runtime->record->inviterId == user_uuid )
      m_hostGoneSinceMsecs.remove( session_id );
    sendAck( session_id, user_id, c_startSequence );
  }
}

bool PluginHost::hasUnconfirmedKeyAmong( const QList<QUuid>& participants ) const
{
  return std::ranges::any_of( participants, [ this ]( const QUuid& participant )
  {
    return participant != localUserId() && m_core.userManager().findUserByUuid( participant ).isE2eKeyChangeUnconfirmed();
  } );
}

int PluginHost::endLiveSessionsWith( const QUuid& user_uuid )
{
  // Ended, not suspended: a call or a screen share must not resume toward the new key by itself. A game at its own pace
  // goes on, its moves held in the outbox until the person confirms.
  QList<QUuid> to_end;
  for( const PluginSession* record : std::as_const( m_records ) )
  {
    if( record->isEnded() || !SmartPluginInvitePolicy::isLiveMode( modeOf( record->pluginId, record->modeId ) ) )
      continue;
    if( record->hasParticipant( user_uuid ) || record->inviterId == user_uuid || record->findInvite( user_uuid ) != nullptr )
      to_end.append( record->sessionId );
  }
  int ended = 0;
  for( const QUuid& session_id : std::as_const( to_end ) )
    ended += endSession( session_id, PluginSessionControlPayload::Reason::Ended ) ? 1 : 0;
  if( ended > 0 )
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "ended" << ended << "live session(s) with" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) )
                          << "-- its key changed";
  return ended;
}

void PluginHost::onUserDisconnected( VNumber user_id )
{
  const QUuid user_uuid = uuidOf( user_id );
  // A guest's live table lives in its host's memory alone: with the host gone past liveHostGoneSecs it ends (the tick). A RealTime
  // mode (a call, a screen share) keeps its own reconnection.
  for( const PluginSessionRuntime* runtime : std::as_const( m_sessions ) )
  {
    if( !runtime->isLiveMode || user_uuid.isNull() || runtime->record->inviterId != user_uuid || user_uuid == localUserId()
        || modeOf( runtime->record->pluginId, runtime->record->modeId ).pace != PluginMode::Pace::LiveTurnBased )
      continue;
    if( !m_hostGoneSinceMsecs.contains( runtime->record->sessionId ) )
      m_hostGoneSinceMsecs.insert( runtime->record->sessionId, m_nowMsecs() );
  }
  tellPresence( user_uuid, false );
}

void PluginHost::tellPresence( const QUuid& user_uuid, bool online )
{
  if( user_uuid.isNull() )
    return;
  for( const QUuid& session_id : sessionIds() )
  {
    const PluginSessionRuntime* runtime = findRuntime( session_id );
    if( runtime == nullptr || !runtime->record->hasParticipant( user_uuid ) || ( online && runtime->resumeOffers.contains( user_uuid ) ) )
      continue;
    tellSessionPresence( session_id, user_uuid, online );
  }
}

bool PluginHost::tellSessionPresence( const QUuid& session_id, const QUuid& participant, bool online )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr )
    return false;
  emit participantPresenceChanged( session_id, participant, online );
  runtime = findRuntime( session_id ); // a slot may have reached back
  if( runtime == nullptr )
    return false;
  runtime->session->onParticipantPresenceChanged( participant, online ); // may end the session
  return findRuntime( session_id ) != nullptr && tellPathIfChanged( session_id, participant );
}

bool PluginHost::tellPathIfChanged( const QUuid& session_id, const QUuid& participant )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr )
    return false;
  if( runtime->liveChannel )
    runtime->liveChannel->refreshDirectLinks(); // a link came or went: the channel's worker hears it now
  const PluginParticipantPath path = sessionPathTo( *runtime, participant );
  const auto it = runtime->lastPathTold.constFind( participant );
  if( it != runtime->lastPathTold.constEnd() && it.value() == path )
    return true;
  runtime->lastPathTold.insert( participant, path );
  runtime->session->onParticipantPathChanged( participant, path ); // may end the session
  return findRuntime( session_id ) != nullptr;
}

// The live channel

LiveChannel* PluginHost::liveChannelForSession( const QUuid& session_id ) const
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  return runtime != nullptr && runtime->liveChannel && runtime->liveChannelReadyTold ? runtime->liveChannel.get() : nullptr;
}

QJsonArray PluginHost::liveChannelsJson() const
{
  QJsonArray channels;
  for( const PluginSessionRuntime* runtime : std::as_const( m_sessions ) )
  {
    if( runtime->liveChannel )
      channels.append( runtime->liveChannel->toJson() );
  }
  return channels;
}

void PluginHost::onLiveChannelFrameReceived( VNumber user_id, const Message& message )
{
  const QUuid sender = uuidOf( user_id );
  UdpLiveChannel* channel = nullptr;
  for( const PluginSessionRuntime* runtime : std::as_const( m_sessions ) )
  {
    if( runtime->liveChannel && runtime->liveChannel->hasMaterialFrom( sender ) )
    {
      channel = runtime->liveChannel.get();
      break;
    }
  }
  if( channel == nullptr )
  {
    m_core.networkStats().noteLiveChannelUnframed();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping a live channel frame from user id" << user_id << "-- no live channel pairs with it";
    return;
  }
  channel->onFallbackFrame( sender, message.data() ); // outside the loop: a frame's callback may end the session
}

void PluginHost::openLiveChannel( PluginSessionRuntime& runtime )
{
  const PluginSession& record = *runtime.record;
  UdpLiveChannel::Settings settings;
  settings.port = static_cast<quint16>( m_config.liveChannelPort );
  settings.replayWindow = m_config.liveChannelReplayWindow;
  settings.longGapMsecs = m_config.liveChannelLongGapMsecs;
  settings.timing.probeMsecs = static_cast<qint64>( m_config.liveChannelProbeSecs ) * 1000;
  settings.timing.probeIntervalMsecs = m_config.liveChannelProbeIntervalMsecs;
  settings.timing.keepaliveMsecs = m_config.liveChannelKeepaliveMsecs;
  settings.timing.reprobeMsecs = static_cast<qint64>( m_config.liveChannelReprobeSecs ) * 1000;
  settings.timing.forceTcp = m_config.liveChannelForceTcp != 0;
  const bool local_is_inviter = record.inviterId.isNull() || record.inviterId == localUserId();

  std::unique_ptr<UdpLiveChannel, PluginSessionRuntime::LiveChannelCloser> channel(
    new UdpLiveChannel( record.sessionId, local_is_inviter, settings, m_liveChannelTransportFactory(), &m_core.networkStats(), liveChannelThread(), this ) );
  // Inline, the host's clock (a test moves it); on the live channel thread the worker keeps its own monotonic clock -- every timestamp it
  // compares is its own -- so it never reads this object nor a test clock another thread moves.
  if( !m_liveChannelThreaded )
    channel->setMonotonicClock( m_nowMsecs );
  channel->setKeySource( m_liveChannelKeySource );
  channel->setDirectLinkCheck( [ this ]( const QUuid& participant ) { return isDirectlyLinked( participant ); } );
  if( !channel->open() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( record.sessionId.toString( QUuid::WithoutBraces ) ) << "runs without its live channel -- no UDP port";
    return;
  }

  const QUuid session_id = record.sessionId;
  connect( channel.get(), &UdpLiveChannel::frameReceived, this,
           [ this, session_id ]( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes )
           { onLiveFrame( session_id, from, stream_id, sequence, timestamp_msecs, bytes ); } );
  connect( channel.get(), &UdpLiveChannel::pathChanged, this,
           [ this, session_id ]( const QUuid& participant, LiveChannelPath ) { onLiveChannelPathChanged( session_id, participant ); } );
  connect( channel.get(), &UdpLiveChannel::fallbackFrameReady, this, &PluginHost::onLiveChannelFallbackFrame );

  // For now it is a star around the inviter: the inviter pairs with every participant, a participant with the inviter only (its Start carried
  // the key); the other pairs of a table of three or four have no material and use PluginData.
  for( const QUuid& participant : record.participants )
  {
    if( participant != localUserId() && ( local_is_inviter || participant == record.inviterId ) )
      channel->addPeer( participant );
  }
  runtime.liveChannel = std::move( channel );
}

QThread* PluginHost::liveChannelThread()
{
  if( !m_liveChannelThreaded )
    return nullptr;
  if( !mp_liveChannelThread )
  {
    mp_liveChannelThread = std::make_unique<QThread>();
    mp_liveChannelThread->setObjectName( QStringLiteral( "LiveChannelThread" ) );
    // Frames on time before the rest of the process, like the call's media thread (on Linux it needs rtkit to mean anything).
    mp_liveChannelThread->start( QThread::TimeCriticalPriority );
  }
  return mp_liveChannelThread.get();
}

bool PluginHost::isDirectlyLinked( const QUuid& participant ) const
{
  return pathTo( participant ).kind == PluginParticipantPath::Kind::Direct;
}

bool PluginHost::isLiveMaterialRefused( const PluginSessionControlPayload& control, VNumber user_id ) const
{
  if( control.liveChannelDirectionKey().isEmpty() || !m_core.isDeliveringPlaintextRelay() )
    return false;
  // The relay read the key, and the origin is only the envelope's claim: CoreChat's rule for an invitation's answer.
  m_core.networkStats().notePluginDataDropped();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "not taking live channel material of session" << qPrintable( control.sessionId().toString( QUuid::WithoutBraces ) )
                        << "from user id" << user_id << "through a plaintext relay envelope";
  return true;
}

bool PluginHost::takeLiveMaterial( const QUuid& session_id, const QUuid& participant, const PluginSessionControlPayload& control )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || !runtime->liveChannel || control.liveChannelDirectionKey().isEmpty() )
    return false;
  if( !runtime->liveChannel->takeMaterial( participant, control ) )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "has no live channel pair with"
                          << qPrintable( participant.toString( QUuid::WithoutBraces ) ) << "-- its material is ignored";
    return false;
  }
  return true;
}

void PluginHost::announceLiveChannel( const QUuid& session_id )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || !runtime->liveChannel )
    return;
  if( !runtime->liveChannelReadyTold )
  {
    runtime->liveChannelReadyTold = true;
    runtime->session->onLiveChannelReady(); // may end the session
    runtime = findRuntime( session_id );
    if( runtime == nullptr || !runtime->liveChannel )
      return;
  }
  runtime->liveChannel->evaluate(); // both sides probe at once; the path (Probing) is told
}

void PluginHost::onLiveFrame( const QUuid& session_id, const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes )
{
  PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || !runtime->liveChannelReadyTold )
    return;
  runtime->session->onLiveFrameReceived( from, stream_id, sequence, timestamp_msecs, bytes ); // may end the session: runtime not used after this
}

void PluginHost::onLiveChannelPathChanged( const QUuid& session_id, const QUuid& participant )
{
  const PluginSessionRuntime* runtime = findRuntime( session_id );
  if( runtime == nullptr || !runtime->liveChannel )
    return;
  emit liveChannelPathChanged( session_id, participant, runtime->liveChannel->pathTo( participant ) );
  tellPathIfChanged( session_id, participant );
}

void PluginHost::onLiveChannelFallbackFrame( const QUuid& participant, const QByteArray& frame )
{
  const VNumber user_id = userIdOf( participant );
  if( user_id == ID_INVALID || !isDirectlyLinked( participant ) ) // the channel's worker knew the link a queue hop ago: this check is the last word
  {
    // The fallback rides a direct link only -- through a relay a 50 fps stream needs a per-session cap, not built.
    m_core.networkStats().noteLiveChannelNotSent();
    return;
  }
  m_core.postPluginMessage( user_id, Message( Message::Type::LiveChannelFrame, frame ), SmartOutbox::Kind::Fresh );
}

quint32 PluginHost::miniAppVersion( const QString& id ) const
{
#if defined( BEEBEEP_USE_MINI_APPS )
  const RegisteredPlugin* registered = findRegistered( id ); // on or off
  if( registered != nullptr && dynamic_cast<const MiniAppPlugin*>( registered->plugin ) != nullptr )
    return registered->plugin->manifest().version;
#else
  Q_UNUSED( id )
#endif
  return 0;
}

QByteArray PluginHost::miniAppIconPng( const QString& id ) const
{
#if defined( BEEBEEP_USE_MINI_APPS )
  const RegisteredPlugin* registered = findRegistered( id ); // on or off
  const auto* mini_app = registered != nullptr ? dynamic_cast<const MiniAppPlugin*>( registered->plugin ) : nullptr;
  if( mini_app != nullptr )
    return mini_app->info().iconPng;
#else
  Q_UNUSED( id )
#endif
  return QByteArray();
}
