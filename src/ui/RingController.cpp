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


#include "RingController.h"
#include "AudioDeviceController.h"
#include "CoreClient.h"
#include "ForegroundProbeInterface.h"
#include "FormFactor.h"
#include "Log.h"
#include "MicrophoneAccess.h"
#include "PluginController.h"
#include "PluginShownName.h"
#include "RingTone.h"
#include "SystemQuietProbe.h"

#include <QGuiApplication>
#include <QPermissions>
#include <QScreen>
#include <QWindow>

#include <algorithm>

RingController::RingController( CoreClient& client, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_microphoneGate( QMicrophonePermission(), QStringLiteral( "microphone" ), this ),
   m_ringWindowSupported( ringWindowSupportedOn( QGuiApplication::platformName() ) )
{
  setObjectName( QStringLiteral( "RingController" ) );
  connect( this, &RingController::ringingChanged, this, &RingController::updatePresentation ); // where it shows follows what rings
  m_outcomeTimer.setSingleShot( true );
  m_outcomeTimer.setInterval( c_callingOutcomeMsecs );
  connect( &m_outcomeTimer, &QTimer::timeout, this, &RingController::clearCalling );
  m_quietTimer.setInterval( c_quietRecheckMsecs );
  connect( &m_quietTimer, &QTimer::timeout, this, &RingController::updateTone );
  connect( &m_microphoneGate, &PermissionGate::denied, this, [ this ]()
  {
    emit microphoneDenied( mp_microphoneAccess ? mp_microphoneAccess->deniedText()
                                               : MicrophoneAccess::deniedLine( WindowsMicrophoneConsent::Verdict::Allowed ) );
  } );

  connect( &m_client, &CoreClient::inviteReceived, this, &RingController::onInviteReceived );
  connect( &m_client, &CoreClient::sessionEnded, this, [ this ]( const QUuid& session_id, PluginSessionControlPayload::Reason reason )
  {
    forgetRing( session_id );
    releaseAnswered( session_id ); // answered, and it came to nothing: the next rings
    // Over while it still rang there: nobody took it (an End while it rings is this side's own cancel, cleared already) --
    // or this side answered another ring meanwhile, and PluginHost ended this one Busy: nothing to tell.
    if( m_calling.value( QStringLiteral( "sessionId" ) ).toString() == session_id.toString( QUuid::WithoutBraces )
        && m_calling.value( QStringLiteral( "state" ) ).toString() == QLatin1String( "calling" ) )
    {
      if( reason == PluginSessionControlPayload::Reason::Busy )
        clearCalling();
      else
        setOutcome( reason == PluginSessionControlPayload::Reason::Unavailable ? QStringLiteral( "unavailable" ) : QStringLiteral( "noAnswer" ) );
    }
    else if( reason == PluginSessionControlPayload::Reason::NoMicrophone )
      emit noticeRequested( microphoneEndText( session_id ) ); // a call that could not go on: both people read why
  } );
  connect( &m_client, &CoreClient::sessionStarted, this, [ this ]( const PluginSession& session )
  {
    forgetRing( session.sessionId );
    releaseAnswered( session.sessionId ); // PluginHost has answered Busy to whatever waited behind it already
    // Answered: the strip gives way to the session's own screen.
    if( m_calling.value( QStringLiteral( "sessionId" ) ).toString() == session.sessionId.toString( QUuid::WithoutBraces ) )
      clearCalling();
  } );
  connect( &m_client, &CoreClient::inviteAnswered, this, [ this ]( const QUuid& session_id, const QUuid&, PluginInviteRecord::State state )
  {
    if( m_calling.value( QStringLiteral( "sessionId" ) ).toString() != session_id.toString( QUuid::WithoutBraces ) )
      return;
    switch( state )
    {
    case PluginInviteRecord::State::Declined: setOutcome( QStringLiteral( "declined" ) ); break;
    case PluginInviteRecord::State::Busy: setOutcome( QStringLiteral( "busy" ) ); break;
    case PluginInviteRecord::State::Unavailable: setOutcome( QStringLiteral( "unavailable" ) ); break;
    case PluginInviteRecord::State::NoMicrophone: setOutcome( QStringLiteral( "noMicrophone" ) ); break;
    case PluginInviteRecord::State::Expired: setOutcome( QStringLiteral( "noAnswer" ) ); break;
    case PluginInviteRecord::State::Pending:
    case PluginInviteRecord::State::Accepted:
    case PluginInviteRecord::State::Replaced:
    case PluginInviteRecord::State::NumStates: break;
    }
  } );
  // A chat muted or unmuted, the notifications or their sound switched, while it rings: the ring follows.
  connect( &m_client, &CoreClient::chatMutedChanged, this, &RingController::updateTone );
  connect( &m_client, &CoreClient::notificationsEnabledChanged, this, &RingController::updateTone );
  connect( &m_client, &CoreClient::notificationSoundEnabledChanged, this, &RingController::updateTone );
}

RingController::~RingController() = default;

void RingController::setRingTone( RingTone* p_ring_tone )
{
  mp_ringTone = p_ring_tone;
}

void RingController::setQuietProbe( SystemQuietProbe* p_quiet_probe )
{
  mp_quietProbe = p_quiet_probe;
}

void RingController::setFormFactor( const FormFactor* p_form_factor )
{
  if( mp_formFactor )
    disconnect( mp_formFactor, nullptr, this, nullptr );
  mp_formFactor = p_form_factor;
  if( mp_formFactor )
    connect( mp_formFactor, &FormFactor::isPhoneChanged, this, &RingController::updatePresentation );
  updatePresentation();
}

void RingController::setWindowActive( bool active )
{
  if( m_windowActive == active )
    return;
  m_windowActive = active;
  updatePresentation();
}

void RingController::setForegroundProbe( ForegroundProbeInterface* p_foreground_probe ) noexcept
{
  mp_foregroundProbe = p_foreground_probe;
}

void RingController::setRingWindowSupported( bool supported )
{
  if( m_ringWindowSupported == supported )
    return;
  m_ringWindowSupported = supported;
  updatePresentation();
}

bool RingController::ringWindowSupportedOn( const QString& platform_name ) noexcept
{
  return !FormFactor::isMobilePlatform() && !platform_name.startsWith( QLatin1String( "wayland" ) );
}

void RingController::holdRingWindow( bool held )
{
  m_ringWindowHeld = held && shownRing() != nullptr;
  updatePresentation();
}

void RingController::updatePresentation()
{
  if( shownRing() == nullptr )
    m_ringWindowHeld = false; // the ring is over: nothing left to hold
  // Asked now, while something rings and Qt says active: the only case its answer changes anything.
  m_foregroundOurs = shownRing() == nullptr || !m_windowActive || mp_foregroundProbe == nullptr || mp_foregroundProbe->isForegroundOurs();
  const bool strip = ringStripShown();
  const bool full_screen = ringFullScreen();
  const bool window = ringWindowShown();
  if( strip == m_shownStrip && full_screen == m_shownFullScreen && window == m_shownWindow )
    return;
  m_shownStrip = strip;
  m_shownFullScreen = full_screen;
  m_shownWindow = window;
  emit presentationChanged();
}

void RingController::setCallingOutcomeMsecs( int msecs )
{
  m_outcomeTimer.setInterval( msecs );
}

void RingController::setQuietRecheckMsecs( int msecs )
{
  m_quietTimer.setInterval( msecs );
}

const ChatMessage* RingController::shownRing() const
{
  return m_rings.isEmpty() || !m_answeredSession.isNull() ? nullptr : &m_rings.first();
}

QVariantMap RingController::ringing() const
{
  const ChatMessage* shown = shownRing();
  if( shown == nullptr )
    return {};
  const ChatMessage& message = *shown;
  const PluginInvitation& invitation = message.pluginInvitation();
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( invitation.pluginId );
  const PluginMode mode = manifest ? manifest->mode( invitation.modeId ) : PluginMode();
  const User caller = m_client.state().users().findUser( message.senderId() );
  const QDateTime avatar_modified = caller.avatar().lastModified();
  const QString mode_name = PluginShownName::mode( manifest, invitation.pluginId, invitation.modeId, invitation.modeName, invitation.pluginName );
  return {
    { QStringLiteral( "sessionId" ), invitation.sessionId.toString( QUuid::WithoutBraces ) },
    { QStringLiteral( "pluginId" ), invitation.pluginId },
    { QStringLiteral( "modeId" ), invitation.modeId },
    { QStringLiteral( "pluginName" ), invitation.pluginName },
    { QStringLiteral( "modeName" ), mode_name },
    { QStringLiteral( "iconName" ), mode.iconName },
    { QStringLiteral( "callerId" ), QVariant::fromValue( caller.id() ) },
    { QStringLiteral( "callerName" ), caller.profile().displayName() },
    { QStringLiteral( "colorHex" ), caller.profile().color() },
    { QStringLiteral( "avatarVersion" ), avatar_modified.isValid() ? avatar_modified.toMSecsSinceEpoch() : qint64( 0 ) },
    { QStringLiteral( "needsMicrophone" ), mode.needsMicrophone },
    //: The ring's own page and window, under who rings and the mode; three dots that breathe follow it.
    { QStringLiteral( "stateText" ), tr( "Ringing" ) },
    //: %1 is who rings, %2 the mode ("Voice call").
    { QStringLiteral( "text" ), tr( "%1 is calling: %2" ).arg( caller.profile().displayName(), mode_name ) },
    // The ring window's own title, the taskbar's: the name first, as every title that names a person.
    //: A window's title: a person's name - the service ("Alessandra - Voice call").
    { QStringLiteral( "title" ), tr( "%1 - %2" ).arg( caller.profile().displayName(), mode_name ) },
  };
}

bool RingController::ringStripShown() const
{
  return shownRing() != nullptr && !ringFullScreen();
}

bool RingController::ringFullScreen() const
{
  return shownRing() != nullptr && mp_formFactor && mp_formFactor->isPhone();
}

bool RingController::ringWindowShown() const
{
  const ChatMessage* shown = shownRing();
  if( shown == nullptr || !m_ringWindowSupported || ( m_windowActive && m_foregroundOurs && !m_ringWindowHeld ) )
    return false;
  // The desktop notification's own rule, the notice it replaces: the notifications on, the system not quiet.
  return m_client.state().settings().notificationsEnabled() && ( mp_quietProbe == nullptr || !mp_quietProbe->isQuiet() );
}

void RingController::placeRingWindow( QWindow* p_ring_window, QWindow* p_main_window ) const
{
  if( p_ring_window == nullptr )
    return;
#if defined( Q_OS_MACOS )
  // Qt's own switch, private: macOS hides a tool window while another application is active, and this one is
  // shown exactly then. Windows shows a Tool window without activating it by itself.
  p_ring_window->setProperty( "_q_macAlwaysShowToolWindow", true );
#endif
  QScreen* p_screen = p_main_window != nullptr && p_main_window->screen() != nullptr ? p_main_window->screen() : QGuiApplication::primaryScreen();
  if( p_screen == nullptr )
    return;
  p_ring_window->setScreen( p_screen );
  p_ring_window->setPosition( ringWindowPosition( p_screen->availableGeometry(), p_ring_window->size(), c_systemNotificationColumnPx ) );
}

QPoint RingController::ringWindowPosition( const QRect& available, const QSize& size, int bottom_reserve ) noexcept
{
  const int x = std::max( available.left(), available.left() + available.width() - size.width() - c_ringWindowMarginPx );
  const int y = std::max( available.top(), available.top() + available.height() - bottom_reserve - size.height() - c_ringWindowMarginPx );
  return { x, y };
}

void RingController::onInviteReceived( const ChatMessage& message, const QString& auto_answer )
{
  const PluginInvitation& invitation = message.pluginInvitation();
  if( !auto_answer.isEmpty() || message.senderId() == ID_LOCAL_USER || !invitation.isValid() )
    return; // BeeBEEP answered by itself: nothing rings
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( invitation.pluginId );
  if( !manifest || !manifest->mode( invitation.modeId ).rings )
    return;
  if( std::ranges::any_of( m_rings, [ &invitation ]( const ChatMessage& ring ) { return ring.pluginInvitation().sessionId == invitation.sessionId; } ) )
    return;
  m_rings.append( message );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "rings for session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) ) << "from user id" << message.senderId();
  if( m_rings.size() == 1 )
    announceShownRing();
  updateTone();
  emit ringingChanged();
}

void RingController::catchUpWithTheStart()
{
  const QList<ChatMessage> ringing = m_client.state().plugins().ringingInvitations();
  for( const ChatMessage& message : ringing )
    onInviteReceived( message, QString() );
}

void RingController::announceShownRing()
{
  const ChatMessage* ring = shownRing();
  if( ring == nullptr )
    return;
  const QVariantMap shown = ringing();
  // A computer's ring window is the notice itself: the notification only where none can show.
  emit ringStarted( shown.value( QStringLiteral( "callerName" ) ).toString(), shown.value( QStringLiteral( "text" ) ).toString(), ring->senderId(), ring->messageUuid(), !m_ringWindowSupported );
}

void RingController::releaseAnswered( const QUuid& session_id )
{
  if( m_answeredSession.isNull() || m_answeredSession != session_id )
    return;
  m_answeredSession = QUuid();
  if( m_rings.isEmpty() )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "rings again for the" << m_rings.size() << "waiting behind session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) );
  announceShownRing();
  updateTone();
  emit ringingChanged();
}

void RingController::forgetRing( const QUuid& session_id )
{
  const auto it = std::ranges::find_if( m_rings, [ &session_id ]( const ChatMessage& ring ) { return ring.pluginInvitation().sessionId == session_id; } );
  if( it == m_rings.end() )
    return;
  const bool was_shown = it == m_rings.begin();
  const QUuid notification_id = it->messageUuid();
  m_rings.erase( it );
  emit ringEnded( notification_id );
  if( was_shown )
    announceShownRing(); // the one waiting behind it rings now -- unless the one gone was answered: then it waits for its Start
  updateTone();
  emit ringingChanged();
}

void RingController::updateTone()
{
  const ChatMessage* shown = shownRing();
  // The system's quiet has no signal: asked again while something rings.
  if( shown == nullptr )
    m_quietTimer.stop();
  else if( !m_quietTimer.isActive() )
    m_quietTimer.start();
  updatePresentation(); // the ring window follows the notifications' switch and the quiet
  if( mp_ringTone == nullptr )
    return;
  shown = shownRing(); // QML heard the presentation change: a handler may have answered or dropped the ring
  // The beep's own switches: a ring is a notification that sounds.
  const CoreState& state = m_client.state();
  const bool sound_off = !state.settings().notificationsEnabled() || !state.settings().notificationSoundEnabled();
  const bool quiet = shown != nullptr && mp_quietProbe != nullptr && mp_quietProbe->isQuiet();
  const bool muted = shown != nullptr && state.chats().isChatMuted( shown->senderId() );
  if( shown == nullptr || sound_off || quiet || muted )
    mp_ringTone->stop();
  else
    mp_ringTone->start();
}

void RingController::answer( bool accept )
{
  answerShown( accept, false );
}

void RingController::answerShown( bool accept, bool notice_brings_window )
{
  const ChatMessage* shown = shownRing();
  if( shown == nullptr )
    return;
  const ChatMessage message = *shown;
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( message.pluginInvitation().pluginId );
  const bool needs_microphone = manifest && manifest->mode( message.pluginInvitation().modeId ).needsMicrophone;
  if( accept && needs_microphone )
    m_microphoneGate.whenAllowed( [ this, message, notice_brings_window ]() { answerNow( message, true, notice_brings_window ); } );
  else
    answerNow( message, accept, notice_brings_window );
}

void RingController::answerFromRingWindow( bool accept )
{
  if( accept )
  {
    emit mainWindowRequested(); // the call and whatever is said about it are there
    answer( true );
    return;
  }
  // A decline that could not go says why in the main window: brought forward only then.
  answerShown( false, true );
}

void RingController::answerNow( const ChatMessage& message, bool accept, bool notice_brings_window )
{
  const PluginInvitation invitation = message.pluginInvitation();
  if( !std::ranges::any_of( m_rings, [ &invitation ]( const ChatMessage& ring ) { return ring.pluginInvitation().sessionId == invitation.sessionId; } ) )
    return; // over while the microphone was asked, or answered already
  const User caller = m_client.state().users().findUser( message.senderId() );
  const QString caller_name = caller.profile().displayName();
  // Gone at the press, the answer still on its way: a second press finds nothing to answer. Accepted, the session's
  // Start comes and opens its screen, and what waits behind it stays unseen until then -- or until the answer could not go.
  if( accept )
    m_answeredSession = invitation.sessionId;
  forgetRing( invitation.sessionId );
  m_client.answerPluginInvitation( caller.privateUuid(), invitation, accept, this, [ this, invitation, accept, caller_name, notice_brings_window ]( std::pair<bool, bool> answer )
  {
    const auto [ answered, over ] = answer;
    if( answered )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << ( accept ? "answers" : "declines" ) << "the ring of session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) );
      return;
    }
    if( accept )
      releaseAnswered( invitation.sessionId ); // nothing to wait for: what waits behind it rings now
    // Why, from the facts: over (expired, or ended there), a live session here, else it could not go out (the link, the cap).
    const CoreStatePlugins& plugins = m_client.state().plugins();
    QString why;
    if( over )
      //: An answer to a ring that came too late; %1 is who rang.
      why = tr( "Too late: %1 is no longer calling" ).arg( caller_name );
    else if( accept && plugins.findManifest( invitation.pluginId ) && plugins.hasActiveLiveSession( invitation.pluginId ) )
      why = PluginController::liveSessionBusyText( plugins, invitation.pluginId );
    else
      //: %1 is who rang: the answer could not be sent.
      why = tr( "Could not answer %1" ).arg( caller_name );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "could not" << ( accept ? "answer" : "decline" ) << "the ring of session" << qPrintable( invitation.sessionId.toString( QUuid::WithoutBraces ) )
                    << ( over ? "-- too late, it is over" : "-- refused here" );
    if( accept || !over ) // a decline that came too late wanted it gone anyway
    {
      emit noticeRequested( why );
      if( notice_brings_window )
        emit mainWindowRequested();
    }
  } );
}

