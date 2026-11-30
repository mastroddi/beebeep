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

#ifndef MM_SMARTINFRONTJUDGE_H
#define MM_SMARTINFRONTJUDGE_H

#include <Qt>

/**
 * @class SmartInFrontJudge
 * @brief Decides from a phone app's state changes when BeeBEEP goes to the background and when it comes back in front.
 *
 * Fed every Qt::ApplicationState in order, it answers with the step that
 * state makes, if any: the caller pauses or reopens what a return needs.
 * Pure and compiled everywhere, so each sequence a phone was seen to
 * deliver is a test row on any desktop.
 *
 * **Only Active brings it back**: Hidden or Suspended send it to the
 * background, and Inactive leaves it where it was. Inactive is a half
 * state on both phones -- in front behind the notification shade or iOS's
 * Control Center, on the way out after HOME, on the way back before
 * Active -- and Android also delivers it right after Suspended when the
 * screen is turned off with BeeBEEP in front (the window stopped, then its
 * surface released). Taken as a return, that screen-off reopened the
 * listening sockets, searched the LAN and kept Bluetooth on the air for
 * the whole sleep; both phones end a real return on Active.
 */
class SmartInFrontJudge
{
public:
  /** @brief What one state change means. */
  enum class Step
  {
    Stays,        ///< Still where it was: in front, or in the background.
    GoesToBack,   ///< It has just left the front.
    ComesToFront  ///< It has just come back in front.
  };

  /** @brief Takes the next state the application reports and says which step it makes. */
  [[nodiscard]] Step judge( Qt::ApplicationState state ) noexcept;
  /** @brief Whether BeeBEEP is in front now; an app starts in front. */
  [[nodiscard]] bool isInFront() const noexcept;

private:
  bool m_inFront = true;
};

#endif // MM_SMARTINFRONTJUDGE_H
