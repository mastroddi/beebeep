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


#ifndef MM_SENDPRIORITY_H
#define MM_SENDPRIORITY_H

#include <QtGlobal>

/**
 * @brief What a message is to the link's send scheduler: control and chat above media above bulk.
 *
 * Carried by PluginHostInterface::send() so that a plugin states it.
 * Media and Bulk lower the datum in the link's send scheduler -- behind
 * chat, and Bulk behind Media too -- while Control and Chat leave it
 * where every PluginData waits, with the chat (SmartSendClass::hintFor()).
 * Local, never on the wire, and not kept across a restart: a Durable
 * datum reloaded from the plugin outbox goes as Chat.
 */
enum class SendPriority : quint8
{
  Control = 0, /**< Session control, receipts: never waits behind anything. */
  Chat = 1,    /**< A move, a play, a chat message. */
  Media = 2,   /**< A live frame on the TCP fallback: late is useless. */
  Bulk = 3,    /**< File chunks: whatever bandwidth is left. */
  NumSendPriorities
};

#endif // MM_SENDPRIORITY_H
