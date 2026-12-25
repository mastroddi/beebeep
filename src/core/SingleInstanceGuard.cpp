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

#include "SingleInstanceGuard.h"
#include "LocalSocketPath.h"
#include "Log.h"
#include "LogText.h"

#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QSysInfo>
#include <QThread>

#if defined( Q_OS_WIN )
#include <qt_windows.h>
#endif

namespace
{

constexpr auto c_serverNamePrefix = "beebeep-instance-";
constexpr int c_connectTimeoutMs = 2000; // generous on purpose -- only ever paid on the genuine-collision path, see tryAcquire()'s own doc comment
constexpr char c_raiseByte = 'r'; // a later launch's message: raise your window
constexpr char c_resetByte = 'w'; // before it, with --reset-windows: put your windows back first. An owner that does not know it raises its window
constexpr char c_answerByte = 'a'; // the owner's: read, my window comes. An owner that is ending never writes it
constexpr int c_endingLookMs = 25; // between two looks at the answer and at the lock, twice over
constexpr auto c_lockFileName = "beebeep.instance.lock";

/**
 * Non-cryptographic use -- same as the legacy codebase's own localServerName()
 * (the old BeeApplication.cpp): just enough to turn an arbitrary-length filesystem
 * path into a short, QLocalServer-name-safe token with a negligible
 * accidental-collision chance, nothing security-relevant rides on this.
 */
QString serverNameForCanonicalPath( const QString& canonical_path )
{
  const QByteArray hash = QCryptographicHash::hash( canonical_path.toUtf8(), QCryptographicHash::Md5 );
  return LocalSocketPath::serverName( QLatin1String( c_serverNamePrefix ) + QLatin1String( hash.toHex() ) );
}

/** The server name of a data folder: its canonical path when it exists, so two spellings of one folder meet. */
QString serverNameForFolder( const QString& data_folder_path )
{
  const QString canonical_path = QFileInfo( data_folder_path ).canonicalFilePath();
  return serverNameForCanonicalPath( canonical_path.isEmpty() ? data_folder_path : canonical_path );
}

/** The folder's lock file, never stale by its age (see SingleInstanceGuard::tryAcquire()). */
std::unique_ptr<QLockFile> lockFor( const QString& data_folder_path )
{
  auto lock = std::make_unique<QLockFile>( QDir( data_folder_path ).filePath( QLatin1String( c_lockFileName ) ) );
  lock->setStaleLockTime( 0 );
  return lock;
}

/** The host a held lock names; empty when it cannot be read (gone meanwhile, or not a lock of ours). */
QString lockHost( const QLockFile& lock )
{
  qint64 pid = 0;
  QString host;
  QString application;
  return lock.getLockInfo( &pid, &host, &application ) ? host : QString();
}

} // anonymous namespace

SingleInstanceGuard::SingleInstanceGuard( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "SingleInstanceGuard" ) );
}

SingleInstanceGuard::~SingleInstanceGuard()
{
  if( mp_localServer != nullptr )
    mp_localServer->close(); // also removes the platform socket/pipe -- QLocalServer::close()'s own documented behavior
}

