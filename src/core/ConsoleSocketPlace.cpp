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


#include "ConsoleSocketPlace.h"
#include "LocalSocketPath.h"
#include "Log.h"
#include "LogText.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>

#include <chrono>

#if defined( Q_OS_WIN )
#include "FirstPipeInstance.h"
#endif

#if defined( Q_OS_UNIX )
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{

constexpr auto c_subfolderName = "beebeep";
constexpr auto c_lockSuffix = ".lock";
constexpr uint c_rootUserId = 0;
constexpr uint c_groupAndOthersBits = 077;
constexpr uint c_writableByGroupOrOthers = 022;
constexpr uint c_stickyBit = 01000;

} // anonymous namespace

ConsoleSocketPlace::ConsoleSocketPlace()
 : ConsoleSocketPlace( systemFolderStat(), currentUserId(),
#if defined( Q_OS_MACOS )
                       true,
#else
                       false,
#endif
                       LocalSocketPath::runtimeFolder() )
{
}

ConsoleSocketPlace::ConsoleSocketPlace( FolderStat stat, uint user_id, bool folder_is_only_protection, const QString& runtime_folder )
 : m_stat( std::move( stat ) ),
   m_userId( user_id ),
   m_folderIsOnlyProtection( folder_is_only_protection ),
   m_runtimeFolder( runtime_folder )
{
}

ConsoleSocketPlace::FolderStat ConsoleSocketPlace::systemFolderStat()
{
  return []( const QString& path, uint* owner, uint* mode )
  {
#if defined( Q_OS_UNIX )
    struct stat info;
    if( ::stat( QFile::encodeName( path ).constData(), &info ) != 0 || !S_ISDIR( info.st_mode ) )
      return false;
    *owner = static_cast<uint>( info.st_uid );
    *mode = static_cast<uint>( info.st_mode & 07777 );
    return true;
#else
    Q_UNUSED( path );
    Q_UNUSED( owner );
    Q_UNUSED( mode );
    return false;
#endif
  };
}

uint ConsoleSocketPlace::currentUserId() noexcept
{
#if defined( Q_OS_UNIX )
  return static_cast<uint>( ::geteuid() );
#else
  return 0;
#endif
}

ConsoleSocketPlace::~ConsoleSocketPlace() = default;

void ConsoleSocketPlace::releaseFirstInstance() noexcept
{
#if defined( Q_OS_WIN )
  mp_firstInstance.reset();
#endif
}

