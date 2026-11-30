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

#ifndef MM_CHATACTIVITY_H
#define MM_CHATACTIVITY_H

#include <QMetaType>

/**
 * @enum ChatActivity
 * @brief What a chat member is doing right now that the others see in the conversation header.
 *
 * Carried on the wire by TypingIndicatorPayload, so explicit,
 * append-only numeric values and a NumChatActivities sentinel for
 * range-checking an untrusted value. Idle is the "stopped" notice.
 */
enum class ChatActivity : quint8 {
  Idle           = 0, /**< Not composing anything any more -- clears the sender's entry. */
  Typing         = 1, /**< Writing a text message. */
  RecordingVoice = 2, /**< Recording a voice note; stops with the recording, never covering the preview before sending. */
  NumChatActivities   /**< Sentinel one past the last real activity; never itself a real value. */
};

Q_DECLARE_METATYPE( ChatActivity )

#endif // MM_CHATACTIVITY_H