SingleInstanceGuard::Acquisition SingleInstanceGuard::tryAcquire( const QString& data_folder_path, bool take_over, bool ask_to_raise, bool ask_to_reset )
{
  m_holderHost.clear();
  std::unique_ptr<QLockFile> lock = lockFor( data_folder_path );
  bool locked = lock->tryLock( 0 );
  QString host;
  if( !locked && lock->error() == QLockFile::LockFailedError )
  {
    host = lockHost( *lock );
    if( host.isEmpty() ) // let go between the two calls: asked once more
      locked = lock->tryLock( 0 );
  }
  if( !locked && lock->error() == QLockFile::LockFailedError )
  {
    if( host.isEmpty() )
      host = lockHost( *lock );
    if( isThisComputer( host, lockHostName() ) )
    {
      locked = ask_to_raise && askOrOutliveOwner( data_folder_path, *lock, ask_to_reset );
      if( !locked )
      {
        qCDebug( lcApp ) << qPrintable( objectName() ) << "another instance already owns data folder" << LogText::ownPath( data_folder_path );
        return Acquisition::OwnedHere;
      }
    }
    else if( !take_over )
    {
      m_holderHost = host;
      qCWarning( lcApp ) << qPrintable( objectName() ) << "data folder" << LogText::ownPath( data_folder_path ) << "is held by another computer," << host;
      return Acquisition::OwnedElsewhere;
    }
    else
    {
      qCWarning( lcApp ) << qPrintable( objectName() ) << "taking over data folder" << LogText::ownPath( data_folder_path ) << "from" << host
                         << "-- the person said it is not open there";
      if( !lock->removeStaleLockFile() || !( locked = lock->tryLock( 0 ) ) )
      {
        m_holderHost = host;
        qCWarning( lcApp ) << qPrintable( objectName() ) << "the lock of" << host << "could not be taken over";
        return Acquisition::OwnedElsewhere;
      }
    }
  }

  if( locked )
  {
    mp_lock = std::move( lock );
  }
  else
  {
    // No lock can be made here (a read-only folder, a permission refused): the socket's question alone.
    qCWarning( lcApp ) << qPrintable( objectName() ) << "no lock in data folder" << LogText::ownPath( data_folder_path ) << "-- error" << int( lock->error() )
                       << "; only the running instance's socket is asked";
    if( probe( data_folder_path, true, ask_to_reset ) )
      return Acquisition::OwnedHere;
  }

  listenForRaise( data_folder_path );
  return Acquisition::Acquired;
}

void SingleInstanceGuard::listenForRaise( const QString& data_folder_path )
{
  const QString server_name = serverNameForFolder( data_folder_path );

  mp_localServer = new QLocalServer( this );
  connect( mp_localServer, &QLocalServer::newConnection, this, [ this ]()
  {
    // A connection alone only asks whether the folder is owned (isOwned()):
    // the owner raises its window only on the later launch's one byte.
    while( mp_localServer->hasPendingConnections() )
    {
      QLocalSocket* socket = mp_localServer->nextPendingConnection();
      // The later launch writes and closes at once: its byte may be there
      // already, come with readyRead, or be left to read at the disconnect.
      const auto read_request = [ this, socket ]()
      {
        if( socket->property( "raised" ).toBool() )
          return;
        const QByteArray request = socket->readAll();
        if( request.contains( c_resetByte ) )
        {
          qCDebug( lcApp ) << qPrintable( objectName() ) << "a later launch on this computer asked this instance to put its windows back";
          emit windowResetRequested();
        }
        if( request.contains( c_raiseByte ) )
        {
          socket->setProperty( "raised", true );
          if( socket->state() == QLocalSocket::ConnectedState )
            socket->write( QByteArray( 1, c_answerByte ) );
          socket->disconnectFromServer(); // once the answer is written: the later launch waits for it before it exits
          // The later launch writes nothing of the folder, its log included: the owner's log says it came.
          qCDebug( lcApp ) << qPrintable( objectName() ) << "a later launch on this computer asked this instance to raise its window";
          emit anotherInstanceLaunched();
        }
      };
      connect( socket, &QLocalSocket::readyRead, this, read_request );
      connect( socket, &QLocalSocket::disconnected, this, [ socket, read_request ]()
      {
        read_request();
        socket->deleteLater();
      } );
      read_request();
    }
  } );

  // Past its event loop this process raises nothing: from here on it answers no later launch, which takes the folder
  // once it is let go. Some waits of the teardown still deliver events.
  if( QCoreApplication* application = QCoreApplication::instance() )
    connect( application, &QCoreApplication::aboutToQuit, mp_localServer, &QLocalServer::close );

  // Safe unconditionally here (unlike ConsoleServer::listen()'s own doc
  // comment on why it never does this): the lock is held, so anything
  // removeServer() deletes can only be a stale leftover of an unclean
  // shutdown.
  QLocalServer::removeServer( server_name );
  if( !mp_localServer->listen( server_name ) )
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to bind" << LogText::ownPath( server_name ) << "--" << mp_localServer->errorString()
                       << "; the folder stays this process's by its lock, a later launch only cannot raise this window";
}



bool SingleInstanceGuard::isOwned( const QString& data_folder_path )
{
  std::unique_ptr<QLockFile> lock = lockFor( data_folder_path );
  if( lock->tryLock( 0 ) )
  {
    lock->unlock();
    return false;
  }
  if( lock->error() == QLockFile::LockFailedError )
    return true;
  return probe( data_folder_path, false );
}

