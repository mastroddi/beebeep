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

#ifndef MM_TYPINGINDICATORPAYLOAD_H
#define MM_TYPINGINDICATORPAYLOAD_H

#include "ChatActivity.h"

#include <QByteArray>
#include <QUuid>

/**
 * @class TypingIndicatorPayload
 * @brief Network payload carried by a Message::Type::TypingIndicator message: "in this chat I am now doing this".
 *
 * **A real payload class since format 2**: format 1 was a free
 * packTypingIndicator()/unpackTypingIndicator() pair carrying a bare
 * "is typing" bool, with no version byte, on the stated condition that
 * it would become a class the day it needed another field. Recording a
 * voice note is that field -- the bool became a ChatActivity. A peer
 * still on format 1 fails to decode this, dropped without closing the
 * connection (pre-release, no compatibility kept).
 */
class TypingIndicatorPayload
{
public:
  /** @brief Constructs an Idle notice for a private chat. */
  TypingIndicatorPayload() = default;

  /**
   * @param group_uuid The target CustomGroup's privateUuid(); a null QUuid for a private 1-to-1 chat -- same convention ChatMessagePayload::groupUuid() uses. The sender is never part of the payload: the connection it arrived on establishes that.
   * @param activity What the sender is now doing there; Idle for "stopped".
   */
  explicit TypingIndicatorPayload( const QUuid& group_uuid, ChatActivity activity );

  /** @brief The target chat's uuid; null for a private chat. */
  [[nodiscard]] inline const QUuid& groupUuid() const noexcept;

  /** @brief What the sender is now doing in that chat. */
  [[nodiscard]] inline ChatActivity activity() const noexcept;

  /**
   * @brief Serializes this payload into its binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag, false if the buffer is malformed, or of a format older than this reader's floor; an activity past NumChatActivities (a newer build's) reads as Typing.
   * @return The reconstructed payload; default-constructed on failure.
   */
  [[nodiscard]] static TypingIndicatorPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_groupUuid;
  ChatActivity m_activity{ ChatActivity::Idle };

};

inline const QUuid& TypingIndicatorPayload::groupUuid() const noexcept { return m_groupUuid; }
inline ChatActivity TypingIndicatorPayload::activity() const noexcept { return m_activity; }

#endif // MM_TYPINGINDICATORPAYLOAD_H
