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


#include "PrivateFolder.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <sys/stat.h>
#include <unistd.h>
#if defined( Q_OS_MACOS )
#include <sys/acl.h>
#include <sys/mount.h>
#endif

namespace
{

constexpr QFileDevice::Permissions c_othersBits = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                                  | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;

/** @brief The one place a mode changes: drops the others' bits of path when it has any, and reads the mode back. */
bool tighten( const QString& path )
{
  const QFileDevice::Permissions permissions = QFile::permissions( path );
  if( !( permissions & c_othersBits ) )
    return true;
  if( !QFile::setPermissions( path, PrivateFolder::ownerOnly( permissions ) ) )
    qCWarning( lcApp ) << "PrivateFolder: the mode of" << qPrintable( LogText::ownPath( path ) ) << "cannot be changed";
  const bool tightened = !( QFile::permissions( path ) & c_othersBits );
  if( !tightened )
    qCWarning( lcApp ) << "PrivateFolder:" << qPrintable( LogText::ownPath( path ) ) << "stays readable by others: its file system keeps its own modes";
  return tightened;
}

bool tightenTree( const QString& folder )
{
  bool tightened = tighten( folder );
  const QFileInfoList entries = QDir( folder ).entryInfoList( QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot );
  for( const QFileInfo& entry : entries )
  {
    if( entry.isSymLink() )
      continue;
    tightened = ( entry.isDir() ? tightenTree( entry.filePath() ) : tighten( entry.filePath() ) ) && tightened;
  }
  return tightened;
}

/** @brief path's own status, a symbolic link not followed; false when path is not there. */
bool statusOf( const QString& path, struct stat& status )
{
  return ::lstat( QFile::encodeName( path ).constData(), &status ) == 0;
}

/**
 * @brief Whether path's volume keeps no owners: every account reads as its owner there.
 *
 * macOS mounts FAT, exFAT and a stick's volume with MNT_IGNORE_OWNERSHIP
 * and stat() then names the caller as the owner of everything. Elsewhere a
 * mount's fixed owner and mask are read as they are, and tighten()'s read
 * back already finds them.
 */
bool ignoresOwners( const QString& path )
{
#if defined( Q_OS_MACOS )
  struct statfs volume;
  return ::statfs( QFile::encodeName( path ).constData(), &volume ) == 0 && ( volume.f_flags & MNT_IGNORE_OWNERSHIP );
#else
  Q_UNUSED( path );
  return false;
#endif
}

/**
 * @brief Whether another account can pass through the folder whose status this is.
 *
 * A search bit for the group or the others. On Linux an access list's
 * named users and groups are bounded by the group bits (its mask), so they
 * are read there too. **Deliberately any extended access list on macOS**:
 * there it does not show in the mode, and one may grant another account
 * the search.
 */
bool othersCanTraverse( const QString& path, const struct stat& status )
{
  if( status.st_mode & ( S_IXGRP | S_IXOTH ) )
    return true;
#if defined( Q_OS_MACOS )
  if( acl_t access_list = ::acl_get_link_np( QFile::encodeName( path ).constData(), ACL_TYPE_EXTENDED ) )
  {
    ::acl_free( access_list );
    return true;
  }
#else
  Q_UNUSED( path );
#endif
  return false;
}

/**
 * @brief One entry of a path code is loaded from: this user's, not a symbolic link unless allowed, writable by nobody else who can reach it.
 *
 * others_reach says, on the way in, whether another account can reach the
 * entry, and on the way out whether one can reach what it holds.
 * **Deliberately by reach, not by the mode alone**: below a folder nobody
 * else can pass through, an entry's group and others' write bits give no
 * one anything -- and an account with umask 002 (Debian's and Ubuntu's
 * default, each person with a group of their own) writes every file
 * group-writable. **Deliberately one name** for such a file: a hard link
 * made while it lay where others could reach it would keep that door open.
 */
bool isEntryOnlyOurs( const QString& path, bool may_be_link, bool& others_reach )
{
  struct stat status;
  if( !statusOf( path, status ) )
    return false;
  if( S_ISLNK( status.st_mode ) )
  {
    if( !may_be_link || ::stat( QFile::encodeName( path ).constData(), &status ) != 0 )
      return false;
  }
  if( status.st_uid != ::geteuid() )
    return false;
  const bool writable_by_others = status.st_mode & ( S_IWGRP | S_IWOTH );
  if( writable_by_others && ( others_reach || ( !S_ISDIR( status.st_mode ) && status.st_nlink != 1 ) ) )
    return false;
  others_reach = others_reach && S_ISDIR( status.st_mode ) && othersCanTraverse( path, status );
  return true;
}

/** @brief isOnlyOurs(), with others_reach_inside set to whether another account can reach what path holds. */
bool walkFromRoot( const QString& path, const QString& root, bool& others_reach_inside )
{
  const QString root_path = QDir::cleanPath( QFileInfo( root ).absoluteFilePath() );
  const QString full_path = QDir::cleanPath( QFileInfo( path ).absoluteFilePath() );
  if( root.isEmpty() || path.isEmpty() || ignoresOwners( root_path ) )
    return false;
  const QString relative = QDir( root_path ).relativeFilePath( full_path );
  if( relative.startsWith( QLatin1String( ".." ) ) || QDir::isAbsolutePath( relative ) )
    return false;

  // The root is reached by a path nobody checks here: others may reach it.
  // It may be reached through a link (macOS's /var is /private/var); nothing below it may.
  bool others_reach = true;
  if( !isEntryOnlyOurs( root_path, true, others_reach ) )
    return false;
  QString walked = root_path;
  const QStringList parts = relative == QLatin1String( "." ) ? QStringList() : relative.split( QLatin1Char( '/' ), Qt::SkipEmptyParts );
  for( const QString& part : parts )
  {
    walked += QLatin1Char( '/' ) + part;
    if( !isEntryOnlyOurs( walked, false, others_reach ) )
      return false;
  }
  others_reach_inside = others_reach;
  return true;
}

/** @brief Every entry under folder only ours, others_reach saying whether another account can reach what folder holds. */
bool isTreeBelowOnlyOurs( const QString& folder, bool others_reach )
{
  const QFileInfoList entries = QDir( folder ).entryInfoList( QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot );
  for( const QFileInfo& entry : entries )
  {
    bool others_reach_inside = others_reach;
    if( !isEntryOnlyOurs( entry.filePath(), false, others_reach_inside ) )
      return false;
    if( entry.isDir() && !entry.isSymLink() && !isTreeBelowOnlyOurs( entry.filePath(), others_reach_inside ) )
      return false;
  }
  return true;
}

} // anonymous namespace

