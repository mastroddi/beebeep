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

#include "CoreThreadWait.h"
#include "Log.h"
#include "ThreadHandOff.h"

#include <QElapsedTimer>
#include <QMetaObject>
#include <QSemaphore>
#include <QThread>

#include <atomic>
#include <memory>

bool CoreThreadWait::runWithin( QObject& target, std::function<void()> work, int budget_msecs, const char* what )
{
  return runUntilDoneWithin( target, [ work = std::move( work ) ]( const std::function<void()>& done )
  {
    work();
    done();
  }, budget_msecs, what );
}

bool CoreThreadWait::runUntilDoneWithin( QObject& target, std::function<void( std::function<void()> done )> work, int budget_msecs, const char* what )
{
  QElapsedTimer elapsed_timer;
  elapsed_timer.start();

  // Shared with the work: a late run finds both alive, whoever went first.
  auto semaphore = std::make_shared<QSemaphore>();
  auto counted = std::make_shared<std::atomic_flag>();
  std::function<void()> done = [ semaphore, counted ]()
  {
    if( counted->test_and_set() )
      return;
    ThreadHandOff::release( semaphore.get() ); // the work's effects, for the waiter that wakes
    semaphore->release();
  };

  if( target.thread() == QThread::currentThread() )
    work( done );
  else
    QMetaObject::invokeMethod( &target, ThreadHandOff::wrap( [ work = std::move( work ), done ]() { work( done ); } ), Qt::QueuedConnection );

  const int left_msecs = qMax( 0, budget_msecs - static_cast<int>( elapsed_timer.elapsed() ) );
  if( semaphore->tryAcquire( 1, left_msecs ) )
  {
    ThreadHandOff::acquire( semaphore.get() );
    return true;
  }
  // The budget is spent: from here on a `done` counts for nothing -- unless
  // it came just now, between the timeout and this line.
  if( counted->test_and_set() )
    return true;
  qCWarning( lcApp ) << "CoreThreadWait:" << what << "not done within its" << budget_msecs << "ms budget -- going on without it";
  return false;
}
