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


#ifndef MM_OUTBOXENTRY_H
#define MM_OUTBOXENTRY_H

#include "Message.h"
#include "SmartSendClass.h"

#include <optional>

/**
 * @struct OutboxEntry
 * @brief One message waiting in the outbox, with the send class its sender asked for.
 *
 * **Deliberately beside the Message, not inside it**: Message is the wire
 * format and nothing else, while the hint is a local wish that must never
 * reach the wire -- it rides the queue with its message, so a message that
 * waits for a peer away for an hour still leaves in the class it was
 * posted with. Rejected: a field on Message (one more thing every copy
 * carries and every reader could mistake for wire data) and a hint given
 * only to an immediate send (lost the moment the message had to wait).
 */
struct OutboxEntry
{
  Message message;
  /** The sender's in-process class wish (SmartSendClass::classFor()); none for almost everything. */
  std::optional<SmartSendClass::Class> sendClassHint;
};

#endif // MM_OUTBOXENTRY_H
