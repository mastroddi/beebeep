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


#include "ConsoleFacts.h"
#include "ConsoleServer.h"

#include <algorithm>

ConsoleFacts ConsoleFacts::of( const ConsoleServer* console_server )
{
  ConsoleFacts facts;
  if( console_server == nullptr )
    return facts;

  const ConsoleServerConfig& config = console_server->config();
  facts.on = true;
  facts.debug = config.debug;
  facts.hasPasswords = !config.passwords.isEmpty();
  if( config.debug )
  {
    facts.reachableScope = ConsoleScope::Debug;
  }
  else
  {
    ConsoleScope highest_role = ConsoleScope::User;
    if( facts.hasPasswords )
    {
      highest_role = ConsoleScope::None;
      for( const ConsoleScope role : { ConsoleScope::Read, ConsoleScope::User, ConsoleScope::Admin } )
      {
        if( config.passwords.hasRole( role ) )
          highest_role = role;
      }
    }
    facts.reachableScope = std::min( highest_role, config.maxScope );
  }
  facts.fileRootFolder = config.fileRoot.isEmpty() ? QString() : config.fileRoot.folder();
  facts.address = console_server->fullServerName();
  facts.connectedCount = console_server->connectedCount();
  facts.highestConnectedScope = console_server->highestConnectedScope();
  return facts;
}
