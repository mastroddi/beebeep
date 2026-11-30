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

#include "CorePublisher.h"
#include "Core.h"
#include "Log.h"
#include "ThreadHandOff.h"

#include <QAbstractEventDispatcher>

#include <algorithm>

namespace
{

/** The jitter mode's longest wait before a turn is published. */
constexpr int c_jitterMaxDelayMsecs = 20;

} // anonymous namespace

CorePublisher::CorePublisher( Core& core, QObject* parent )
 : QObject( parent ),
   m_core( core ),
   m_config( core.diagnosticsConfig() ),
   m_maxDelayTimer( this ),
   mp_state( std::make_shared<const CoreState>() ),
   m_jitterTimer( this )
{
  setObjectName( "CorePublisher" );
  m_clock.start();
  m_maxDelayTimer.setSingleShot( true );
  m_maxDelayTimer.setInterval( m_config.uiPublishMaxDelayMsecs );
  connect( &m_maxDelayTimer, &QTimer::timeout, this, &CorePublisher::publish );
  m_jitterTimer.setSingleShot( true );
  connect( &m_jitterTimer, &QTimer::timeout, this, &CorePublisher::publish );
  connect( &m_core, &Core::diagnosticsConfigChanged, this, &CorePublisher::setConfig );
  trackUsers();
  trackChats();
  trackPlugins();
  trackNetwork();

  if( QAbstractEventDispatcher* dispatcher = QAbstractEventDispatcher::instance( thread() ) )
    connect( dispatcher, &QAbstractEventDispatcher::aboutToBlock, this, &CorePublisher::onAboutToBlock );
  else
    qCWarning( lcCore ) << qPrintable( objectName() ) << "built on a thread with no event dispatcher: turns end only after" << m_config.uiPublishMaxDelayMsecs << "ms";

#if !defined( QT_NO_DEBUG )
  // A whole test run under the jitter mode, without touching a test.
  bool seed_ok = false;
  const quint32 seed = qEnvironmentVariable( "BEEBEEP_CORE_JITTER" ).toUInt( &seed_ok );
  if( seed_ok )
    (void)setJitter( seed );
  // And every part rebuild checked: on with the jitter mode, whose turns are where a missed signal shows.
  if( seed_ok || qEnvironmentVariableIntValue( "BEEBEEP_CORE_VERIFY" ) != 0 )
    (void)setVerify( true );
#endif
}

std::shared_ptr<const CoreState> CorePublisher::attach( QObject* context, Receiver receive )
{
  mp_receiverContext = context;
  m_receive = std::move( receive );
  m_replays.clear();
  m_replayKinds.clear();
  m_inFlight.clear();
  m_holding = false;
  m_held.clear();
  m_acknowledged.store( m_sequence, std::memory_order_release ); // nothing in flight to this client yet
  m_pictureOwed.store( false, std::memory_order_release );
  clearDirty();
  readPluginStates(); // what notified before the attach, in the first copy

  auto full = std::make_shared<CoreState>();
  for( int domain = 0; domain < static_cast<int>( Domain::NumDomains ); ++domain )
    rebuild( *full, static_cast<Domain>( domain ), true );
  mp_state = full;
  m_idle.store( true, std::memory_order_release );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "publishing to" << qPrintable( context ? context->objectName() : QString() )
                    << ( m_jitter ? "-- in the jitter mode" : "" );
  return mp_state;
}

void CorePublisher::detach()
{
  mp_receiverContext.clear();
  m_receive = Receiver();
  m_replays.clear();
  m_replayKinds.clear();
  m_inFlight.clear();
  m_holding = false;
  m_held.clear();
  m_pictureOwed.store( false, std::memory_order_release );
  clearDirty();
  m_maxDelayTimer.stop();
  m_jitterTimer.stop();
  m_idle.store( true, std::memory_order_release );
}

void CorePublisher::appendAnswer( std::function<void()> answer )
{
  append( std::move( answer ) );
}

void CorePublisher::markDirty( Domain domain )
{
  if( !m_receive )
    return;

  m_whole[ static_cast<std::size_t>( domain ) ] = true;
  noteDirty( domain );
}