QString RingController::callBlockedText() const
{
  QString other_name;
  if( m_startingCall )
    other_name = m_startingCallName; // the ring asked of Core, its answer not back yet
  else if( m_calling.value( QStringLiteral( "state" ) ).toString() == QLatin1String( "calling" ) )
    other_name = m_calling.value( QStringLiteral( "otherName" ) ).toString();
  else
    return QString();
  //: A second ring refused while the first rings there; %1 is who is being called.
  return tr( "You are already calling %1" ).arg( other_name );
}

void RingController::call( const QString& plugin_id, const QString& mode_id, VNumber user_id )
{
  if( const QString blocked = callBlockedText(); !blocked.isEmpty() )
  {
    emit noticeRequested( blocked );
    return;
  }
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( plugin_id );
  if( !manifest || manifest->mode( mode_id ).id.isEmpty() )
    return;
  // The inviter of such a mode is the one whose screen is seen: it starts from its own question alone.
  if( manifest->mode( mode_id ).capturesScreen )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refuses to call in a mode that captures the screen:" << mode_id;
    return;
  }
  // The one place a ring starts: the header's button, Call back, the console and a shortcut all meet the rule here.
  if( manifest->mode( mode_id ).needsMicrophone && m_microphoneMissing )
  {
    emit noticeRequested( noMicrophoneText() );
    return;
  }
  if( manifest->mode( mode_id ).needsMicrophone )
    m_microphoneGate.whenAllowed( [ this, plugin_id, mode_id, user_id ]() { startCall( plugin_id, mode_id, user_id ); } );
  else
    startCall( plugin_id, mode_id, user_id );
}

