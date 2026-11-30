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

#include "FirstPipeInstance.h"
#include "WindowsUserSid.h"

#include <QByteArray>

#include <windows.h>
#include <sddl.h>

namespace
{
  // Only the time-out and the buffers may differ from QLocalServer's instances: their pipe type and instance count must match.
  constexpr DWORD c_bufferBytes = 4096;
  constexpr DWORD c_clientTimeoutMsecs = 3000;
}

FirstPipeInstance::~FirstPipeInstance()
{
  release();
}

bool FirstPipeInstance::take( const QString& pipe_name, QString* error )
{
  release();
  // This user as owner and alone in the DACL, protected from inheritance: what QLocalServer's UserAccessOption writes.
  const QString user = WindowsUserSid::current();
  const QString descriptor_text = QStringLiteral( "O:%1D:P(A;;FA;;;%1)" ).arg( user );
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if( user.isEmpty()
      || !ConvertStringSecurityDescriptorToSecurityDescriptorW( reinterpret_cast<LPCWSTR>( descriptor_text.utf16() ), SDDL_REVISION_1, &descriptor, nullptr ) )
  {
    *error = QStringLiteral( "the console's pipe \"%1\" cannot be made private to this user (Windows error %2) -- start BeeBEEP again" )
               .arg( pipe_name ).arg( GetLastError() );
    return false;
  }

  SECURITY_ATTRIBUTES attributes{ sizeof( SECURITY_ATTRIBUTES ), descriptor, FALSE };
  const HANDLE instance = CreateNamedPipeW( reinterpret_cast<LPCWSTR>( pipe_name.utf16() ),
                                            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                            PIPE_UNLIMITED_INSTANCES, c_bufferBytes, c_bufferBytes, c_clientTimeoutMsecs, &attributes );
  const DWORD failure = GetLastError();
  LocalFree( descriptor );
  if( instance == INVALID_HANDLE_VALUE )
  {
    *error = ( failure == ERROR_ACCESS_DENIED )
      ? QStringLiteral( "the pipe \"%1\" already exists: another program, or another user of this computer, holds it and would receive "
                        "what a client sends -- stop it, or give another --console-name" ).arg( pipe_name )
      : QStringLiteral( "the console's pipe \"%1\" cannot be created (Windows error %2) -- give another --console-name" )
          .arg( pipe_name ).arg( failure );
    return false;
  }

  DisconnectNamedPipe( instance );
  mp_handle = instance;
  return true;
}

void FirstPipeInstance::release() noexcept
{
  if( mp_handle != nullptr )
    CloseHandle( mp_handle );
  mp_handle = nullptr;
}