bool ConsoleSocketPlace::take( const QString& console_name, QString* error )
{
  error->clear();
  m_path.clear();
  mp_lock.reset();
  if( console_name.isEmpty() )
  {
    *error = QStringLiteral( "--console-name needs a name" );
    return false;
  }

#if defined( Q_OS_WIN )
  // A named pipe: no folder to check. The lock makes a second start of ours on the same name fail, which Windows would otherwise
  // allow, splitting the connections between the two; FirstPipeInstance does the same to anyone else's pipe.
  // One pipe, one lock: pipe names ignore case, and "\\.\pipe\bot" is the pipe "bot".
  static const QString pipe_prefix = QStringLiteral( "\\\\.\\pipe\\" );
  QString pipe_name = console_name;
  if( pipe_name.startsWith( pipe_prefix, Qt::CaseInsensitive ) )
    pipe_name = pipe_name.mid( pipe_prefix.size() );
  const QString lock_name = QStringLiteral( "beebeep-console-%1.lock" )
                              .arg( QLatin1String( QCryptographicHash::hash( pipe_name.toLower().toUtf8(), QCryptographicHash::Md5 ).toHex() ) );
  if( !lock( QDir( QDir::tempPath() ).filePath( lock_name ), console_name, error ) )
    return false;
  // The name exactly as QLocalServer::listen() builds it: a prefix it does not recognize stays part of the name.
  mp_firstInstance = std::make_unique<FirstPipeInstance>();
  if( !mp_firstInstance->take( console_name.startsWith( pipe_prefix ) ? console_name : pipe_prefix + console_name, error ) )
  {
    *error += QStringLiteral( " -- stop it, or give another --console-name" );
    mp_firstInstance.reset();
    mp_lock.reset();
    return false;
  }
  m_path = console_name;
  return true;
#else
  QString path;
  if( !console_name.contains( QLatin1Char( '/' ) ) )
  {
    path = plainNamePath( console_name, error );
    if( path.isEmpty() )
      return false;
  }
  else if( QDir::isAbsolutePath( console_name ) )
  {
    const QFileInfo info( console_name );
    if( info.fileName().isEmpty() )
    {
      *error = QStringLiteral( "--console-name \"%1\" names a folder, not a socket -- add the socket's name, or give a plain name" ).arg( console_name );
      return false;
    }
    const QString canonical_folder = QFileInfo( info.absolutePath() ).canonicalFilePath();
    if( !canonical_folder.isEmpty() && canonical_folder != QDir::cleanPath( info.absolutePath() ) )
    {
      // The socket is bound through the path as written: a link on it, re-pointed later, would hand clients to someone else.
      *error = QStringLiteral( "the console socket's folder \"%1\" goes through a symbolic link -- give the real folder, \"%2\"" )
                 .arg( info.absolutePath(), canonical_folder );
      return false;
    }
    if( canonical_folder.isEmpty() )
    {
      *error = QStringLiteral( "the console socket's folder \"%1\" does not exist -- create it (a folder only you write), or give a plain --console-name" )
                 .arg( info.absolutePath() );
      return false;
    }
    *error = folderError( canonical_folder );
    if( !error->isEmpty() )
      return false;
    if( !LocalSocketPath::fits( console_name ) )
    {
      *error = QStringLiteral( "the console socket path \"%1\" is too long for a local socket (at most %2 bytes, its folder at most %3) -- "
                               "give a shorter path, or a plain --console-name" )
                 .arg( console_name ).arg( LocalSocketPath::c_maxPathBytes ).arg( LocalSocketPath::c_maxFolderBytes );
      return false;
    }
    path = console_name;
  }
  else
  {
    *error = QStringLiteral( "--console-name \"%1\" is neither a plain name nor an absolute path -- give a plain name (the socket goes in the private runtime folder) or an absolute path" )
               .arg( console_name );
    return false;
  }

  if( !lock( path + QLatin1String( c_lockSuffix ), path, error ) )
    return false;

  // The lock is ours, so nobody of ours listens here: a socket left at the path is a crash's, removed -- only a socket, only ours.
  struct stat info;
  if( ::lstat( QFile::encodeName( path ).constData(), &info ) == 0 )
  {
    if( !S_ISSOCK( info.st_mode ) || static_cast<uint>( info.st_uid ) != m_userId )
    {
      *error = QStringLiteral( "\"%1\" exists and is not a console socket of yours -- remove it, or give another --console-name" ).arg( path );
      mp_lock.reset();
      return false;
    }
    if( !QFile::remove( path ) )
    {
      *error = QStringLiteral( "the stale console socket \"%1\" cannot be removed -- remove it, or give another --console-name" ).arg( path );
      mp_lock.reset();
      return false;
    }
    qCDebug( lcApp ) << "ConsoleSocketPlace removed a stale console socket at" << LogText::ownPath( path );
  }
  m_path = path;
  return true;
#endif
}

QString ConsoleSocketPlace::folderError( const QString& canonical_folder ) const
{
  const QStringList names = canonical_folder.split( QLatin1Char( '/' ), Qt::SkipEmptyParts );
  QString folder = QStringLiteral( "/" );
  for( qsizetype i = -1; i < names.size(); ++i )
  {
    if( i >= 0 )
      folder = ( i == 0 ? QString() : folder ) + QLatin1Char( '/' ) + names.at( i );
    const bool is_socket_folder = ( i == names.size() - 1 );
    uint owner = 0;
    uint mode = 0;
    if( !m_stat( folder, &owner, &mode ) )
      return QStringLiteral( "the folder \"%1\" on the console socket's path cannot be read -- give a plain --console-name" ).arg( folder );
    if( owner != m_userId && owner != c_rootUserId )
      return QStringLiteral( "the folder \"%1\" on the console socket's path belongs to another user, who could replace the socket -- "
                             "give a plain --console-name, or move the socket under your home" ).arg( folder );
    // Ours and closed to everyone else: nothing below it can be reached by another user.
    if( owner == m_userId && ( mode & c_groupAndOthersBits ) == 0 )
      return QString();
    if( ( mode & c_writableByGroupOrOthers ) != 0 )
    {
      // An ancestor others may write only with the sticky bit (/tmp): they cannot rename what is ours in it.
      if( !is_socket_folder && ( mode & c_stickyBit ) != 0 )
        continue;
      return is_socket_folder
        ? QStringLiteral( "the console socket's folder \"%1\" can be written by others (sticky or not): whoever takes the name while BeeBEEP "
                          "is not running receives what a client sends -- give a plain --console-name, or a folder only you write" ).arg( folder )
        : QStringLiteral( "the folder \"%1\" on the console socket's path can be written by others, who could replace what is below it -- "
                          "give a plain --console-name, or move the socket under your home" ).arg( folder );
    }
  }
  if( m_folderIsOnlyProtection )
    return QStringLiteral( "no folder on the path of \"%1\" is closed to other users, and this system does not honour a socket's own "
                           "permissions -- give a plain --console-name, or move the socket under your home" ).arg( canonical_folder );
  return QString();
}

