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

#ifndef MM_SMARTWINDOWSQUIETJUDGE_H
#define MM_SMARTWINDOWSQUIETJUDGE_H

#include "WindowsQuietFacts.h"

/**
 * @class SmartWindowsQuietJudge
 * @brief Decides from Windows' facts whether BeeBEEP may make a sound now.
 *
 * **Decides, never reads**: a WindowsQuietReaderInterface states the facts.
 * Pure and compiled on every desktop platform, so each state below is a
 * test row anywhere.
 *
 * **Quiet when any of these holds**:
 * - the notification state is NotPresent (locked, screen saver, display
 *   off), Busy (an app in full screen), RunningD3dFullScreen or
 *   PresentationMode -- the states in which Windows holds its own banners
 *   back;
 * - the active Focus profile is AlarmsOnly, or PriorityOnly without
 *   BeeBEEP among its allowed apps ("Do not disturb", a Focus session);
 * - the session is locked: Windows silences its own notification sound
 *   then, but a sound BeeBEEP plays itself would still be heard.
 *
 * **The active profile, not the one the person picked**: a Focus session
 * and Windows' full-screen rule change only the active one, while the
 * person's own choice stays Unrestricted. **Nothing read is not quiet**:
 * an Unread or Unknown fact leaves the decision to the others, so a
 * system that cannot be read beeps rather than going mute for ever.
 * QuietTime and App are not quiet: Windows shows banners then.
 */
class SmartWindowsQuietJudge
{
public:
  SmartWindowsQuietJudge() = delete;

  /** @brief True when these facts ask for no sound. */
  [[nodiscard]] static bool isQuiet( const WindowsQuietFacts& facts ) noexcept;

  /** @brief Whether nobody can be looking: the session locked, or Windows' "not present" (locked, the screen saver, another user's session). */
  [[nodiscard]] static bool isPersonAway( const WindowsQuietFacts& facts ) noexcept;
};

#endif // MM_SMARTWINDOWSQUIETJUDGE_H
