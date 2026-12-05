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

#include "MainThreadBacktrace.h"
#include "Log.h"

#include <QThread>

#include <atomic>

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <link.h>
#include <pthread.h>
#include <thread>
#include <unistd.h>

namespace
{

/** @brief SIGRTMIN plus this: a real-time signal nothing we load uses; install() refuses one that already has a handler. */
constexpr int c_signalOffset = 7;

/** @brief The deepest trace written: a blocked main thread's stack is a few dozen frames below the event loop. */
constexpr int c_maxFrames = 64;

/** @brief How often writeNow() looks whether the trace is written. */
constexpr int c_pollMsecs = 5;

constexpr char c_endLine[] = "-- end of the main thread's backtrace\n";

// File-scope, not members: the signal handler is a plain C function with no
// way to reach an object, and everything it reads is set before it is
// installed and never changes after.
int g_traceFd = -1;
int g_signal = 0;
pthread_t g_mainThread;
char g_header[ 192 ] = {};
size_t g_headerSize = 0;
std::atomic<bool> g_installed{ false };
std::atomic<bool> g_busy{ false };    ///< A request sent and not yet written: set by writeNow(), cleared by the handler
std::atomic<bool> g_written{ false };
static_assert( std::atomic<bool>::is_always_lock_free );

/** @brief The trace's own descriptor, reserved at the first call and never closed: the console's until Log points it at a file. */
int traceDescriptor() noexcept
{
  static const int s_fd = []() noexcept
  {
    int fd = ::fcntl( STDERR_FILENO, F_DUPFD_CLOEXEC, 0 );
    if( fd < 0 )
      fd = ::open( "/dev/null", O_WRONLY | O_CLOEXEC );
    return fd;
  }();
  return s_fd;
}

/** @brief Every byte to fd, through short writes and signals; async-signal-safe. */
void writeAll( int fd, const char* data, size_t size ) noexcept
{
  while( size > 0 )
  {
    const ssize_t written = ::write( fd, data, size );
    if( written < 0 && errno == EINTR )
      continue;
    if( written <= 0 )
      return;
    data += written;
    size -= static_cast<size_t>( written );
  }
}

/** @brief value as "0x" and lowercase hex digits, with no allocation; async-signal-safe. */
void writeHex( int fd, uintptr_t value ) noexcept
{
  char digits[ 2 + 2 * sizeof( uintptr_t ) ];
  size_t at = sizeof( digits );
  do
  {
    digits[ --at ] = "0123456789abcdef"[ value & 0xf ];
    value >>= 4;
  }
  while( value != 0 );
  digits[ --at ] = 'x';
  digits[ --at ] = '0';
  writeAll( fd, digits + at, sizeof( digits ) - at );
}

/**
 * @brief One frame as "file(+0xoffset) symbol+0xdelta": the offset is what the build's symbols resolve, the symbol only an exported one's name.
 *
 * **Deliberately the file's name alone, never its folder**: a copy unpacked in the home folder would write the
 * account's name, a person's name, into the log. **Deliberately not backtrace_symbols_fd()**, which writes the whole
 * path; dladdr1() is what it calls inside, and allocates nothing either.
 */
void writeFrame( int fd, void* address ) noexcept
{
  Dl_info info;
  void* map_data = nullptr;
  if( dladdr1( address, &info, &map_data, RTLD_DL_LINKMAP ) == 0 || info.dli_fname == nullptr || map_data == nullptr )
  {
    writeAll( fd, "?? ", 3 );
    writeHex( fd, reinterpret_cast<uintptr_t>( address ) );
    writeAll( fd, "\n", 1 );
    return;
  }
  const char* file_name = std::strrchr( info.dli_fname, '/' );
  file_name = file_name != nullptr ? file_name + 1 : info.dli_fname;
  writeAll( fd, file_name, std::strlen( file_name ) );
  writeAll( fd, "(+", 2 );
  writeHex( fd, reinterpret_cast<uintptr_t>( address ) - static_cast<const link_map*>( map_data )->l_addr );
  writeAll( fd, ")", 1 );
  if( info.dli_sname != nullptr && info.dli_saddr != nullptr )
  {
    writeAll( fd, " ", 1 );
    writeAll( fd, info.dli_sname, std::strlen( info.dli_sname ) );
    writeAll( fd, "+", 1 );
    writeHex( fd, reinterpret_cast<uintptr_t>( address ) - reinterpret_cast<uintptr_t>( info.dli_saddr ) );
  }
  writeAll( fd, "\n", 1 );
}

extern "C" void handleBacktraceSignal( int )
{
  // A signal handler leaves errno as it found it: the call it interrupted may be about to read it.
  const int saved_errno = errno;
  // The signal sent to the process from outside may land on any thread: only the main thread's stack is wanted.
  if( pthread_equal( pthread_self(), g_mainThread ) )
  {
    void* frames[ c_maxFrames ];
    const int count = backtrace( frames, c_maxFrames );
    writeAll( g_traceFd, g_header, g_headerSize );
    for( int frame = 0; frame < count; ++frame )
      writeFrame( g_traceFd, frames[ frame ] );
    writeAll( g_traceFd, c_endLine, sizeof( c_endLine ) - 1 );
    g_written.store( true );
    g_busy.store( false );
  }
  errno = saved_errno;
}

/** @brief dl_iterate_phdr()'s callback: the executable's GNU build id, in hex, into data (a char[41] or larger). */
int readExecutableBuildId( dl_phdr_info* info, size_t, void* data )
{
  if( info->dlpi_name != nullptr && info->dlpi_name[ 0 ] != '\0' )
    return 0; // a library: the executable is the one with no name
  for( int i = 0; i < info->dlpi_phnum; ++i )
  {
    const ElfW( Phdr )& segment = info->dlpi_phdr[ i ];
    if( segment.p_type != PT_NOTE )
      continue;
    const char* note = reinterpret_cast<const char*>( info->dlpi_addr + segment.p_vaddr );
    const char* const end = note + segment.p_memsz;
    while( note + sizeof( ElfW( Nhdr ) ) <= end )
    {
      const auto* header = reinterpret_cast<const ElfW( Nhdr )*>( note );
      const char* name = note + sizeof( ElfW( Nhdr ) );
      const char* desc = name + ( ( header->n_namesz + 3 ) & ~3u );
      if( header->n_type == NT_GNU_BUILD_ID && header->n_namesz == 4 && std::memcmp( name, "GNU", 4 ) == 0 && header->n_descsz <= 20 )
      {
        char* hex = static_cast<char*>( data );
        for( unsigned byte = 0; byte < header->n_descsz; ++byte )
          std::snprintf( hex + 2 * byte, 3, "%02x", static_cast<unsigned char>( desc[ byte ] ) );
        return 1;
      }
      note = desc + ( ( header->n_descsz + 3 ) & ~3u );
    }
  }
  return 0;
}

} // anonymous namespace