void RingController::startCall( const QString& plugin_id, const QString& mode_id, VNumber user_id )
{
  const User other = m_client.state().users().findUser( user_id );
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( plugin_id );
  if( !other.isValid() || !manifest )
    return;
  if( const QString blocked = callBlockedText(); !blocked.isEmpty() )
  {
    emit noticeRequested( blocked ); // a second tap granted while the microphone was asked
    return;
  }
  m_startingCall = true;
  m_startingCallName = other.profile().displayName();
  emit callingChanged(); // callBlockedText() says it now
  m_client.startInviting( plugin_id, mode_id, { other.privateUuid() }, this, [ this, plugin_id, mode_id, other ]( const PluginInviteOutcome& outcome )
  {
    m_startingCall = false;
    m_startingCallName.clear();
    emit callingChanged();
    showCalling( plugin_id, mode_id, other, outcome );
  } );
}

void RingController::showCalling( const QString& plugin_id, const QString& mode_id, const User& other, const PluginInviteOutcome& outcome )
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  const PluginManifest manifest = plugins.findManifest( plugin_id ).value_or( PluginManifest() );
  const PluginMode mode = manifest.mode( mode_id );
  if( !outcome.isValid() )
  {
    QString why;
    if( plugins.hasActiveLiveSession( plugin_id ) )
      why = PluginController::liveSessionBusyText( plugins, plugin_id );
    else if( !outcome.refused.isEmpty() )
      why = outcome.refused.first().verdict == SmartPluginInvitePolicy::Verdict::InLiveSession ? PluginController::liveSessionBusyText( plugins, plugin_id )
                                                                                                 : PluginController::reasonText( outcome.refused.first().verdict, manifest.name, false );
    //: %1 is who could not be rung.
    QString notice = tr( "Could not call %1" ).arg( other.profile().displayName() );
    if( !why.isEmpty() )
      //: %1 is who could not be rung, %2 why ("Offline", "You are already in a session").
      notice = tr( "Could not call %1: %2" ).arg( other.profile().displayName(), why );
    if( const QString added = PluginController::addedAsContactsText( m_client.state().users(), outcome ); !added.isEmpty() )
      notice = added + u'\n' + notice;
    emit noticeRequested( notice );
    return;
  }
  if( const QString added = PluginController::addedAsContactsText( m_client.state().users(), outcome ); !added.isEmpty() )
    emit noticeRequested( added );
  m_outcomeTimer.stop();
  const QDateTime avatar_modified = other.avatar().lastModified();
  m_calling = {
    { QStringLiteral( "sessionId" ), outcome.sessionId.toString( QUuid::WithoutBraces ) },
    { QStringLiteral( "pluginId" ), plugin_id },
    { QStringLiteral( "modeId" ), mode_id },
    { QStringLiteral( "pluginName" ), manifest.name },
    { QStringLiteral( "modeName" ), mode.name.isEmpty() ? manifest.name : mode.name },
    { QStringLiteral( "iconName" ), mode.iconName },
    { QStringLiteral( "otherId" ), QVariant::fromValue( other.id() ) },
    { QStringLiteral( "otherName" ), other.profile().displayName() },
    { QStringLiteral( "colorHex" ), other.profile().color() },
    { QStringLiteral( "avatarVersion" ), avatar_modified.isValid() ? avatar_modified.toMSecsSinceEpoch() : qint64( 0 ) },
  };
  // The pager: nothing rings there -- the missed attempt went instead.
  if( outcome.invited.isEmpty() && !outcome.sentAsMissed.isEmpty() )
  {
    setOutcome( QStringLiteral( "unreachable" ) );
    return;
  }
  m_calling.insert( QStringLiteral( "state" ), QStringLiteral( "calling" ) );
  m_calling.insert( QStringLiteral( "text" ), callingText( QStringLiteral( "calling" ), other.profile().displayName() ) );
  m_calling.insert( QStringLiteral( "canCancel" ), true );
  emit callingChanged();
}

