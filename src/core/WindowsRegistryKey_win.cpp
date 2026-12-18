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

#include "WindowsRegistryKey.h"

#include <windows.h>

std::unique_ptr<QSettings> WindowsRegistryKey::openToRead( const QString& key, QSettings::Format format )
{
  const qsizetype separator = key.indexOf( QLatin1Char( '\\' ) );
  const QString root_name = key.left( separator );
  HKEY root = nullptr;
  if( root_name == QLatin1String( "HKEY_CURRENT_USER" ) )
    root = HKEY_CURRENT_USER;
  else if( root_name == QLatin1String( "HKEY_LOCAL_MACHINE" ) )
    root = HKEY_LOCAL_MACHINE;
  if( separator < 0 || root == nullptr )
    return nullptr;

  // The view QSettings will read: the same key may be in one and not in the other.
  const REGSAM view = format == QSettings::Registry64Format ? KEY_WOW64_64KEY : format == QSettings::Registry32Format ? KEY_WOW64_32KEY : 0;
  const QString path = key.mid( separator + 1 );
  HKEY opened = nullptr;
  if( RegOpenKeyExW( root, reinterpret_cast<const wchar_t*>( path.utf16() ), 0, KEY_READ | view, &opened ) != ERROR_SUCCESS )
    return nullptr;
  RegCloseKey( opened );
  return std::make_unique<QSettings>( key, format );
}

QVariant WindowsRegistryKey::valueOf( const QString& key, const QString& name, QSettings::Format format )
{
  const std::unique_ptr<QSettings> settings = openToRead( key, format );
  return settings ? settings->value( name ) : QVariant();
}
