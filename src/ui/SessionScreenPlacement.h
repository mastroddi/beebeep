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


#ifndef MM_SESSIONSCREENPLACEMENT_H
#define MM_SESSIONSCREENPLACEMENT_H

#include <QString>
#include <QtGlobal>

/**
 * @class SessionScreenPlacement
 * @brief Where a plugin session's screen goes: over its chat in the screen stack, in a window of its own, or -- a mini-app on a phone -- in the stack around a web view a window-level host keeps.
 *
 * **The page outlives its screen while the session lives** (as Telegram does with a mini app): on a desktop a bundle's page in a web
 * view gets a window of its own, which stays while the person chats in the main one; on a phone the web view belongs to a host in the
 * window and the screen only borrows it, so a Back never closes the page. A page in the system browser lives in the browser's own
 * window already: its screen (what to do if it was closed) stays in the chat column. A native plugin asks for its own window through
 * its manifest (a call, a screen share), as before. One rule, so the QML states facts and never decides.
 */
class SessionScreenPlacement
{
public:
  /** @brief Explicit values: QML compares the names placementName() gives, never the numbers. */
  enum class Placement : quint8
  {
    Stack = 0,  /**< Over its chat, in the Chats tab's right column. */
    Window = 1, /**< A window of its own (desktop; a manifest's own wish). */
    Host = 2    /**< In the stack, around the web view a window-level host keeps for the session (phones). */
  };

  /**
   * @param phone Android or iOS (isPhone()).
   * @param is_bundle The session's plugin is a mini-app bundle.
   * @param web_view_in_use The page goes in a web view here (not the system browser).
   * @param own_window_asked The manifest's `sessionScreenInOwnWindow`.
   */
  [[nodiscard]] static Placement place( bool phone, bool is_bundle, bool web_view_in_use, bool own_window_asked ) noexcept;

  /** @brief "stack", "window" or "host": what QML reads. */
  [[nodiscard]] static QString placementName( Placement placement );

  /**
   * @brief True on Android and iOS. **And in a Debug build when `BEEBEEP_DEBUG_PHONE_SESSION_SCREENS` is set**, so the phone's host
   * and its bar can be checked on a desktop (a Release build ignores it).
   */
  [[nodiscard]] static bool isPhone();
};

#endif // MM_SESSIONSCREENPLACEMENT_H
