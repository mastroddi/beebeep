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


#include "WindowsUserSid.h"

#include <QByteArray>

#include <windows.h>
#include <sddl.h>

namespace WindowsUserSid
{

QString current()
{
  HANDLE token = nullptr;
  if( !OpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &token ) )
    return QString();
  DWORD bytes = 0;
  GetTokenInformation( token, TokenUser, nullptr, 0, &bytes );
  QByteArray buffer( static_cast<qsizetype>( bytes ), Qt::Uninitialized );
  const BOOL has_user = GetTokenInformation( token, TokenUser, buffer.data(), bytes, &bytes );
  CloseHandle( token );
  if( !has_user )
    return QString();
  LPWSTR text = nullptr;
  if( !ConvertSidToStringSidW( reinterpret_cast<const TOKEN_USER*>( buffer.constData() )->User.Sid, &text ) )
    return QString();
  const QString sid = QString::fromWCharArray( text );
  LocalFree( text );
  return sid;
}

} // namespace WindowsUserSid
