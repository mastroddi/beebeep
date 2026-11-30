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


#ifndef MM_PLUGINSESSIONSTATE_H
#define MM_PLUGINSESSIONSTATE_H

#include <QtGlobal>

/**
 * @brief Where a plugin session stands (one live session per plugin is Active at a time). Persisted as a number: explicit values, append-only.
 */
enum class PluginSessionState : quint8
{
  Inviting = 0,  /**< Invites sent, answers being collected; nothing runs anywhere yet. */
  Active = 1,    /**< Everybody agreed and the plugin is running with the session. */
  Suspended = 2, /**< Open but not running: the chess game whose next move comes on Thursday. */
  Ended = 3,     /**< Over, for good; the row is pruned by housekeeping after a while. */
  NumPluginSessionStates
};

#endif // MM_PLUGINSESSIONSTATE_H
