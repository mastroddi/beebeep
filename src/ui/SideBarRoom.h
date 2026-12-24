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
#ifndef MM_SIDEBARROOM_H
#define MM_SIDEBARROOM_H

/**
 * @struct SideBarRoom
 * @brief What a window's side bar has room for, from top to bottom: the bee, the tabs, the Archive's and BEEP's icons.
 *
 * **Deliberately a function of the height and of how many icons are
 * wanted**, never of what was laid out: the same window always gets the
 * same bar, and nothing it decides comes back to it.
 *
 * In a low window the bee gives up its place first, the icons last; they go
 * back to the chat list **together**, so a place is never split in two.
 */
struct SideBarRoom
{
  /** The bar's margin at its top and at its bottom. */
  static constexpr int c_margin = 12;
  /** The bee and the gap under it. */
  static constexpr int c_bee = 40 + 16;

  bool showsBee = true;   /**< The bee on top has its place. */
  bool showsIcons = true; /**< The wanted icons have theirs, all of them. */

  /**
   * @param height The bar's, the safe area left out.
   * @param tab_height One tab's, an icon's too.
   * @param tab_count The tabs the bar always shows, its foot's included.
   * @param icon_count The icons wanted: 0, 1 or 2.
   */
  [[nodiscard]] static constexpr SideBarRoom of( int height, int tab_height, int tab_count, int icon_count ) noexcept
  {
    const int icons = icon_count > 0 ? icon_count : 0;
    const bool shows_icons = height >= 2 * c_margin + ( tab_count + icons ) * tab_height;
    const int shown = tab_count + ( shows_icons ? icons : 0 );
    return { height >= 2 * c_margin + c_bee + shown * tab_height, shows_icons };
  }
};

#endif // MM_SIDEBARROOM_H
