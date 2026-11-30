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

#include "PluginGuiPartLink.h"

#include "CoreClient.h"
#include "PluginSessionMirror.h"

PluginGuiPartLink::PluginGuiPartLink( CoreClient& client, const QUuid& session_id, PluginSessionMirror* mirror )
  : m_client( client ),
    m_sessionId( session_id ),
    mp_mirror( mirror )
{
}

QObject* PluginGuiPartLink::state() const
{
  return mp_mirror.data();
}

void PluginGuiPartLink::sendToSession( const QVariant& value )
{
  m_client.sendToSession( m_sessionId, value );
}

void PluginGuiPartLink::setSessionMessageReceiver( std::function<void( const QVariant& )> receiver )
{
  m_receiver = std::move( receiver );
}

void PluginGuiPartLink::deliver( const QVariant& value ) const
{
  if( m_receiver )
    m_receiver( value );
}
