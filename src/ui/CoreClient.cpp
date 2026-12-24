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

#include "CoreClient.h"

#include "Core.h"
#include "CoreThreadWait.h"
#include "DiagnosticsConfig.h"
#include "Log.h"
#include "MainThreadStage.h"
#include "ThreadHandOff.h"

#include <QThread>

#include <utility>

#include <cstdlib>

namespace
{

/** The jitter mode's longest wait before a publication is applied. */
constexpr int c_jitterMaxDelayMsecs = 10;

} // anonymous namespace

CoreClient::CoreClient( Core& core, CorePublisher& publisher, QObject* parent )
 : QObject( parent ),
   m_core( core ),
   m_publisher( publisher ),
   mp_postsInFlight( std::make_shared<std::atomic<int>>( 0 ) ),
   m_jitterTimer( this )
{
  setObjectName( "CoreClient" );
  m_jitterTimer.setSingleShot( true );
  connect( &m_jitterTimer, &QTimer::timeout, this, &CoreClient::applyDelayed );
#if !defined( QT_NO_DEBUG )
  // The same switch as the publisher's: a whole test run under the jitter mode.
  bool seed_ok = false;
  const quint32 seed = qEnvironmentVariable( "BEEBEEP_CORE_JITTER" ).toUInt( &seed_ok );
  if( seed_ok )
    (void)setJitter( seed + 1 ); // not the publisher's own sequence of numbers
#endif

  const auto attach = [ this ]()
  {
    std::shared_ptr<const CoreState> state = m_publisher.attach( this, [ this ]( const CorePublication& publication ) { receive( publication ); } );
    {
      const QMutexLocker lock( &m_stateMutex );
      mp_state = std::move( state );
    }
    relayUsers();
    relayApp();
    relayChats();
    relayPlugins();
    relayTransfers();
    relayNetwork();
    relayArchive();
  };
  if( m_publisher.thread() == QThread::currentThread() )
    attach();
  else if( !CoreThreadWait::runWithin( m_publisher, attach, DiagnosticsConfig().coreStartupBudgetMsecs, "the interface's attach" ) )
  {
    qCCritical( lcUi ) << qPrintable( objectName() ) << "Core did not take the interface's attach -- ending the process";
    std::_Exit( EXIT_FAILURE );
  }
}

CoreClient::~CoreClient()
{
  // On the publisher's thread: its relays and its client list are its own. Copies only, for a late run.
  CorePublisher* publisher = &m_publisher;
  const auto detach = [ publisher, relays = m_relays ]()
  {
    for( const QMetaObject::Connection& relay : relays )
      QObject::disconnect( relay );
    publisher->detach();
  };
  if( m_publisher.thread() == QThread::currentThread() )
    detach();
  else
    (void)CoreThreadWait::runWithin( m_publisher, detach, DiagnosticsConfig().coreShutdownBudgetMsecs, "the interface's detach" );
}

void CoreClient::post( std::function<void( Core& )> mutation )
{
  postToCore( std::move( mutation ) );
}

std::shared_ptr<const CoreState> CoreClient::sharedState() const
{
  const QMutexLocker lock( &m_stateMutex );
  return mp_state;
}

bool CoreClient::isSettled() const
{
  // The posts first: a piece of work collects its effect before it counts itself done.
  return mp_postsInFlight->load( std::memory_order_acquire ) == 0 && m_publisher.isIdle()
         && m_appliedSequence == m_publisher.publishedSequence() && m_delayed.isEmpty();
}

bool CoreClient::setJitter( std::optional<quint32> seed )
{
#if !defined( QT_NO_DEBUG )
  if( seed )
    m_jitter.emplace( *seed );
  else
  {
    m_jitter.reset();
    while( !m_delayed.isEmpty() )
      applyDelayed();
  }
  return true;
#else
  Q_UNUSED( seed )
  return false;
#endif
}

void CoreClient::postToCore( std::function<void( Core& )> work )
{
  mp_postsInFlight->fetch_add( 1, std::memory_order_acq_rel );
  QMetaObject::invokeMethod( &m_core, ThreadHandOff::wrap( [ core = &m_core, work = std::move( work ), posts_in_flight = mp_postsInFlight ]()
  {
    work( *core );
    posts_in_flight->fetch_sub( 1, std::memory_order_acq_rel );
  } ), Qt::QueuedConnection );
}

void CoreClient::receive( const CorePublication& publication )
{
  if( !m_jitter )
  {
    apply( publication );
    return;
  }

  m_delayed.append( publication );
  if( !m_jitterTimer.isActive() )
    m_jitterTimer.start( static_cast<int>( m_jitter->bounded( c_jitterMaxDelayMsecs + 1 ) ) );
}

void CoreClient::apply( const CorePublication& publication )
{
  // Every model and screen answers here, on the main thread: a stall in it names which of the three it stood in.
  const MainThreadStage stage( "applying Core's state" );
  std::shared_ptr<const CoreState> previous;
  {
    const QMutexLocker lock( &m_stateMutex );
    previous = std::exchange( mp_state, publication.state );
  }
  m_appliedSequence = publication.sequence;
  emit stateReplaced();
  if( publication.picture )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "a picture after a hold:" << publication.replays.size() << "kept replay(s)";
    const MainThreadStage picture_stage( "catching up with a picture after a hold" );
    emit pictureApplied( *previous );
  }
  const MainThreadStage replay_stage( "replaying Core's changes" ); // a user updated, a message, a transfer's progress
  for( const std::function<void()>& replay : publication.replays )
    replay();
  m_publisher.acknowledge( publication.sequence ); // taken: Core may post again, and sends its picture if it was holding
}

void CoreClient::applyDelayed()
{
  if( m_delayed.isEmpty() )
    return;

  apply( m_delayed.takeFirst() );
  if( !m_delayed.isEmpty() && m_jitter )
    m_jitterTimer.start( static_cast<int>( m_jitter->bounded( c_jitterMaxDelayMsecs + 1 ) ) );
}
