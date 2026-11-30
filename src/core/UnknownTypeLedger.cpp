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

#include "UnknownTypeLedger.h"
#include "Message.h"

bool UnknownTypeLedger::noteUnknownTypeReceived( VNumber user_id, qint32 raw_type )
{
  const PeerType key( user_id, raw_type );
  if( m_unknownReceived.contains( key ) )
    return false;
  m_unknownReceived.insert( key );
  return true;
}

bool UnknownTypeLedger::noteTypeRefused( VNumber user_id, qint32 raw_type )
{
  const PeerType key( user_id, raw_type );
  if( m_refused.contains( key ) )
    return false;
  m_refused.insert( key );
  return true;
}

bool UnknownTypeLedger::isTypeRefused( VNumber user_id, qint32 raw_type ) const
{
  return !m_refused.isEmpty() && m_refused.contains( PeerType( user_id, raw_type ) );
}

bool UnknownTypeLedger::isTypeWeSend( qint32 raw_type ) const
{
  return ( raw_type >= static_cast<qint32>( Message::Type::FirstParsedType ) && raw_type < static_cast<qint32>( Message::Type::NumMessageTypes ) )
         || m_typesSentForTest.contains( raw_type );
}

void UnknownTypeLedger::noteTypeSentForTest( qint32 raw_type )
{
  m_typesSentForTest.insert( raw_type );
}

bool UnknownTypeLedger::takeNudge() noexcept
{
  if( m_nudgeTaken )
    return false;
  m_nudgeTaken = true;
  return true;
}
