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

#ifndef MM_SMARTSENDCLASS_H
#define MM_SMARTSENDCLASS_H

#include "Message.h"
#include "SendPriority.h"

#include <QString>

#include <optional>

/**
 * @class SmartSendClass
 * @brief Decides which of a link's send queues a frame waits in, from its Message::Type alone.
 *
 * The send scheduler's rule: a chat message must never wait behind a
 * file transfer's window. The transport already knows every frame's
 * type (ConnectionSocket::sendData() peeks it before compressing and
 * encrypting), so the class is decided here, below Core, and no caller
 * says anything new.
 *
 * **Fence, and why it has a name of its own**: LinkRetire and
 * LinkRetireAck promise the peer that "every frame sent on this link
 * before me has arrived" (the proposer's Bye follows the ack). A fence
 * therefore waits at the tail of the Bulk queue and leaves only once
 * every queue ahead of it is empty -- nothing queued before it, in any
 * class, is ever overtaken by it. A new control that semantically
 * *follows* a bulk stream (it presumes the chunks arrived) belongs
 * here too; the file transfer has none today -- completion is the
 * receiver's own final ack, and a Cancel or Pause overtaking queued
 * chunks is harmless (the receiver ignores chunks for a transfer no
 * longer active).
 *
 * **Media**: Message::Type::LiveChannelFrame, a live session's frame on
 * LiveChannel's TCP fallback, classed by its type like everything else.
 *
 * **The plugin's hint**: a PluginData is Control by its type, but a
 * plugin states a SendPriority for each datum (PluginHostInterface::
 * send()), and hintFor() turns Media and Bulk into an in-process hint
 * that rides the outbox entry down to the link, never the wire.
 * classFor() honours it only for PluginData and only to lower: a screen's
 * frame waits in Media, behind chat and ahead of file chunks, so a
 * keyframe never holds a chat message. **Bulk is honoured too**, not only
 * Media: it is just as safe (it can only lower), and a plugin moving a
 * large thing nobody waits for -- a game's assets, a share's background
 * refresh -- would otherwise stand in Control with the chat. Rejected:
 * Media alone, which would leave Bulk a word the plugin may say and the
 * host silently ignores. A relayed PluginData keeps no hint: the
 * envelope travels as Relay, Control on every hop.
 */
class SmartSendClass
{
public:
  /**
   * @enum Class
   * @brief A link's send queues, in the order they are served. Never on the wire.
   */
  enum class Class : quint8 {
    Control = 0, /**< Chat, acks, requests, keepalives -- everything that is small and waited for; always served first. */
    Media = 1,   /**< Live media, LiveChannelFrame: after Control, before Bulk, with Bulk's share kept -- LinkSendQueue. */
    Bulk = 2,    /**< File chunks: whatever is left of the link. */
    Fence = 3,   /**< Queued with Bulk, at its tail, and served only once every other queue is empty -- see the class comment. */
    NumClasses
  };

  /** @brief The class a frame of message_type waits in. */
  [[nodiscard]] static Class classOf( Message::Type message_type ) noexcept;
  /**
   * @brief classOf(), with a sender's in-process hint considered: only Media or Bulk, only for PluginData.
   *
   * **A hint only ever lowers**: Control -> Media or Bulk for a plugin's
   * traffic. Anything else asked for is ignored, so no caller can put a
   * frame ahead of chat or out of a fence's order.
   */
  [[nodiscard]] static Class classFor( Message::Type message_type, std::optional<Class> hint ) noexcept;
  /** @brief The hint a plugin's priority asks for: Media and Bulk lower, Control and Chat ask for nothing (a PluginData is Control already). */
  [[nodiscard]] static std::optional<Class> hintFor( SendPriority priority ) noexcept;
  /** @brief "control", "media", "bulk", "fence" -- the names network_stats and the logs use. */
  [[nodiscard]] static QString name( Class send_class );
};

#endif // MM_SMARTSENDCLASS_H
