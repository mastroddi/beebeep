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

#include "BackupFileFormat.h"
#include "SecretBytes.h"

#include <QtEndian>

namespace BackupFileFormat
{

QByteArray passwordBytes( const QString& password )
{
  // Each step's text kept by name and wiped: a temporary would go back with the password in it. One shared with the
  // caller's (already composed, nothing to trim) is left to the caller, whose to wipe it is.
  QString composed = password.normalized( QString::NormalizationForm_C );
  QString trimmed = composed.trimmed();
  QByteArray bytes = trimmed.toUtf8();
  SecretBytes::wipe( composed );
  SecretBytes::wipe( trimmed );
  return bytes;
}

QString entryName( BackupEntryKind kind )
{
  switch( kind )
  {
  case BackupEntryKind::MainDatabase:
    return QStringLiteral( "beebeep.db" );
  case BackupEntryKind::CacheDatabase:
    return QStringLiteral( "beecache.db" );
  case BackupEntryKind::LegacyDatabase:
    return QStringLiteral( "beelegacy.db" );
  case BackupEntryKind::Avatar:
    return QStringLiteral( "avatar" );
  case BackupEntryKind::Settings:
    return QStringLiteral( "settings" );
  case BackupEntryKind::Secrets:
    return QStringLiteral( "secrets" );
  case BackupEntryKind::Info:
    return QStringLiteral( "info" );
  case BackupEntryKind::End:
  case BackupEntryKind::NumBackupEntryKinds:
    break;
  }
  return QString();
}

QByteArray entryHeader( quint8 kind, const QString& name, quint64 length )
{
  QByteArray bytes( 1 + 4 + name.size() * 2 + 8, Qt::Uninitialized );
  uchar* data = reinterpret_cast<uchar*>( bytes.data() );
  data[ 0 ] = kind;
  qToBigEndian( quint32( name.size() * 2 ), data + 1 );
  qToBigEndian<char16_t>( reinterpret_cast<const char16_t*>( name.utf16() ), name.size(), data + 5 );
  qToBigEndian( length, data + 5 + name.size() * 2 );
  return bytes;
}

} // namespace BackupFileFormat
