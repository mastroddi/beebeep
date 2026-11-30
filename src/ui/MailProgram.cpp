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

#include "MailProgram.h"

#include <QtGlobal>

#if defined( Q_OS_WIN )
#include <iterator>
#include <windows.h>
#include <shlwapi.h>
#endif

bool MailProgram::takesMailto( const AssociationAnswer& answer )
{
  return answer( Association::Command ) || answer( Association::PackagedApp );
}

#if defined( Q_OS_WIN )

namespace
{

/** Whether Windows gives an answer for this property of the `mailto` protocol's default program. */
[[nodiscard]] bool mailtoHas( MailProgram::Association association )
{
  const ASSOCSTR property = association == MailProgram::Association::Command     ? ASSOCSTR_COMMAND
                          : association == MailProgram::Association::PackagedApp ? ASSOCSTR_APPID
                                                                                 : ASSOCSTR_PROGID;
  wchar_t value[ 1024 ];
  DWORD value_size = static_cast<DWORD>( std::size( value ) );
  return SUCCEEDED( AssocQueryStringW( ASSOCF_IS_PROTOCOL, property, L"mailto", L"open", value, &value_size ) );
}

} // namespace

bool MailProgram::isAvailable()
{
  return takesMailto( &mailtoHas );
}

#else

bool MailProgram::isAvailable()
{
  return true;
}

#endif