void RingController::cancelCalling()
{
  const QString session_id = m_calling.value( QStringLiteral( "sessionId" ) ).toString();
  const bool ringing_there = m_calling.value( QStringLiteral( "state" ) ).toString() == QLatin1String( "calling" );
  clearCalling(); // first: the End's sessionEnded() finds nothing ringing to call unanswered
  if( ringing_there )
    m_client.endSession( QUuid::fromString( session_id ) );
}

void RingController::dismissCalling()
{
  if( m_calling.value( QStringLiteral( "state" ) ).toString() != QLatin1String( "calling" ) )
    clearCalling();
}

void RingController::setOutcome( const QString& state )
{
  if( m_calling.isEmpty() )
    return;
  m_calling.insert( QStringLiteral( "state" ), state );
  m_calling.insert( QStringLiteral( "text" ), callingText( state, m_calling.value( QStringLiteral( "otherName" ) ).toString() ) );
  m_calling.insert( QStringLiteral( "canCancel" ), false );
  m_outcomeTimer.start();
  emit callingChanged();
}

void RingController::clearCalling()
{
  m_outcomeTimer.stop();
  if( m_calling.isEmpty() )
    return;
  m_calling.clear();
  emit callingChanged();
}

QString RingController::callingText( const QString& state, const QString& other_name ) const
{
  //: The caller's strip while it rings there; %1 is who is called.
  if( state == QLatin1String( "calling" ) )
    return tr( "Calling %1..." ).arg( other_name );
  //: The pager: %1 was away, and will see a missed-call line when back.
  if( state == QLatin1String( "unreachable" ) )
    return tr( "%1 is not reachable now: they will see that you called" ).arg( other_name );
  if( state == QLatin1String( "declined" ) )
    return tr( "%1 declined" ).arg( other_name );
  if( state == QLatin1String( "busy" ) )
    return tr( "%1 is busy" ).arg( other_name );
  //: %1 does not have the plugin %2, or has its kind turned off.
  if( state == QLatin1String( "unavailable" ) )
    return tr( "%1 does not have %2" ).arg( other_name, m_calling.value( QStringLiteral( "pluginName" ) ).toString() );
  //: The caller's strip: %1's computer lists no microphone, so it answered by itself without ringing.
  if( state == QLatin1String( "noMicrophone" ) )
    return tr( "%1 has no microphone" ).arg( other_name );
  return tr( "No answer from %1" ).arg( other_name );
}

