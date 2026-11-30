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

#ifndef MM_TIPTEXT_H
#define MM_TIPTEXT_H

/**
 * @struct TipText
 * @brief One tip's words for one kind of device: its title and its text, English, marked for translation in the "Tips" context.
 *
 * A text may hold one key as %1, filled by the app with the key it really
 * has on this system (keyFor()): **deliberately never a key written in
 * words**, so a text cannot name a key the person's system or settings do
 * not have.
 */
struct TipText
{
  /** @brief Who reads it: everyone, a phone or tablet, a computer, or finer where a key or a menu differs. */
  enum class Platform
  {
    All,
    Mobile,
    Desktop,
    MacOs,
    WindowsLinux
  };

  /** @brief The key %1 stands for, if any. */
  enum class Key
  {
    None,
    Find,
    Hide
  };

  Platform platform = Platform::All;
  const char* title = nullptr; ///< QT_TRANSLATE_NOOP( "Tips", ... )
  const char* text = nullptr;  ///< QT_TRANSLATE_NOOP( "Tips", ... ), with ** around a word on screen
  Key key = Key::None;
};

#endif // MM_TIPTEXT_H
