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

#ifndef MM_TRAYCLICKTARGET_H
#define MM_TRAYCLICKTARGET_H

#include "CoreTypes.h"

#include <QUuid>

/**
 * @class TrayClickTarget
 * @brief Which chat a click on a tray notification opens, when the click itself does not say which notification it was.
 *
 * `QSystemTrayIcon::messageClicked()` carries no id. Where the system
 * shows one balloon at a time (Mode::Replace: Qt's own balloon on Linux,
 * a new one taking the old one's place), the click is the last one's.
 * Where earlier ones stay listed and clickable (Mode::Stack: macOS's
 * notification centre, Windows' Action Center), the click may be any of
 * them, so the target is a chat only while every notification shown went
 * to that one chat; two chats or more, and the click opens the chat list
 * (chatId() is ID_INVALID) -- less precise, never another person's chat.
 * A notification about no chat (ID_INVALID: BeeBEEP still running in the
 * tray) counts as one more target too.
 *
 * **Deliberately never reset in Mode::Stack**, neither by a click nor by
 * the window coming to the front: the system keeps the old entries listed
 * after both, and a click on one of them must not open a newer chat. What
 * is kept is the first chat and whether another one came: nothing grows.
 */
class TrayClickTarget
{
public:
  /** @brief Whether the system shows one tray notification at a time or keeps earlier ones listed. */
  enum class Mode
  {
    Replace, /**< One at a time: a new notification takes the old one's place. */
    Stack    /**< Earlier ones stay listed and clickable. */
  };

  explicit TrayClickTarget( Mode mode ) noexcept;

  /** @brief A notification for chat_id, about message_uuid, was just shown. */
  void shown( VNumber chat_id, const QUuid& message_uuid );

  [[nodiscard]] Mode mode() const noexcept;
  /** @brief The chat a click opens; ID_INVALID for the chat list (nothing shown, or, in Mode::Stack, two chats or more). */
  [[nodiscard]] VNumber chatId() const noexcept;
  /** @brief The message a click shows in chatId(): the last one shown there; null with no chat. */
  [[nodiscard]] QUuid messageUuid() const;

private:
  Mode m_mode;
  VNumber m_chatId{ ID_INVALID };
  QUuid m_messageUuid;
  bool m_anyShown{ false };
  bool m_moreThanOneChat{ false }; // Mode::Stack: a notification for another chat, or for none, came after the first
};

#endif // MM_TRAYCLICKTARGET_H