void RingController::setAudioDevices( const AudioDeviceController* p_devices )
{
  if( mp_audioDevices )
    disconnect( mp_audioDevices, nullptr, this, nullptr );
  mp_audioDevices = p_devices;
  const auto follow = [ this ]()
  {
    const bool missing = mp_audioDevices && mp_audioDevices->isMicrophoneMissing();
    if( missing == m_microphoneMissing )
      return;
    m_microphoneMissing = missing;
    qCInfo( lcUi ) << qPrintable( objectName() ) << ( missing ? "lists no microphone: a call is refused here and answered noMicrophone"
                                                              : "lists a microphone again: calls as usual" );
    m_client.setMicrophoneMissing( missing );
    emit microphoneMissingChanged();
  };
  if( mp_audioDevices )
    connect( mp_audioDevices, &AudioDeviceController::devicesChanged, this, follow );
  follow();
}

QString RingController::microphoneEndText( const QUuid& session_id ) const
{
  const PluginSession ended = m_client.state().plugins().session( session_id );
  if( ended.endedHere )
    //: A call ended at once: this computer's microphone did not start.
    return tr( "The call ended: your microphone could not start" );
  const QUuid local_uuid = m_client.state().users().findUser( ID_LOCAL_USER ).privateUuid();
  QString other_name;
  for( const QUuid& participant : ended.participants )
  {
    if( participant != local_uuid )
      other_name = m_client.state().users().findUserByUuid( participant ).profile().displayName();
  }
  if( other_name.isEmpty() )
    return tr( "The call ended: a microphone could not start" );
  //: A call ended at once: %1's microphone did not start.
  return tr( "The call ended: %1's microphone could not start" ).arg( other_name );
}

QString RingController::noMicrophoneText() const
{
  //: The call button's reason, said by its tooltip, a screen reader and a tap: no microphone is connected.
  return m_microphoneMissing ? tr( "No microphone found: connect one to call" ) : QString();
}

void RingController::setMicrophoneAccess( MicrophoneAccess* access )
{
  mp_microphoneAccess = access;
  if( !access )
    return;
  m_microphoneGate.setSystem( [ access ]() { return access->status(); },
                              [ access ]( QObject* context, std::function<void( bool granted )> answered ) { access->request( context, std::move( answered ) ); } );
}
