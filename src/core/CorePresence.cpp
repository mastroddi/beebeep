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

#include "Core.h"
#include "Group.h"
#include "Log.h"
#include "NetworkDefaults.h"
#include "PluginHost.h"
#include "PluginSession.h"
#include "PresenceStatusPayload.h"

#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The call plugin's id, as its manifest says: one of its sessions Active is "In a call". */
constexpr auto c_callPluginId = "net.beebeep.call";

/** Busy set by hand, kept across a restart. */
constexpr auto c_busySettingsKey = "Presence/Busy";
/** Busy's end, ISO 8601 UTC; absent or empty: until changed. */
constexpr auto c_busyEndsAtUtcSettingsKey = "Presence/BusyEndsAtUtc";

/** Minutes without input before Away; 0: never. */
constexpr auto c_awayAfterMinutesSettingsKey = "Presence/AwayAfterMinutes";
/** 5.8.6's own minutes (UserAwayTimeout), on by default. */
constexpr int c_defaultAwayAfterMinutes = 10;
/** 5.x's longest. */
constexpr int c_longestAwayAfterMinutes = 30;

/** The longest a peer's status is shown for without another: a margin over Busy's longest choice, 8 hours. */
constexpr qint64 c_longestShownSecs = 24 * 3600;

/** Presence/AwayAfterMinutes in settings: absent or not a number, default_minutes; else clamped to 0..30. */
int awayAfterMinutesIn( const QSettings& settings, int default_minutes )
{
  bool ok = false;
  const int minutes = settings.value( QLatin1String( c_awayAfterMinutesSettingsKey ) ).toInt( &ok );
  return ok ? std::clamp( minutes, 0, c_longestAwayAfterMinutes ) : default_minutes;
}

} // anonymous namespace

void Core::setOwnPresence( PresenceStatus status, qint64 duration_secs )
{
  if( status != PresenceStatus::Available && status != PresenceStatus::Busy )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to set presence status" << static_cast<int>( status ) << "by hand: only Available and Busy are";
    return;
  }

  m_ownPresenceByHand = status;
  m_ownBusyEndsAtUtc = status == PresenceStatus::Busy && duration_secs > 0 ? m_clockGuard.nowUtc().addSecs( duration_secs ) : QDateTime();
  if( mp_settings )
  {
    if( status == PresenceStatus::Busy )
    {
      mp_settings->setValue( QLatin1String( c_busySettingsKey ), true );
      mp_settings->setValue( QLatin1String( c_busyEndsAtUtcSettingsKey ), m_ownBusyEndsAtUtc.isValid() ? m_ownBusyEndsAtUtc.toString( Qt::ISODate ) : QString() );
    }
    else
    {
      mp_settings->remove( QLatin1String( c_busySettingsKey ) );
      mp_settings->remove( QLatin1String( c_busyEndsAtUtcSettingsKey ) );
    }
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "own presence set by hand:" << static_cast<int>( status )
                     << ( m_ownBusyEndsAtUtc.isValid() ? m_ownBusyEndsAtUtc.toString( Qt::ISODate ) : QStringLiteral( "until changed" ) );
  ownPresenceMaybeChanged( status == PresenceStatus::Busy ); // a Busy whose length changed is told again
}

PresenceStatus Core::ownPresenceStatus() const noexcept
{
  if( m_ownPresenceByHand == PresenceStatus::Busy )
    return PresenceStatus::Busy;
  if( m_inCall )
    return PresenceStatus::InCall;
  return m_ownIdle && m_awayAfterMinutesCached > 0 ? PresenceStatus::Away : PresenceStatus::Available;
}

void Core::setOwnIdle( bool idle )
{
  if( idle == m_ownIdle )
    return;
  m_ownIdle = idle;
  qCDebug( lcCore ) << qPrintable( objectName() ) << ( idle ? "this computer is idle" : "this computer is in use again" );
  ownPresenceMaybeChanged( false );
}

int Core::awayAfterMinutes() const
{
  return mp_settings ? awayAfterMinutesIn( *mp_settings, m_awayAfterMinutesDefault ) : m_awayAfterMinutesCached;
}

void Core::setAwayAfterMinutesDefault( std::optional<int> minutes )
{
  m_awayAfterMinutesDefault = std::clamp( minutes.value_or( c_defaultAwayAfterMinutes ), 0, c_longestAwayAfterMinutes );
  m_awayAfterMinutesCached = mp_settings ? awayAfterMinutes() : m_awayAfterMinutesDefault;
}

void Core::setAwayAfterMinutes( int minutes )
{
  const int clamped = std::clamp( minutes, 0, c_longestAwayAfterMinutes );
  const int before = awayAfterMinutes();
  if( clamped == before && ( !mp_settings || mp_settings->contains( QLatin1String( c_awayAfterMinutesSettingsKey ) ) ) )
    return;
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_awayAfterMinutesSettingsKey ), clamped );
  m_awayAfterMinutesCached = clamped;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "away after" << clamped << "minutes without input" << ( clamped == 0 ? "(never)" : "" );
  if( clamped != before )
    emit awayAfterMinutesChanged();
  ownPresenceMaybeChanged( false );
}

