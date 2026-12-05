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

#include "GuiStallWatchdog.h"
#include "Log.h"
#include "MainThreadBacktrace.h"
#include "MainThreadStage.h"
#include "NetworkStats.h"
#include "ThreadHandOff.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QThread>

#include <algorithm>

namespace
{

/** What the shared answer holds while the probe has not run. */
constexpr qint64 c_pending = -1;

/**
 * @brief A stall this long has the main thread write its backtrace, once per stall.
 *
 * **Deliberately well past the stall's own threshold**: an ordinary hiccup of a second or two never gets a signal; a
 * main thread still not answering after this is stuck somewhere worth naming.
 */
constexpr qint64 c_backtraceStallMsecs = 5000;

/** @brief How long the check waits for that backtrace: written in a few milliseconds unless the main thread is in an uninterruptible call. */
constexpr int c_backtraceWaitMsecs = 1000;

/** @brief Now on the monotonic clock, in milliseconds: the same clock on every thread, never stepped by a change of the wall clock. */
qint64 monotonicNowMsecs() noexcept
{
  return QDeadlineTimer::current().deadline();
}

} // anonymous namespace

GuiStallWatchdog::GuiStallWatchdog( QObject& watched, NetworkStats& stats, QObject* parent )
 : QObject( parent ),
   m_watched( watched ),
   m_stats( stats ),
   m_checkTimer( this ),
   mp_answeredAtMsecs( std::make_shared<std::atomic<qint64>>( 0 ) )
{
  setObjectName( "GuiStallWatchdog" );
  m_checkTimer.setInterval( m_config.guiStallProbeMsecs );
  connect( &m_checkTimer, &QTimer::timeout, this, &GuiStallWatchdog::onCheck );
}

void GuiStallWatchdog::setConfig( const DiagnosticsConfig& diagnostics_config )
{
  m_config = diagnostics_config;
  m_checkTimer.setInterval( m_config.guiStallProbeMsecs );
}

void GuiStallWatchdog::start()
{
  if( m_checkTimer.isActive() )
    return;

  const qint64 now_msecs = monotonicNowMsecs();
  if( mp_answeredAtMsecs->load( std::memory_order_acquire ) == c_pending )
    m_postedAtMsecs = now_msecs; // the probe from before the pause is still on its way: timed from now
  else
    postProbe( now_msecs );
  m_checkTimer.start();
  qCDebug( lcApp ) << qPrintable( objectName() ) << "watching the main thread: a probe every" << m_config.guiStallProbeMsecs
                   << "ms, a stall past" << m_config.guiStallWarnMsecs << "ms";
}

void GuiStallWatchdog::stop()
{
  if( !m_checkTimer.isActive() )
    return;

  m_checkTimer.stop();
  if( m_inStall )
  {
    m_inStall = false;
    m_backtraceAsked = false;
    m_stats.noteGuiStallOngoing( 0 );
    qCDebug( lcApp ) << qPrintable( objectName() ) << "paused during a stall of" << monotonicNowMsecs() - m_postedAtMsecs << "ms -- not counted";
  }
  else
    qCDebug( lcApp ) << qPrintable( objectName() ) << "paused";
}

void GuiStallWatchdog::onCheck()
{
  const qint64 now_msecs = monotonicNowMsecs();
  const qint64 answered_at_msecs = mp_answeredAtMsecs->load( std::memory_order_acquire );
  if( answered_at_msecs == c_pending )
  {
    const qint64 overdue_msecs = now_msecs - m_postedAtMsecs;
    if( overdue_msecs <= m_config.guiStallWarnMsecs )
      return;

    m_stats.noteGuiStallOngoing( overdue_msecs );
    if( !m_inStall )
    {
      m_inStall = true;
      mp_stallStage = MainThreadStage::currentForLog();
      qCWarning( lcApp ) << qPrintable( objectName() ) << "the main thread has not answered for" << overdue_msecs << "ms -- a stall, in" << mp_stallStage;
    }
    if( !m_backtraceAsked && overdue_msecs > c_backtraceStallMsecs && watchesTheMainThread() && MainThreadBacktrace::isInstalled() )
    {
      m_backtraceAsked = true;
      const bool traced = MainThreadBacktrace::writeNow( c_backtraceWaitMsecs );
      qCWarning( lcApp ) << qPrintable( objectName() ) << "the main thread still has not answered after" << overdue_msecs << "ms, in"
                         << MainThreadStage::currentForLog() << ( traced ? "-- its backtrace just above" : "-- its backtrace could not be written" );
    }
    return;
  }

  // Never below 0: start() may have timed the probe again just as it ran.
  const qint64 duration_msecs = std::max<qint64>( 0, answered_at_msecs - m_postedAtMsecs );
  if( m_inStall || duration_msecs > m_config.guiStallWarnMsecs )
  {
    m_inStall = false;
    m_stats.noteGuiStallEnded( duration_msecs );
    qCWarning( lcApp ) << qPrintable( objectName() ) << "the main thread answered again after a stall of" << duration_msecs << "ms, in"
                       << ( mp_stallStage != nullptr ? mp_stallStage : MainThreadStage::currentForLog() );
    mp_stallStage = nullptr;
    m_backtraceAsked = false;
    emit stallEnded( duration_msecs );
  }
  postProbe( now_msecs );
}

bool GuiStallWatchdog::watchesTheMainThread() const
{
  const QCoreApplication* application = QCoreApplication::instance();
  return application != nullptr && m_watched.thread() == application->thread();
}

void GuiStallWatchdog::postProbe( qint64 now_msecs )
{
  m_postedAtMsecs = now_msecs;
  mp_answeredAtMsecs->store( c_pending, std::memory_order_release );
  std::shared_ptr<std::atomic<qint64>> answered_at_msecs = mp_answeredAtMsecs;
  QMetaObject::invokeMethod( &m_watched, ThreadHandOff::wrap( [ answered_at_msecs ]()
  {
    answered_at_msecs->store( monotonicNowMsecs(), std::memory_order_release );
  } ), Qt::QueuedConnection );
}
