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

#include "ShutdownSignalHandler.h"
#include "Log.h"
#include "MainThreadBacktrace.h"
#include "MainThreadStage.h"

#include <QSocketNotifier>

#include <atomic>

#if defined( Q_OS_UNIX )
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <sys/socket.h>
#include <unistd.h>
#elif defined( Q_OS_WIN )
#include "SystemEventWindow.h"

#include <QMetaObject>
#include <qt_windows.h>

#include <mutex>
#endif

namespace
{

// Set by the OS-level handler itself, on whichever thread the signal lands:
// what signalArrived() reads while the event loop cannot run. Lock-free, so
// a store is async-signal-safe.
std::atomic<bool> g_signalArrived{ false };
static_assert( std::atomic<bool>::is_always_lock_free );

} // anonymous namespace

#if defined( Q_OS_UNIX )
namespace
{

// File-scope, not a member: a POSIX signal handler is a plain C function
// pointer with no way to capture `this`, and signal disposition is
// process-wide OS state regardless -- see ShutdownSignalHandler's own class
// comment for why this is an intentional exception to the no-singleton rule.
int s_signalPipe[2] = { -1, -1 };
int s_watchPipe[2] = { -1, -1 }; ///< The watchdog's own: it hears each signal even while the main thread is blocked

/** @brief How long the main thread has to take a signal's request before the watchdog ends the process. */
constexpr int c_quitTakeWaitMsecs = 10000;

/** @brief How long the watchdog waits for the blocked main thread's backtrace before it ends the process anyway. */
constexpr int c_backtraceWaitMsecs = 1000;

/** @brief What the signal handler writes to the watchdog's pipe; the destructor writes c_watchStop. */
constexpr char c_watchSignal = 1;
constexpr char c_watchStop = 0;

extern "C" void handlePosixSignal( int )
{
  // A signal handler leaves errno as it found it: the code it interrupted
  // may be about to read it.
  const int saved_errno = errno;
  g_signalArrived.store( true );
  const char one_byte = 1;
  // write() is one of the few functions POSIX guarantees is safe to call
  // from inside a signal handler; Qt, malloc, and iostream are not.
  // **Deliberately unchecked**: one byte is written whole or not at all, and
  // a handler can do nothing about a failure -- a full socket buffer already
  // holds a quit request, a closed one means the handler is being torn down.
  const ssize_t written = ::write( s_signalPipe[0], &one_byte, sizeof( one_byte ) );
  Q_UNUSED( written )
  if( s_watchPipe[0] != -1 )
  {
    const ssize_t watch_written = ::write( s_watchPipe[0], &c_watchSignal, sizeof( c_watchSignal ) );
    Q_UNUSED( watch_written )
  }
  errno = saved_errno;
}

} // anonymous namespace
#elif defined( Q_OS_WIN )
namespace
{

// Windows ends the process about 5 s after a CTRL_CLOSE_EVENT; the handler
// waits a little less for the teardown, so it always returns first.
constexpr DWORD c_consoleCloseWaitMsecs = 4500;

// File-scope for the same reason as the POSIX signal pipe: the console
// control handler is a plain C function pointer, run on a thread the system
// creates, and the registration is process-wide. The mutex keeps the handler
// from queueing to an instance being destroyed.
std::mutex g_handlerMutex;
ShutdownSignalHandler* gp_handler = nullptr;
std::atomic<DWORD> g_lastConsoleControlType { 0 };
// Manual-reset, set when the instance is destroyed; created once and never
// closed, so a handler still waiting on it can never see a dead handle.
HANDLE gp_teardownDoneEvent = nullptr;

const char* consoleControlName( DWORD control_type )
{
  switch( control_type )
  {
  case CTRL_C_EVENT:
    return "Ctrl+C";
  case CTRL_BREAK_EVENT:
    return "Ctrl+Break";
  case CTRL_CLOSE_EVENT:
    return "the console window closing";
  default:
    return "a console control event";
  }
}

BOOL WINAPI handleConsoleControl( DWORD control_type )
{
  if( control_type != CTRL_C_EVENT && control_type != CTRL_BREAK_EVENT && control_type != CTRL_CLOSE_EVENT )
    return FALSE; // the next handler (ultimately the default one) decides

  {
    std::lock_guard<std::mutex> lock( g_handlerMutex );
    if( !gp_handler )
      return FALSE;

    g_lastConsoleControlType = control_type;
    g_signalArrived.store( true );
    // postEvent() underneath is thread-safe; nothing else of Qt is touched here.
    QMetaObject::invokeMethod( gp_handler, "onConsoleControlEvent", Qt::QueuedConnection );
  }

  if( control_type == CTRL_CLOSE_EVENT )
    ::WaitForSingleObject( gp_teardownDoneEvent, c_consoleCloseWaitMsecs );

  return TRUE;
}

} // anonymous namespace
#endif