QString ConsoleSocketPlace::plainNamePath( const QString& name, QString* error ) const
{
  if( name == QLatin1String( "." ) || name == QLatin1String( ".." ) )
  {
    *error = QStringLiteral( "--console-name \"%1\" is not a name -- give a plain name such as my-bot" ).arg( name );
    return QString();
  }
  if( m_runtimeFolder.isEmpty() )
  {
    *error = QStringLiteral( "there is no private runtime folder for the console (XDG_RUNTIME_DIR) -- give an absolute --console-name in a folder only you write" );
    return QString();
  }
  const QString folder = QDir( m_runtimeFolder ).filePath( QLatin1String( c_subfolderName ) );
  // Two starts at once may both find it missing: the loser's mkdir fails on a folder that now exists, and goes on to the check.
  if( !QFileInfo::exists( folder ) && !QDir().mkdir( folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner )
      && !QFileInfo( folder ).isDir() )
  {
    *error = QStringLiteral( "the console's folder \"%1\" cannot be created -- give an absolute --console-name in a folder only you write" ).arg( folder );
    return QString();
  }
  uint owner = 0;
  uint mode = 0;
  if( !m_stat( folder, &owner, &mode ) || owner != m_userId || ( mode & c_groupAndOthersBits ) != 0 )
  {
    *error = QStringLiteral( "the console's folder \"%1\" is not private (yours, mode 0700) -- remove it, BeeBEEP creates it again" ).arg( folder );
    return QString();
  }
  const QString path = QDir( folder ).filePath( name );
  if( !LocalSocketPath::fits( path ) )
  {
    *error = QStringLiteral( "the console socket path \"%1\" is too long for a local socket (at most %2 bytes, its folder at most %3) -- "
                             "give a shorter name, or an absolute --console-name" )
               .arg( path ).arg( LocalSocketPath::c_maxPathBytes ).arg( LocalSocketPath::c_maxFolderBytes );
    return QString();
  }
  return path;
}

bool ConsoleSocketPlace::lock( const QString& lock_path, const QString& socket_path, QString* error )
{
  auto lock_file = std::make_unique<QLockFile>( lock_path );
  // Held for the server's whole life: no stale time, so only a gone process (or a pid now naming another program) frees it.
  lock_file->setStaleLockTime( std::chrono::milliseconds::zero() );
  if( lock_file->tryLock() )
  {
    mp_lock = std::move( lock_file );
    m_lockPath = lock_path;
    return true;
  }
  switch( lock_file->error() )
  {
  case QLockFile::LockFailedError:
  {
    qint64 pid = 0;
    QString host_name;
    QString application_name;
    (void)lock_file->getLockInfo( &pid, &host_name, &application_name );
    *error = QStringLiteral( "another BeeBEEP already listens on \"%1\" (process %2, %3) -- stop it, or give another --console-name; "
                             "if that process is not a BeeBEEP, remove \"%4\" and start again" )
               .arg( socket_path ).arg( pid ).arg( application_name, lock_path );
    break;
  }
  case QLockFile::PermissionError:
    *error = QStringLiteral( "the console's lock \"%1\" cannot be written -- give a --console-name in a folder you write" ).arg( lock_path );
    break;
  default:
    *error = QStringLiteral( "the console's lock \"%1\" cannot be written (a full disk?) -- free some space, or give another --console-name" ).arg( lock_path );
    break;
  }
  return false;
}
