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

#include "MutterInputIdleProbe.h"

#include "Log.h"

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

#include <algorithm>

namespace
{
const QString c_service = QStringLiteral( "org.gnome.Mutter.IdleMonitor" );
const QString c_path = QStringLiteral( "/org/gnome/Mutter/IdleMonitor/Core" );
const QString c_interface = QStringLiteral( "org.gnome.Mutter.IdleMonitor" );
/** How long an answer from Mutter may take before it counts as none: it answers in a millisecond. */
constexpr int c_callTimeoutMsecs = 2000;
const QString c_serviceUnknown = QStringLiteral( "org.freedesktop.DBus.Error.ServiceUnknown" );
}

MutterInputIdleProbe::MutterInputIdleProbe( const QDBusConnection& session_bus, QObject* parent )
 : InputIdleProbe( parent ), m_bus( session_bus )
{
  setObjectName( QStringLiteral( "MutterInputIdleProbe" ) );
  if( !m_bus.connect( c_service, c_path, c_interface, QStringLiteral( "WatchFired" ), this, SLOT( onWatchFired( uint ) ) ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot hear Mutter's IdleMonitor -- Away only from the lock";
}

MutterInputIdleProbe::~MutterInputIdleProbe()
{
  // Sent, never waited for: Mutter drops a watch of a client gone from the bus anyway.
  removeWatch( m_inputWatchId );
  removeWatch( m_idleWatchId );
}

bool MutterInputIdleProbe::isIdle() const
{
  return m_idle;
}

bool MutterInputIdleProbe::isWatchingForInput() const noexcept
{
  return m_inputWatchId != 0;
}

void MutterInputIdleProbe::watch( qint64 idle_after_msecs )
{
  m_idleAfterMsecs = std::max<qint64>( idle_after_msecs, 0 );
  const quint64 generation = ++m_waitGeneration;
  removeWatch( m_idleWatchId );
  becomeInUse( m_idleAfterMsecs == 0 ? "no wait" : "a new wait" );
  if( m_idleAfterMsecs == 0 )
    return;

  // From the last input Mutter knows: already past the new wait is idle at its answer.
  call( QStringLiteral( "GetIdletime" ), {}, [ this, generation ]( const QVariant& idle_time ) {
    if( generation == m_waitGeneration && idle_time.isValid() && static_cast<qint64>( idle_time.toULongLong() ) >= m_idleAfterMsecs )
      becomeIdle( "no input" );
  } );
  call( QStringLiteral( "AddIdleWatch" ), { QVariant::fromValue( static_cast<qulonglong>( m_idleAfterMsecs ) ) },
        [ this, generation ]( const QVariant& answer ) {
    if( !answer.isValid() )
      return;
    uint watch_id = answer.toUInt();
    if( generation != m_waitGeneration )
    {
      removeWatch( watch_id ); // the wait changed meanwhile
      return;
    }
    m_idleWatchId = watch_id;
    if( takeFiredEarly( watch_id ) )
      becomeIdle( "no input" );
  } );
}

void MutterInputIdleProbe::noteInput()
{
  // The person made BeeBEEP active: an input Mutter saw too, so its idle watch counts again from it.
  becomeInUse( "BeeBEEP made active" );
}

void MutterInputIdleProbe::onWatchFired( uint watch_id )
{
  if( watch_id == 0 )
    return;
  if( watch_id == m_idleWatchId )
  {
    becomeIdle( "no input" );
  }
  else if( watch_id == m_inputWatchId )
  {
    m_inputWatchId = 0; // Mutter's user-active watch fires once and is gone
    becomeInUse( "an input" );
  }
  else if( m_callsInFlight > 0 )
  {
    m_firedEarly.insert( watch_id ); // its answer is on the way
  }
}

void MutterInputIdleProbe::call( const QString& method, const QVariantList& arguments, std::function<void( const QVariant& )> on_answer )
{
  QDBusMessage message = QDBusMessage::createMethodCall( c_service, c_path, c_interface, method );
  message.setArguments( arguments );
  ++m_callsInFlight;
  auto* watcher = new QDBusPendingCallWatcher( m_bus.asyncCall( message, c_callTimeoutMsecs ), this );
  connect( watcher, &QDBusPendingCallWatcher::finished, this, [ this, method, on_answer = std::move( on_answer ) ]( QDBusPendingCallWatcher* finished ) {
    finished->deleteLater();
    const QDBusMessage reply = finished->reply();
    QVariant answer;
    if( reply.type() == QDBusMessage::ReplyMessage )
      answer = reply.arguments().isEmpty() ? QVariant( true ) : reply.arguments().constFirst();
    else if( !m_isCallFailureSaid )
    {
      m_isCallFailureSaid = true;
      if( reply.errorName() == c_serviceUnknown )
        qCInfo( lcUi ) << qPrintable( objectName() ) << "no Mutter IdleMonitor on the session bus (not GNOME) -- Away only while the screen is locked";
      else
        qCWarning( lcUi ) << qPrintable( objectName() ) << "Mutter's IdleMonitor did not answer" << method << "--" << reply.errorName() << reply.errorMessage();
    }
    if( on_answer )
      on_answer( answer );
    if( --m_callsInFlight == 0 )
      m_firedEarly.clear();
  } );
}

void MutterInputIdleProbe::watchForInput()
{
  if( m_inputWatchId != 0 || m_isInputWatchAsked )
    return;
  m_isInputWatchAsked = true;
  call( QStringLiteral( "AddUserActiveWatch" ), {}, [ this ]( const QVariant& answer ) {
    m_isInputWatchAsked = false;
    if( !answer.isValid() )
      return;
    uint watch_id = answer.toUInt();
    if( !m_idle )
    {
      removeWatch( watch_id ); // back in use before Mutter answered
      return;
    }
    m_inputWatchId = watch_id;
    if( takeFiredEarly( watch_id ) )
    {
      m_inputWatchId = 0;
      becomeInUse( "an input" );
    }
  } );
}

void MutterInputIdleProbe::removeWatch( uint& watch_id )
{
  if( watch_id == 0 )
    return;
  call( QStringLiteral( "RemoveWatch" ), { QVariant::fromValue( watch_id ) }, {} );
  watch_id = 0;
}

bool MutterInputIdleProbe::takeFiredEarly( uint watch_id )
{
  return m_firedEarly.remove( watch_id );
}

void MutterInputIdleProbe::becomeIdle( const char* why )
{
  if( m_idleAfterMsecs == 0 )
    return;
  if( !m_idle )
  {
    m_idle = true;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "idle:" << why;
    emit idleChanged();
  }
  watchForInput();
}

void MutterInputIdleProbe::becomeInUse( const char* why )
{
  removeWatch( m_inputWatchId );
  if( !m_idle )
    return;
  m_idle = false;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "in use:" << why;
  emit idleChanged();
}
