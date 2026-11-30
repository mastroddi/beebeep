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

#include "CoreThread.h"
#include "CoreThreadWait.h"
#include "Log.h"
#include "ThreadHandOff.h"

#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QSemaphore>
#include <QThread>

#include <memory>
#include <utility>

namespace
{

constexpr int c_givingUpCheckMsecs = 100;  ///< waitPatiently()'s interval between two reads of its give_up.
constexpr int c_underWayCheckMsecs = 10;   ///< The interval between two reads of the count of the works under way.

} // anonymous namespace

CoreThread::CoreThread( QObject* parent )
 : QObject( parent )
{
  setObjectName( "CoreThread" );
}

CoreThread::~CoreThread()
{
  if( !mp_thread )
    return;

  if( mp_thread->isRunning() )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "Core's thread is still running -- left behind, never destroyed";
    return; // a running QThread destroyed would abort the process
  }
  delete mp_thread;
}

bool CoreThread::start( std::function<void()> build, int budget_msecs, const QList<QObject*>& adopted )
{
  if( mp_thread )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "start() called twice: refused";
    return false;
  }

  mp_thread = new QThread();
  mp_thread->setObjectName( "Core" );
  mp_context = new QObject();
  mp_context->setObjectName( "CoreThreadContext" );
  mp_context->moveToThread( mp_thread ); // before the thread runs, so the build is the first thing it does
  for( QObject* object : adopted )
    object->moveToThread( mp_thread );

  // Nothing is posted before the thread runs: its event dispatcher is made there, then started() is emitted.
  auto started = std::make_shared<QSemaphore>();
  connect( mp_thread, &QThread::started, mp_thread, [ started ]()
  {
    ThreadHandOff::release( started.get() );
    started->release();
  }, Qt::DirectConnection );
  mp_thread->start();
  while( !started->tryAcquire( 1, budget_msecs ) )
    qCWarning( lcApp ) << qPrintable( objectName() ) << "Core's thread has not started within" << budget_msecs << "ms -- still waiting for it";
  ThreadHandOff::acquire( started.get() );

  return CoreThreadWait::runWithin( *mp_context, counted( std::move( build ) ), budget_msecs, "Core's build" );
}

bool CoreThread::runOn( std::function<void()> work, int budget_msecs, const char* what )
{
  if( !mp_context )
    return false; // not started, or stopped

  return CoreThreadWait::runWithin( *mp_context, counted( std::move( work ) ), budget_msecs, what );
}

std::function<void()> CoreThread::counted( std::function<void()> work )
{
  mp_worksUnderWay->fetch_add( 1 );
  return [ work = std::move( work ), under_way = mp_worksUnderWay ]()
  {
    work();
    under_way->fetch_sub( 1 );
  };
}

bool CoreThread::waitPatiently( int warn_msecs, const char* what, const std::function<bool()>& give_up )
{
  if( !mp_context )
    return false;
  if( QThread::currentThread() == mp_thread )
    return true; // everything posted before runs after this call returns: nothing to wait for here

  // One no-op behind everything posted, its run waited for in short slices: the give_up check between two, a warning at every warn_msecs.
  auto ran = std::make_shared<QSemaphore>();
  QMetaObject::invokeMethod( mp_context, ThreadHandOff::wrap( [ ran ]()
  {
    ThreadHandOff::release( ran.get() );
    ran->release();
  } ), Qt::QueuedConnection );
  QElapsedTimer since_warning;
  since_warning.start();
  bool ran_behind_them = false;
  while( !ran_behind_them || mp_worksUnderWay->load() > 0 )
  {
    if( ran_behind_them )
      QThread::msleep( c_underWayCheckMsecs );
    else
      ran_behind_them = ran->tryAcquire( 1, c_givingUpCheckMsecs );
    if( ran_behind_them && mp_worksUnderWay->load() == 0 )
      break;
    if( give_up && give_up() )
      return false;
    if( since_warning.elapsed() >= warn_msecs )
    {
      qCWarning( lcApp ) << qPrintable( objectName() ) << what << "not done after another" << warn_msecs << "ms -- still waiting for it";
      since_warning.restart();
    }
  }
  ThreadHandOff::acquire( ran.get() );
  return true;
}

bool CoreThread::stop( std::function<void()> teardown, int budget_msecs )
{
  QObject* context = std::exchange( mp_context, nullptr );
  if( !context )
    return mp_thread && !mp_thread->isRunning();

  if( QThread::currentThread() == mp_thread )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "stop() called on Core's own thread: refused, it would wait for itself";
    mp_context = context;
    return false;
  }

  QElapsedTimer elapsed_timer;
  elapsed_timer.start();
  // **Never posted while a work is under way**: an event loop of that work's
  // would run the teardown in the middle of it, and the work would then go
  // on making what nobody ends on this thread.
  while( mp_worksUnderWay->load() > 0 )
  {
    if( elapsed_timer.elapsed() >= budget_msecs )
    {
      qCWarning( lcApp ) << qPrintable( objectName() ) << "Core's thread still has a work under way after" << budget_msecs << "ms -- no teardown";
      context->deleteLater();
      return false;
    }
    QThread::msleep( c_underWayCheckMsecs );
  }
  // One work, in this order: a teardown that runs late still runs before the quit.
  const bool returned = CoreThreadWait::runWithin( *context, [ teardown = std::move( teardown ), context ]()
  {
    teardown();
    context->deleteLater(); // taken when the thread finishes
    QThread::currentThread()->quit();
  }, budget_msecs, "Core's stop" );
  const qint64 left_msecs = qMax<qint64>( 0, budget_msecs - elapsed_timer.elapsed() );
  if( returned && mp_thread->wait( QDeadlineTimer( left_msecs ) ) )
    return true;

  qCWarning( lcApp ) << qPrintable( objectName() ) << "Core's thread did not end within its" << budget_msecs << "ms budget -- left running, it ends after its teardown";
  return false;
}

bool CoreThread::isRunning() const
{
  return mp_thread && mp_thread->isRunning();
}