QDateTime Core::ownBusyEndsAtUtc() const
{
  return m_ownPresenceByHand == PresenceStatus::Busy ? m_ownBusyEndsAtUtc : QDateTime();
}

bool Core::isToldOurPresence( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  if( !isStatusSharedWithContacts() || !user.isValid() || user.isLocal() || isUserBlocked( user.privateUuid() ) || user.isE2eKeyChangeUnconfirmed() )
    return false;
  return effectiveRelationship( user_id ) == User::Contact;
}

void Core::untellPresence( VNumber user_id )
{
  if( !m_toldPresenceOtherwise.remove( user_id ) )
    return;
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || isUserBlocked( user.privateUuid() ) )
    return; // a blocked peer hears nothing, this Available included
  const PresenceStatusPayload ended( PresenceStatus::Available, m_ownPresenceSetAtMsecs, 0 );
  sendToReachablePeer( user_id, Message( Message::Type::PresenceStatus, ended.toByteArray() ) );
}

void Core::presenceSharingChanged()
{
  if( !isStatusSharedWithContacts() )
  {
    const QList<VNumber> told = m_toldPresenceOtherwise.values();
    for( const VNumber user_id : told )
      untellPresence( user_id );
    return;
  }
  // Back to contacts: as at a change of ours, to every linked contact.
  QSet<VNumber> linked = m_networkReachableUsers;
  linked.unite( m_bluetoothReachableUsers );
  for( const VNumber user_id : std::as_const( linked ) )
    tellPresenceAtLinkUp( user_id );
}

void Core::tellPresence( VNumber user_id )
{
  const PresenceStatus status = ownPresenceStatus();
  qint64 remaining_secs = 0;
  if( status == PresenceStatus::Busy && m_ownBusyEndsAtUtc.isValid() )
    remaining_secs = std::clamp<qint64>( m_clockGuard.nowUtc().secsTo( m_ownBusyEndsAtUtc ), 1, std::numeric_limits<quint32>::max() );
  const PresenceStatusPayload payload( status, m_ownPresenceSetAtMsecs, static_cast<quint32>( remaining_secs ) );
  sendToReachablePeer( user_id, Message( Message::Type::PresenceStatus, payload.toByteArray() ) );
  if( status == PresenceStatus::Available )
    m_toldPresenceOtherwise.remove( user_id );
  else
    m_toldPresenceOtherwise.insert( user_id );
}

void Core::tellPresenceAtLinkUp( VNumber user_id )
{
  if( m_toldPresenceOtherwise.contains( user_id ) )
    return; // it holds our current status already
  if( ownPresenceStatus() != PresenceStatus::Available && isToldOurPresence( user_id ) )
    tellPresence( user_id );
}

void Core::ownPresenceMaybeChanged( bool force )
{
  const PresenceStatus status = ownPresenceStatus();
  if( status == m_ownPresenceTold && !force )
    return;
  m_ownPresenceTold = status;
  m_ownPresenceSetAtMsecs = m_clockGuard.nowUtc().toMSecsSinceEpoch();
  emit ownPresenceStatusChanged();

  // Every peer on a direct link: a status is never relayed.
  QSet<VNumber> linked = m_networkReachableUsers;
  linked.unite( m_bluetoothReachableUsers );
  for( const VNumber user_id : std::as_const( linked ) )
  {
    if( !isToldOurPresence( user_id ) )
      continue;
    if( status == PresenceStatus::Available && !m_toldPresenceOtherwise.contains( user_id ) )
      continue; // never told otherwise: silence already says Available
    tellPresence( user_id );
  }
}

void Core::restoreOwnPresence( QSettings& settings )
{
  m_awayAfterMinutesCached = awayAfterMinutesIn( settings, m_awayAfterMinutesDefault );
  if( !settings.value( QLatin1String( c_busySettingsKey ), false ).toBool() )
    return;
  const QString ends_at_text = settings.value( QLatin1String( c_busyEndsAtUtcSettingsKey ) ).toString();
  QDateTime ends_at;
  if( !ends_at_text.isEmpty() )
  {
    ends_at = QDateTime::fromString( ends_at_text, Qt::ISODate );
    if( !ends_at.isValid() || ends_at <= m_clockGuard.nowUtc() )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "own Busy ended while BeeBEEP was not running:" << ends_at_text;
      settings.remove( QLatin1String( c_busySettingsKey ) );
      settings.remove( QLatin1String( c_busyEndsAtUtcSettingsKey ) );
      return;
    }
  }
  m_ownPresenceByHand = PresenceStatus::Busy;
  m_ownBusyEndsAtUtc = ends_at;
  m_ownPresenceTold = ownPresenceStatus();
  m_ownPresenceSetAtMsecs = m_clockGuard.nowUtc().toMSecsSinceEpoch();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "own Busy restored:" << ( ends_at.isValid() ? ends_at_text : QStringLiteral( "until changed" ) );
}