namespace PrivateFolder
{

Privacy makeOwn( const QString& folder )
{
  if( folder.isEmpty() || !QDir().mkpath( folder ) )
    return Privacy::NoModes;
  if( !isOurs( folder ) )
    return Privacy::NotOurs; // **Deliberately untouched**: another account's folder is never written, not even its mode
  if( ignoresOwners( folder ) )
    return Privacy::NoModes;
  return tighten( folder ) ? Privacy::Private : Privacy::NoModes;
}

bool isOurs( const QString& path )
{
  struct stat status;
  if( ::stat( QFile::encodeName( path ).constData(), &status ) != 0 )
    return false;
  return status.st_uid == ::geteuid() || ignoresOwners( path );
}

bool isOnlyOurs( const QString& path, const QString& root )
{
  bool others_reach_inside = true;
  return walkFromRoot( path, root, others_reach_inside );
}

bool isTreeOnlyOurs( const QString& folder, const QString& root )
{
  bool others_reach_inside = true;
  return walkFromRoot( folder, root, others_reach_inside ) && isTreeBelowOnlyOurs( folder, others_reach_inside );
}

bool makeTree( const QString& folder )
{
  if( !make( folder ) )
    return false;
  return tightenTree( folder );
}

bool isOnRemoteVolume( const QString& folder )
{
  Q_UNUSED( folder )
  return false;
}

} // namespace PrivateFolder