ShutdownSignalHandler::ShutdownSignalHandler( SystemEventWindow* p_system_event_window, QObject* parent )
  : QObject( parent )
{
  setObjectName( "ShutdownSignalHandler" );
  g_signalArrived.store( false ); // a handler before this one may have seen one

#if defined( Q_OS_UNIX )
  Q_UNUSED( p_system_event_window )
  Q_ASSERT_X( s_signalPipe[0] == -1, "ShutdownSignalHandler",
              "at most one instance may exist at a time (see class comment)" );

  if( ::socketpair( AF_UNIX, SOCK_STREAM, 0, s_signalPipe ) != 0 )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to create its signal pipe:" << strerror( errno );
    return;
  }

  mp_notifier = new QSocketNotifier( s_signalPipe[1], QSocketNotifier::Read, this );
  connect( mp_notifier, &QSocketNotifier::activated, this, &ShutdownSignalHandler::onSignalPipeReadyRead );

  m_quitTakeWaitMsecs.store( c_quitTakeWaitMsecs );
  if( ::socketpair( AF_UNIX, SOCK_STREAM, 0, s_watchPipe ) == 0 )
    m_watchdog = std::thread( [ this ]() { watchQuitTaken(); } );
  else
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to create its watchdog's pipe:" << strerror( errno ) << "-- a blocked main thread keeps a signal waiting";

  struct sigaction action;
  memset( &action, 0, sizeof( action ) );
  action.sa_handler = &handlePosixSignal;
  sigemptyset( &action.sa_mask );
  action.sa_flags = SA_RESTART;

  sigaction( SIGINT, &action, nullptr );
  sigaction( SIGTERM, &action, nullptr );
#elif defined( Q_OS_WIN )
  {
    std::lock_guard<std::mutex> lock( g_handlerMutex );
    Q_ASSERT_X( !gp_handler, "ShutdownSignalHandler", "at most one instance may exist at a time (see class comment)" );
    gp_handler = this;
  }

  if( !gp_teardownDoneEvent )
    gp_teardownDoneEvent = ::CreateEventW( nullptr, TRUE, FALSE, nullptr );
  else
    ::ResetEvent( gp_teardownDoneEvent );

  if( !::SetConsoleCtrlHandler( &handleConsoleControl, TRUE ) )
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to install its console control handler, error" << ::GetLastError();

  if( p_system_event_window )
  {
    connect( p_system_event_window, &SystemEventWindow::closeRequested, this, [ this ]() { requestQuit( "WM_CLOSE" ); } );
    connect( p_system_event_window, &SystemEventWindow::sessionEndQueried, this, &ShutdownSignalHandler::onSessionEndQueried );
    connect( p_system_event_window, &SystemEventWindow::sessionEndCancelled, this, &ShutdownSignalHandler::onSessionEndCancelled );
    connect( p_system_event_window, &SystemEventWindow::sessionEnding, this, &ShutdownSignalHandler::onSessionEnding );
  }
#else
  Q_UNUSED( p_system_event_window )
#endif
}

ShutdownSignalHandler::~ShutdownSignalHandler()
{
#if defined( Q_OS_UNIX )
  if( m_watchdog.joinable() )
  {
    {
      std::lock_guard<std::mutex> lock( m_watchMutex );
      m_watchStopping = true;
    }
    m_watchChanged.notify_all();
    const ssize_t written = ::write( s_watchPipe[0], &c_watchStop, sizeof( c_watchStop ) );
    Q_UNUSED( written )
    m_watchdog.join();
  }
  if( s_signalPipe[0] != -1 )
  {
    signal( SIGINT, SIG_DFL );
    signal( SIGTERM, SIG_DFL );
    ::close( s_signalPipe[0] );
    ::close( s_signalPipe[1] );
    s_signalPipe[0] = -1;
    s_signalPipe[1] = -1;
  }
  if( s_watchPipe[0] != -1 )
  {
    ::close( s_watchPipe[0] );
    ::close( s_watchPipe[1] );
    s_watchPipe[0] = -1;
    s_watchPipe[1] = -1;
  }
#elif defined( Q_OS_WIN )
  {
    std::lock_guard<std::mutex> lock( g_handlerMutex );
    gp_handler = nullptr;
  }
  // Releases a CTRL_CLOSE_EVENT handler waiting for the teardown -- before
  // unregistering it: SetConsoleCtrlHandler() blocks while a handler still
  // runs, which cost a whole c_consoleCloseWaitMsecs (seen live). Windows
  // then ends the process as soon as the handler returns; everything that
  // matters is already torn down by now.
  if( gp_teardownDoneEvent )
    ::SetEvent( gp_teardownDoneEvent );
  ::SetConsoleCtrlHandler( &handleConsoleControl, FALSE );
#endif
}

