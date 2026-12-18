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

#ifndef MM_X11FULLSCREENPROBE_H
#define MM_X11FULLSCREENPROBE_H

#include <QLibrary>

#include <cstdint>

struct xcb_connection_t;

/**
 * @class X11FullScreenProbe
 * @brief Whether the window in use on an X11 desktop is full screen, as its window manager tells it: a film, a presentation, a game.
 *
 * Window managers keep a window that asks to stay on top above a
 * full-screen one too (xfwm4 does), so what stays on top by itself asks
 * here first. Two properties: the root's `_NET_ACTIVE_WINDOW`, then that
 * window's `_NET_WM_STATE`.
 *
 * **xcb found at run time, never linked**: Qt's own X11 plugin has it
 * loaded already, and BeeBEEP needs nothing else of it. Without it, on
 * Wayland, or where a window manager tells neither, the answer is false.
 *
 * **A round trip to the X server, so never while the session is locked**:
 * the server of a locked session leaves some requests unanswered until
 * the return. The caller sees to it.
 */
class X11FullScreenProbe
{
public:
  X11FullScreenProbe();

  [[nodiscard]] bool isFullScreenInFront() const;

private:
  // What these functions take and give, as xcb's stable interface lays it out.
  struct Cookie { unsigned int sequence; };
  struct AtomReply { uint8_t responseType; uint8_t pad; uint16_t sequence; uint32_t length; uint32_t atom; };
  struct PropertyReply { uint8_t responseType; uint8_t format; uint16_t sequence; uint32_t length; uint32_t type; uint32_t bytesAfter; uint32_t valueLength; uint8_t pad[ 12 ]; };
  struct Screen { uint32_t root; };
  struct ScreenIterator { Screen* data; int remaining; int index; };

  using InternAtom = Cookie (*)( xcb_connection_t*, uint8_t, uint16_t, const char* );
  using InternAtomReply = AtomReply* (*)( xcb_connection_t*, Cookie, void** );
  using GetProperty = Cookie (*)( xcb_connection_t*, uint8_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t );
  using GetPropertyReply = PropertyReply* (*)( xcb_connection_t*, Cookie, void** );
  using GetPropertyValue = void* (*)( const PropertyReply* );
  using GetSetup = const void* (*)( xcb_connection_t* );
  using RootsIterator = ScreenIterator (*)( const void* );

  [[nodiscard]] uint32_t atomOf( const char* name ) const;

  QLibrary m_xcb;
  xcb_connection_t* mp_connection{ nullptr }; // null: nothing can be asked
  InternAtom mp_internAtom{ nullptr };
  InternAtomReply mp_internAtomReply{ nullptr };
  GetProperty mp_getProperty{ nullptr };
  GetPropertyReply mp_getPropertyReply{ nullptr };
  GetPropertyValue mp_getPropertyValue{ nullptr };
  uint32_t m_root{ 0 };
  uint32_t m_activeWindow{ 0 };
  uint32_t m_state{ 0 };
  uint32_t m_fullScreen{ 0 };
};

#endif // MM_X11FULLSCREENPROBE_H