void Core::onPluginSessionsChanged()
{
  const QList<PluginSession> sessions = mp_pluginHost->sessions();
  const bool in_call = std::ranges::any_of( sessions, []( const PluginSession& session ) {
    return session.pluginId == QLatin1String( c_callPluginId ) && session.state == PluginSessionState::Active;
  } );
  if( in_call == m_inCall )
    return;
  m_inCall = in_call;
  ownPresenceMaybeChanged( false );
}

void Core::onPresenceStatusReceived( VNumber user_id, const Message& message )
{
  if( m_deliveringRelayedMessage )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a relayed PresenceStatus claimed by user id" << user_id;
    return;
  }
  if( !m_presencePace.admits( user_id, message.data(), m_monotonicClock.elapsed() ) )
    return; // held as the newest: applyDuePresence() applies it at the window's end
  applyPresenceStatus( user_id, message.data() );
}

void Core::applyPresenceStatus( VNumber user_id, const QByteArray& bytes )
{
  bool ok = false;
  const PresenceStatusPayload payload = PresenceStatusPayload::fromByteArray( bytes, &ok );
  if( !ok )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "malformed PresenceStatus from user id" << user_id << "-- dropped";
    return;
  }
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "PresenceStatus from unknown user id" << user_id << "-- dropped";
    return;
  }
  if( user.status() != User::Online || user.isE2eKeyChangeUnconfirmed() )
  {
    // Kept, the newest only, for when it can be shown: the link-up, or the key's confirmation.
    bool newer = true;
    if( const auto waiting = m_presenceWaiting.constFind( user_id ); waiting != m_presenceWaiting.cend() )
    {
      bool kept_ok = false;
      const qint64 kept_set_at = PresenceStatusPayload::fromByteArray( waiting->first, &kept_ok ).setAtMsecs();
      newer = !kept_ok || kept_set_at <= payload.setAtMsecs();
    }
    if( newer )
      m_presenceWaiting.insert( user_id, { bytes, m_monotonicClock.elapsed() } );
    return;
  }

  const PeerPresence before = user.peerPresence();
  if( payload.setAtMsecs() < before.setAtMsecs )
    return; // overtaken: an older one by the sender's own clock

  PeerPresence presence;
  presence.status = payload.shown();
  presence.setAtMsecs = payload.setAtMsecs();
  if( presence.status != PresenceStatus::Available && payload.remainingSecs() > 0 )
    presence.endsAtMsecs = m_monotonicClock.elapsed() + std::min<qint64>( payload.remainingSecs(), c_longestShownSecs ) * 1000;
  if( presence == before )
    return;
  user.setPeerPresence( presence );
  m_userManager.setUser( user );
  emit userUpdated( user_id );
  if( presence.status != before.status )
    emit peerPresenceStatusChanged( user_id );
}

void Core::applyWaitingPresence( VNumber user_id )
{
  const auto waiting = m_presenceWaiting.find( user_id );
  if( waiting == m_presenceWaiting.end() )
    return;
  const auto [ bytes, kept_at_msecs ] = *waiting;
  m_presenceWaiting.erase( waiting );
  const User user = m_userManager.findUser( user_id );
  if( !user.isE2eKeyChangeUnconfirmed() && m_monotonicClock.elapsed() - kept_at_msecs > NetworkDefaults::c_identityWaitMsecs )
    return; // from a link that never came up: stale at this one
  applyPresenceStatus( user_id, bytes ); // kept again if it still cannot be shown
}

void Core::applyDuePresence()
{
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const QList<QPair<VNumber, QByteArray>> due = m_presencePace.takeDue( now_msecs );
  for( const QPair<VNumber, QByteArray>& held : due )
    applyPresenceStatus( held.first, held.second );

  // A peer's status whose time ran out: Available, the sender's time kept so an older one stays older.
  const UserList users = m_userManager.remoteUsers();
  for( const User& remote : users )
  {
    const PeerPresence presence = remote.peerPresence();
    if( presence.status == PresenceStatus::Available || presence.endsAtMsecs == 0 || presence.endsAtMsecs > now_msecs )
      continue;
    User user = remote;
    PeerPresence ended = presence;
    ended.status = PresenceStatus::Available;
    ended.endsAtMsecs = 0;
    user.setPeerPresence( ended );
    m_userManager.setUser( user );
    emit userUpdated( user.id() );
    emit peerPresenceStatusChanged( user.id() );
  }

  // Our own Busy at its end.
  if( m_ownPresenceByHand == PresenceStatus::Busy && m_ownBusyEndsAtUtc.isValid() && m_ownBusyEndsAtUtc <= m_clockGuard.nowUtc() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "own Busy reached its end";
    setOwnPresence( PresenceStatus::Available );
  }
}
