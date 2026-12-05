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


#include "SavedFileIdentity.h"

#include <QDir>

#include <windows.h>

QString SavedFileIdentity::fileIdOf( const QString& path )
{
  if( path.isEmpty() )
    return QString();

  // Attributes only: no read access asked, every sharing mode allowed, so a file open elsewhere is read too.
  const QString native_path = QDir::toNativeSeparators( path );
  const HANDLE file = CreateFileW( reinterpret_cast<LPCWSTR>( native_path.utf16() ), FILE_READ_ATTRIBUTES,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr );
  if( file == INVALID_HANDLE_VALUE )
    return QString();

  // **FILE_ID_INFO, not the 64-bit index**: ReFS ids are 128 bits wide.
  FILE_ID_INFO id_info{};
  const bool ok = GetFileInformationByHandleEx( file, FileIdInfo, &id_info, sizeof( id_info ) ) != 0;
  CloseHandle( file );
  if( !ok )
    return QString();

  const QByteArray id_bytes( reinterpret_cast<const char*>( id_info.FileId.Identifier ), static_cast<qsizetype>( sizeof( id_info.FileId.Identifier ) ) );
  return QString::number( id_info.VolumeSerialNumber, 16 ) + QLatin1Char( ':' ) + QString::fromLatin1( id_bytes.toHex() );
}