bool ShutdownSignalHandler::signalReceived() const noexcept
{
  return m_signalReceived;
}

bool ShutdownSignalHandler::signalArrived() const noexcept
{
  return m_signalReceived || g_signalArrived.load();
}

int ShutdownSignalHandler::quitTakeWaitMsecs() const noexcept
{
#if defined( Q_OS_UNIX )
  return m_quitTakeWaitMsecs.load();
#else
  return 0;
#endif
}

void ShutdownSignalHandler::setQuitTakeWaitMsecs( int msecs ) noexcept
{
#if defined( Q_OS_UNIX )
  m_quitTakeWaitMsecs.store( msecs );
#else
  Q_UNUSED( msecs )
#endif
}

#if defined( Q_OS_UNIX )
void ShutdownSignalHandler::watchQuitTaken()
{
  for( ;; )
  {
    char one_byte = c_watchStop;
    const ssize_t got = ::read( s_watchPipe[1], &one_byte, sizeof( one_byte ) );
    if( got < 0 && errno == EINTR )
      continue;
    if( got != sizeof( one_byte ) || one_byte == c_watchStop )
      return;

    std::unique_lock<std::mutex> lock( m_watchMutex );
    const int wait_msecs = m_quitTakeWaitMsecs.load();
    if( m_watchChanged.wait_for( lock, std::chrono::milliseconds( wait_msecs ), [ this ]() { return m_quitTaken || m_watchStopping; } ) )
    {
      if( m_watchStopping )
        return;
      continue; // taken: the clean quit lasts as long as it needs
    }
    // **Deliberately _Exit, no teardown**: the main thread that would run it is the one not answering; the run's marker stays.
    // The warning relies on the blocked main thread not holding the log handler's lock; the backtrace before it takes
    // none, so where the main thread stands is written even if the warning then waits for good.
    const bool traced = MainThreadBacktrace::writeNow( c_backtraceWaitMsecs );
    qCWarning( lcApp ).nospace() << qPrintable( objectName() ) << ": SIGINT/SIGTERM not taken by the main thread within " << wait_msecs
                                 << " ms, in " << MainThreadStage::currentForLog() << " -- it is blocked"
                                 << ( traced ? " (its backtrace just above)" : "" ) << "; ending the process without a clean quit";
    std::_Exit( EXIT_SUCCESS );
  }
}
#endif

void ShutdownSignalHandler::onSignalPipeReadyRead()
{
#if defined( Q_OS_UNIX )
  // One byte per signal; the notifier stays enabled and fires again for any
  // byte still queued, so every signal is seen -- see the class comment.
  char one_byte;
  if( ::read( s_signalPipe[1], &one_byte, sizeof( one_byte ) ) != sizeof( one_byte ) )
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to read its signal pipe:" << strerror( errno );
  {
    std::lock_guard<std::mutex> lock( m_watchMutex );
    m_quitTaken = true;
  }
  m_watchChanged.notify_all();
  requestQuit( "SIGINT/SIGTERM" );
#endif
}

#if defined( Q_OS_WIN )
void ShutdownSignalHandler::onConsoleControlEvent()
{
  requestQuit( consoleControlName( g_lastConsoleControlType.load() ) );
}

void ShutdownSignalHandler::onSessionEndQueried( bool close_app )
{
  if( m_sessionEnding )
    return;

  m_sessionEndQueried = true;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "answers that the session may end"
                   << ( close_app ? "(this application asked to close)" : "(logoff or shutdown)" ) << "-- nothing stops before it really ends";
}

void ShutdownSignalHandler::onSessionEndCancelled()
{
  // Every top-level window of the process gets the message: logged once.
  if( m_sessionEnding || !m_sessionEndQueried )
    return;

  m_sessionEndQueried = false;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "sees the session end refused or cancelled -- BeeBEEP keeps running";
}

void ShutdownSignalHandler::onSessionEnding( bool close_app )
{
  if( m_sessionEnding )
    return;

  m_sessionEnding = true;
  m_signalReceived = true;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "sees the session ending"
                   << ( close_app ? "(this application asked to close)" : "(logoff or shutdown)" )
                   << ( m_sessionEndQueried ? "" : "-- with no query before it" );
  emit sessionEnding( close_app );
}
#endif

void ShutdownSignalHandler::requestQuit( const char* reason )
{
  m_signalReceived = true;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "received" << reason << "-- requesting a clean quit";
  emit quitRequested();
}