bool MainThreadBacktrace::install()
{
  if( g_installed.load() )
    return true;
  if( !QThread::isMainThread() )
  {
    qCWarning( lcApp ) << "MainThreadBacktrace: install() called off the main thread -- no backtrace of a blocked main thread";
    return false;
  }
  g_signal = SIGRTMIN + c_signalOffset;
  if( g_signal > SIGRTMAX )
    return false;
  struct sigaction present;
  if( ::sigaction( g_signal, nullptr, &present ) != 0 || present.sa_handler != SIG_DFL )
  {
    qCWarning( lcApp ) << "MainThreadBacktrace: signal" << g_signal << "already has a handler -- left to it, no backtrace of a blocked main thread";
    return false;
  }

  g_traceFd = traceDescriptor();
  if( g_traceFd < 0 )
    return false;
  g_mainThread = pthread_self();
  // **Deliberately called once here**: the first backtrace() loads the unwinder's library, which allocates -- never
  // inside the handler; dladdr1() once too, for the same reason.
  void* warm_up[ 2 ];
  if( backtrace( warm_up, 2 ) > 0 )
  {
    Dl_info info;
    void* map_data = nullptr;
    static_cast<void>( dladdr1( warm_up[ 0 ], &info, &map_data, RTLD_DL_LINKMAP ) );
  }
  char build_id[ 41 ] = "unknown";
  dl_iterate_phdr( &readExecutableBuildId, build_id );
  const int header_size = std::snprintf( g_header, sizeof( g_header ), "-- the main thread's backtrace, asked by a watchdog; executable build id %s\n", build_id );
  g_headerSize = header_size > 0 ? std::min( static_cast<size_t>( header_size ), sizeof( g_header ) - 1 ) : 0;

  struct sigaction action;
  std::memset( &action, 0, sizeof( action ) );
  action.sa_handler = &handleBacktraceSignal;
  sigemptyset( &action.sa_mask );
  action.sa_flags = SA_RESTART; // the call the main thread was blocked in goes on as it was
  if( ::sigaction( g_signal, &action, nullptr ) != 0 )
  {
    qCWarning( lcApp ) << "MainThreadBacktrace: cannot install its handler on signal" << g_signal << ":" << std::strerror( errno );
    return false;
  }
  g_installed.store( true );
  qCDebug( lcApp ) << "MainThreadBacktrace: a watchdog can ask the main thread's backtrace, on signal" << g_signal << "-- executable build id" << build_id;
  return true;
}

bool MainThreadBacktrace::isInstalled() noexcept
{
  return g_installed.load();
}

void MainThreadBacktrace::followLogFile( int log_fd ) noexcept
{
  const int trace_fd = traceDescriptor();
  if( trace_fd < 0 )
    return;
  // **dup3(), one step**: the number keeps referring to an open file throughout, never free for another open().
  static_cast<void>( ::dup3( log_fd >= 0 ? log_fd : STDERR_FILENO, trace_fd, O_CLOEXEC ) );
}

bool MainThreadBacktrace::writeNow( int timeout_msecs )
{
  if( !g_installed.load() || pthread_equal( pthread_self(), g_mainThread ) )
    return false;
  bool idle = false;
  if( !g_busy.compare_exchange_strong( idle, true ) )
    return false; // one under way, or one sent that the main thread has not taken yet
  g_written.store( false );
  if( pthread_kill( g_mainThread, g_signal ) != 0 )
  {
    g_busy.store( false );
    return false;
  }
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeout_msecs );
  while( !g_written.load() && std::chrono::steady_clock::now() < deadline )
    std::this_thread::sleep_for( std::chrono::milliseconds( c_pollMsecs ) );
  // Not written in time: the request stays pending (g_busy), and the handler, if the call ever returns, still writes it.
  return g_written.load();
}

#else

bool MainThreadBacktrace::install()
{
  return false;
}

bool MainThreadBacktrace::isInstalled() noexcept
{
  return false;
}

void MainThreadBacktrace::followLogFile( int log_fd ) noexcept
{
  Q_UNUSED( log_fd )
}

bool MainThreadBacktrace::writeNow( int timeout_msecs )
{
  Q_UNUSED( timeout_msecs )
  return false;
}

#endif
