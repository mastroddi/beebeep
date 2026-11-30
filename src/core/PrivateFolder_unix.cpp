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

} // anonymous namespace

namespace PrivateFolder
{

bool make( const QString& folder )
{
  if( folder.isEmpty() || !QDir().mkpath( folder ) )
    return false;
  return tighten( folder );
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