QString SingleInstanceGuard::lockHostName()
{
#if defined( Q_OS_WIN )
  return qEnvironmentVariable( "COMPUTERNAME" );
#else
  return QSysInfo::machineHostName();
#endif
}

bool SingleInstanceGuard::isThisComputer( const QString& lock_host, const QString& this_computer )
{
#if defined( Q_OS_WIN )
  constexpr Qt::CaseSensitivity c_case = Qt::CaseInsensitive;
#else
  constexpr Qt::CaseSensitivity c_case = Qt::CaseSensitive;
#endif
  return lock_host.isEmpty() || lock_host.compare( this_computer, c_case ) == 0;
}

bool SingleInstanceGuard::askOrOutliveOwner( const QString& data_folder_path, QLockFile& lock, bool ask_to_reset ) const
{
  QElapsedTimer waited;
  waited.start();
  QLocalSocket socket;
  bool asked = false; // once: an owner that does not write the answer byte would raise its window at each
  while( true )
  {
    if( !asked )
    {
      socket.connectToServer( serverNameForFolder( data_folder_path ) );
      if( socket.waitForConnected( c_endingLookMs ) )
      {
        asked = true;
        // **Not waited for here**: a pipe's write ends only once the owner reads it, and one that is ending never does.
        writeRaiseRequest( socket, ask_to_reset );
      }
      else
      {
        socket.abort();
      }
    }
    if( socket.state() == QLocalSocket::ConnectedState )
      ( void )socket.waitForReadyRead( c_endingLookMs );
    if( socket.bytesAvailable() > 0 )
      return false; // it runs, and its window comes
    if( lock.tryLock( 0 ) )
    {
      qCDebug( lcApp ) << qPrintable( objectName() ) << "the instance that was closing let data folder" << LogText::ownPath( data_folder_path )
                       << "go after" << waited.elapsed() << "ms";
      return true;
    }
    if( waited.hasExpired( m_ownerEndWaitMsecs ) )
    {
      qCWarning( lcApp ) << qPrintable( objectName() ) << "the instance that owns data folder" << LogText::ownPath( data_folder_path )
                         << "neither answered nor ended within" << m_ownerEndWaitMsecs << "ms";
      return false;
    }
    QThread::msleep( c_endingLookMs ); // a connection just closed makes the wait above return at once
  }
}

void SingleInstanceGuard::writeRaiseRequest( QLocalSocket& socket, bool ask_to_reset )
{
#if defined( Q_OS_WIN )
  // The person launched this process, so it may take the foreground; the
  // owner may not, and Windows would only flash its taskbar button. Handed
  // on to the owner alone, before the byte that makes it raise its window.
  ULONG owner_pid = 0;
  if( ::GetNamedPipeServerProcessId( reinterpret_cast<HANDLE>( socket.socketDescriptor() ), &owner_pid ) && owner_pid != 0 )
  {
    if( !::AllowSetForegroundWindow( owner_pid ) )
      qCDebug( lcApp ) << "SingleInstanceGuard could not hand the foreground to process" << owner_pid << "-- error" << ::GetLastError();
  }
  else
  {
    qCDebug( lcApp ) << "SingleInstanceGuard could not read the owner's process id -- error" << ::GetLastError();
  }
#endif
  socket.write( ask_to_reset ? QByteArray( 1, c_resetByte ) + c_raiseByte : QByteArray( 1, c_raiseByte ) ); // one write: they arrive together
  socket.flush();
}

bool SingleInstanceGuard::probe( const QString& data_folder_path, bool ask_to_raise, bool ask_to_reset )
{
  QLocalSocket probe_socket;
  probe_socket.connectToServer( serverNameForFolder( data_folder_path ) );
  const bool owned = probe_socket.waitForConnected( c_connectTimeoutMs );
  if( owned && ask_to_raise )
  {
    // Closed by the owner once it has read the byte: closing first could
    // drop the byte before the owner's side reads it.
    writeRaiseRequest( probe_socket, ask_to_reset );
    if( !probe_socket.waitForBytesWritten( c_connectTimeoutMs ) || !probe_socket.waitForDisconnected( c_connectTimeoutMs ) )
      qCWarning( lcApp ) << "SingleInstanceGuard could not ask the owner to raise its window --" << probe_socket.errorString();
  }
  probe_socket.disconnectFromServer();
  return owned;
}
