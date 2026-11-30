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


#ifndef MM_PLUGINPARTICIPANT_H
#define MM_PLUGINPARTICIPANT_H

#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @brief One participant of a plugin session as the plugin learns it: the user's uuid and display name, nothing more.
 *
 * A plugin learns only public information about the contacts the user
 * chose for this one session -- no contact list, no other chats, no
 * network addresses. **The real uuid, for now**: whether an alias valid
 * for one session should stand in for it is an open question.
 */
struct PluginParticipant
{
  QUuid userId;
  QString displayName;

  [[nodiscard]] bool operator==( const PluginParticipant& other ) const = default;
};

Q_DECLARE_METATYPE( PluginParticipant )

#endif // MM_PLUGINPARTICIPANT_H
