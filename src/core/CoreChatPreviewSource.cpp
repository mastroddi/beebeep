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
#include "CoreChatPreviewSource.h"

#include "Core.h"
#include "PluginHost.h"
#include "PluginInterface.h"

CoreChatPreviewSource::CoreChatPreviewSource( const Core& core ) noexcept
 : m_core( core )
{
}

User CoreChatPreviewSource::findUser( VNumber user_id ) const
{
  return m_core.userManager().findUser( user_id );
}

Group CoreChatPreviewSource::findGroupByUuid( const QUuid& group_uuid ) const
{
  return m_core.groupManager().findGroupByUuid( group_uuid );
}

std::optional<PluginManifest> CoreChatPreviewSource::findPluginManifest( const QString& plugin_id ) const
{
  const PluginInterface* plugin = m_core.pluginHost().findPlugin( plugin_id );
  if( plugin == nullptr )
    return std::nullopt;
  return plugin->manifest();
}

PluginSession CoreChatPreviewSource::findPluginSession( const QUuid& session_id ) const
{
  return m_core.pluginHost().session( session_id );
}