void CorePublisher::noteDirty( Domain domain )
{
  if( !m_receive )
    return;

  m_dirty[ static_cast<std::size_t>( domain ) ] = true;
  m_idle.store( false, std::memory_order_release );
  armTurnEnd();
}

void CorePublisher::clearDirty()
{
  m_dirty.fill( false );
  m_whole.fill( false );
  m_changedUserIds.clear();
  m_usersTold = false;
}

void CorePublisher::setConfig( const DiagnosticsConfig& diagnostics_config )
{
  m_config = diagnostics_config;
  m_maxDelayTimer.setInterval( m_config.uiPublishMaxDelayMsecs );
}

bool CorePublisher::setJitter( std::optional<quint32> seed )
{
#if !defined( QT_NO_DEBUG )
  if( seed )
    m_jitter.emplace( *seed );
  else
    m_jitter.reset();
  return true;
#else
  Q_UNUSED( seed )
  return false;
#endif
}

bool CorePublisher::setVerify( bool on )
{
#if !defined( QT_NO_DEBUG )
  m_verify = on;
  return true;
#else
  Q_UNUSED( on )
  return false;
#endif
}

void CorePublisher::append( std::function<void()> replay, Replay kind )
{
  if( !m_receive )
    return; // nobody to replay it to

  m_replays.append( std::move( replay ) );
  m_replayKinds.append( kind );
  m_idle.store( false, std::memory_order_release );
  armTurnEnd();
}

void CorePublisher::armTurnEnd()
{
  if( m_jitter )
  {
    if( !m_jitterTimer.isActive() )
      m_jitterTimer.start( static_cast<int>( m_jitter->bounded( c_jitterMaxDelayMsecs + 1 ) ) );
    return;
  }

  if( !m_maxDelayTimer.isActive() )
    m_maxDelayTimer.start();
}

void CorePublisher::onAboutToBlock()
{
  // Called whenever the thread runs out of events: the common case is cheap.
  if( m_idle.load( std::memory_order_relaxed ) || m_jitter )
    return;

  publish();
}

void CorePublisher::publish()
{
  m_maxDelayTimer.stop();
  m_jitterTimer.stop();
  readPluginStates();
  const bool any_dirty = std::find( m_dirty.cbegin(), m_dirty.cend(), true ) != m_dirty.cend();
  if( !m_receive || ( m_replays.isEmpty() && !any_dirty ) )
  {
    m_idle.store( !m_holding, std::memory_order_release ); // a hold is never idle: its picture is still to go
    return;
  }

  // Every publication carries a new App domain: its values are cheap copies, and some move without a signal.
  m_dirty[ static_cast<std::size_t>( Domain::App ) ] = true;
  auto next = std::make_shared<CoreState>( *mp_state ); // the domains no signal touched, shared
  for( int domain = 0; domain < static_cast<int>( Domain::NumDomains ); ++domain )
  {
    if( m_dirty[ static_cast<std::size_t>( domain ) ] )
      rebuild( *next, static_cast<Domain>( domain ), m_whole[ static_cast<std::size_t>( domain ) ] );
  }
  if( m_verify && !m_dirty[ static_cast<std::size_t>( Domain::Chats ) ] )
    verifyChats( *next );
  if( m_verify && !m_dirty[ static_cast<std::size_t>( Domain::Plugins ) ] )
    verifyPlugins( *next );
  if( m_verify && !m_dirty[ static_cast<std::size_t>( Domain::Network ) ] )
    verifyNetwork( *next );
  mp_state = next;
  clearDirty();

  QList<std::function<void()>> replays;
  replays.swap( m_replays );
  QList<Replay> kinds;
  kinds.swap( m_replayKinds );
  if( m_holding || clientIsSilent() )
  {
    hold( std::move( replays ), kinds );
    return;
  }
  if( m_jitter && replays.size() > 1 && m_jitter->bounded( 2 ) == 1 )
  {
    // Both halves carry the turn's final state: the second half's signals simply arrive one publication later.
    const qsizetype split_at = 1 + static_cast<qsizetype>( m_jitter->bounded( static_cast<quint32>( replays.size() - 1 ) ) );
    post( CorePublication{ ++m_sequence, mp_state, replays.mid( 0, split_at ) } );
    post( CorePublication{ ++m_sequence, mp_state, replays.mid( split_at ) } );
  }
  else
    post( CorePublication{ ++m_sequence, mp_state, std::move( replays ) } );

  // After the sequence: a reader that sees idle also sees the publication it must wait for.
  m_idle.store( true, std::memory_order_release );
}

