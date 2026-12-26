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

#include "DataFolderPath.h"
#include "WindowsDeviceName.h"


namespace
{

constexpr auto c_accountPlaceholder = "{account}";

/**
 * Windows' historic MAX_PATH (260) minus headroom for the longest filename
 * BeeBEEP itself creates next to the data folder -- "avatar.png" (11 chars
 * with its separator) plus a safety margin -- so a resolved data folder
 * that passes this check still leaves room for beebeep6.ini/beebeep.db/
 * beebeep.log/avatar.png inside it without individually re-checking each
 * one. Applied on every platform uniformly, not just Windows: simpler than
 * conditionally relaxing it, and 240 characters is already generous for a
 * legitimate data folder path on any OS.
 */
constexpr int c_maxPathLength = 240;

} // anonymous namespace

namespace DataFolderPath
{

QString sanitizeForPath( const QString& raw_account_name )
{
  QString sanitized;
  sanitized.reserve( raw_account_name.size() );

  for( const QChar& ch : raw_account_name )
  {
    if( ch.isLetterOrNumber() || ch == QLatin1Char( '-' ) || ch == QLatin1Char( '_' ) || ch == QLatin1Char( '.' ) || ch == QLatin1Char( ' ' ) )
      sanitized.append( ch );
  }

  sanitized = sanitized.trimmed();
  while( sanitized.endsWith( QLatin1Char( '.' ) ) )
    sanitized.chop( 1 );

  // A name that is exactly "." or ".." consists entirely of dots, so the
  // loop above already reduces it to empty -- covered by this check without
  // a separate, always-redundant equality test against "." / "..".
  if( sanitized.isEmpty() )
    return QString();

  if( isReservedWindowsDeviceName( sanitized ) )
    return QString();

  return sanitized;
}

QString resolve( const QString& raw_data_folder, QString* error, const std::function<QString()>& detect_account_name )
{
  Q_ASSERT( error );
  error->clear();

  QString resolved = raw_data_folder;

  // Before any file call sees it: on Windows QFileInfo::absoluteFilePath() crashes on one (Qt 6.12.1).
  if( resolved.contains( QChar( QChar::Null ) ) )
  {
    *error = QStringLiteral( "the path holds a null character, which no folder can have in its name" );
    return QString();
  }

  if( resolved.contains( QLatin1String( c_accountPlaceholder ) ) )
  {
    const QString raw_account_name = detect_account_name ? detect_account_name() : QString();
    const QString sanitized_account_name = sanitizeForPath( raw_account_name );
    if( sanitized_account_name.isEmpty() )
    {
      *error = QStringLiteral( "\"%1\" was used but no usable OS account name is available on this platform" ).arg( QLatin1String( c_accountPlaceholder ) );
      return QString();
    }
    resolved.replace( QLatin1String( c_accountPlaceholder ), sanitized_account_name );
  }

  if( resolved.length() > c_maxPathLength )
  {
    *error = QStringLiteral( "resolved path is %1 characters long, exceeding the %2-character limit" ).arg( resolved.length() ).arg( c_maxPathLength );
    return QString();
  }

  return resolved;
}

} // namespace DataFolderPath
