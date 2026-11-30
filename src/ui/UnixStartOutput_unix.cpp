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


#include "UnixStartOutput.h"
#include "StartRefusalText.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMessageBox>

#include <cerrno>
#include <cstdio>
#include <cstdlib>

#include <fcntl.h>
#include <unistd.h>

namespace
{

// Every byte of buffer to fd, through short writes and signals.
void writeAll( int fd, const QByteArray& buffer )
{
  qsizetype written = 0;
  while( written < buffer.size() )
  {
    const ssize_t result = ::write( fd, buffer.constData() + written, static_cast<size_t>( buffer.size() - written ) );
    if( result < 0 && errno == EINTR )
      continue;
    if( result <= 0 )
      return; // the old standard error is gone: nothing more to do for it
    written += result;
  }
}

} // anonymous namespace

bool UnixStartOutput::capturesFor( int fd ) noexcept
{
  return ::isatty( fd ) == 0;
}

UnixStartOutput::UnixStartOutput( bool capture, std::function<void( const QString& )> show_refusal ) : m_showRefusal( std::move( show_refusal ) )
{
  if( !capture )
    return;
  QByteArray path_template = QDir::toNativeSeparators( QDir::tempPath() + QStringLiteral( "/beebeep-start-XXXXXX" ) ).toLocal8Bit();
  const int capture_fd = ::mkstemp( path_template.data() );
  if( capture_fd < 0 )
    return; // standard error stays as it is: only the box is lost
  std::fflush( stderr );
  const int saved_stderr = ::dup( STDERR_FILENO );
  if( saved_stderr < 0 || ::dup2( capture_fd, STDERR_FILENO ) < 0 )
  {
    if( saved_stderr >= 0 )
      ::close( saved_stderr );
    ::close( capture_fd );
    ::unlink( path_template.constData() );
    return;
  }
  m_savedStderr = saved_stderr;
  m_captureFd = capture_fd;
  m_capturePath = QString::fromLocal8Bit( path_template );
}

UnixStartOutput::~UnixStartOutput()
{
  if( m_captureFd < 0 )
    return;
  const QString text = StartRefusalText::fromCapturedStderr( endCapture() );
  if( !text.isEmpty() && m_showRefusal )
    m_showRefusal( text );
}

void UnixStartOutput::startSucceeded()
{
  static_cast<void>( endCapture() );
}

QByteArray UnixStartOutput::endCapture()
{
  if( m_captureFd < 0 )
    return {};
  std::fflush( stderr );
  QByteArray captured;
  if( ::lseek( m_captureFd, 0, SEEK_SET ) == 0 )
  {
    char chunk[ 4096 ];
    ssize_t read_bytes = 0;
    while( ( read_bytes = ::read( m_captureFd, chunk, sizeof( chunk ) ) ) != 0 )
    {
      if( read_bytes < 0 )
      {
        if( errno == EINTR )
          continue;
        break;
      }
      captured.append( chunk, static_cast<qsizetype>( read_bytes ) );
    }
  }
  ::dup2( m_savedStderr, STDERR_FILENO );
  writeAll( STDERR_FILENO, captured );
  ::close( m_savedStderr );
  ::close( m_captureFd );
  ::unlink( QFile::encodeName( m_capturePath ).constData() ); // only now: a process that died before leaves it to be read
  m_savedStderr = -1;
  m_captureFd = -1;
  m_capturePath.clear();
  return captured;
}

void UnixStartOutput::showRefusalBox( const QString& text, int argc, char* argv[] )
{
#if defined( Q_OS_LINUX )
  // **Deliberately no box without a display**: a QApplication with no display to open aborts the process, and
  // the start was already refused cleanly with its exit code; a platform chosen by hand is trusted.
  if( !qEnvironmentVariableIsSet( "QT_QPA_PLATFORM" ) && qEnvironmentVariableIsEmpty( "DISPLAY" ) && qEnvironmentVariableIsEmpty( "WAYLAND_DISPLAY" ) )
    return;
#endif
  if( QCoreApplication::instance() != nullptr )
    return; // an application object still alive is not one of ours to borrow
  QApplication app( argc, argv );
  QMessageBox box( QMessageBox::Critical, QStringLiteral( "BeeBEEP" ), text, QMessageBox::Ok );
  box.setTextInteractionFlags( Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard ); // copied, as Windows' Ctrl+C on its box
  box.exec();
}