bool CorePublisher::clientIsSilent()
{
  const quint64 acknowledged = m_acknowledged.load();
  while( !m_inFlight.empty() && m_inFlight.front().first <= acknowledged )
    m_inFlight.pop_front();
  if( m_inFlight.empty() || m_clock.elapsed() - m_inFlight.front().second < m_config.uiSilenceMsecs )
    return false;

  // Silent: a picture is owed from now. An acknowledgement of everything
  // that came meanwhile found nothing owed, so it ends the silence here;
  // one that comes after this store posts the picture itself.
  m_pictureOwed.store( true );
  if( m_acknowledged.load() >= m_inFlight.back().first && m_pictureOwed.exchange( false ) )
  {
    m_inFlight.clear();
    return false;
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "the interface has taken no post for" << m_clock.elapsed() - m_inFlight.front().second
                    << "ms -- holding the turns until it does, then one picture";
  return true;
}

void CorePublisher::hold( QList<std::function<void()>> replays, QList<Replay> kinds )
{
  m_holding = true;
  for( qsizetype i = 0; i < replays.size(); ++i )
  {
    if( kinds.at( i ) == Replay::Kept )
      m_held.append( std::move( replays[ i ] ) );
  }
  m_idle.store( false, std::memory_order_release ); // held, not published: a test waiting on idle waits for the picture
}

void CorePublisher::acknowledge( quint64 sequence ) noexcept
{
  quint64 seen = m_acknowledged.load();
  while( seen < sequence && !m_acknowledged.compare_exchange_weak( seen, sequence ) ) {}
  if( m_pictureOwed.exchange( false ) )
    QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this ]() { publishPicture(); } ), Qt::QueuedConnection );
}

void CorePublisher::publishPicture()
{
  if( !m_holding )
    return; // detached meanwhile, or attached anew
  m_holding = false;
  m_inFlight.clear(); // the client has taken everything it was sent
  QList<std::function<void()>> held;
  held.swap( m_held );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "the interface takes posts again -- one picture," << held.size() << "replay(s) kept";
  post( CorePublication{ ++m_sequence, mp_state, std::move( held ), true } );
  const bool any_dirty = std::find( m_dirty.cbegin(), m_dirty.cend(), true ) != m_dirty.cend();
  if( m_replays.isEmpty() && !any_dirty )
    m_idle.store( true, std::memory_order_release );
  else
    armTurnEnd(); // a turn under way at the return: its own publication follows
}

void CorePublisher::post( CorePublication publication )
{
  m_publishedSequence.store( publication.sequence, std::memory_order_release );
  if( !mp_receiverContext )
    return;
  m_inFlight.emplace_back( publication.sequence, m_clock.elapsed() );

  QMetaObject::invokeMethod( mp_receiverContext.data(), ThreadHandOff::wrap( [ receive = m_receive, publication = std::move( publication ) ]()
  {
    receive( publication );
  } ), Qt::QueuedConnection );
}

void CorePublisher::rebuild( CoreState& state, Domain domain, bool whole ) const
{
  switch( domain )
  {
  case Domain::Users:
    rebuildUsers( state, whole );
    break;
  case Domain::App:
    rebuildApp( state );
    break;
  case Domain::Settings:
    rebuildSettings( state );
    break;
  case Domain::Chats:
    rebuildChats( state );
    break;
  case Domain::Plugins:
    rebuildPlugins( state );
    break;
  case Domain::Network:
    rebuildNetwork( state );
    break;
  case Domain::NumDomains:
    break;
  }
}
