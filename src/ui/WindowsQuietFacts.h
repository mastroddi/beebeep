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

#ifndef MM_WINDOWSQUIETFACTS_H
#define MM_WINDOWSQUIETFACTS_H

#include <QString>

/**
 * @struct WindowsQuietFacts
 * @brief What Windows says right now about the person's wish for quiet: plain facts, no verdict.
 *
 * Filled by a WindowsQuietReaderInterface (on Windows, three reads of the
 * system: the user notification state, the active Focus profile, the
 * session's lock), judged by SmartWindowsQuietJudge. **Deliberately
 * compiled on every desktop platform**: only the Windows reader fills one,
 * but the judge and its tests run everywhere, on facts a test writes by
 * hand.
 */
struct WindowsQuietFacts
{
  /**
   * @enum NotificationState
   * @brief `SHQueryUserNotificationState()`'s answer, with Windows' own numbers; Unread when the call failed.
   */
  enum class NotificationState
  {
    Unread = 0,
    NotPresent = 1,           /**< `QUNS_NOT_PRESENT`: the screen locked, the screen saver, the display off. */
    Busy = 2,                 /**< `QUNS_BUSY`: an application in full screen (a video, a game, a slide show). */
    RunningD3dFullScreen = 3, /**< `QUNS_RUNNING_D3D_FULL_SCREEN`: an exclusive Direct3D full screen. */
    PresentationMode = 4,     /**< `QUNS_PRESENTATION_MODE`: the person turned presentation settings on. */
    AcceptsNotifications = 5, /**< `QUNS_ACCEPTS_NOTIFICATIONS`: nothing in the way. */
    QuietTime = 6,            /**< `QUNS_QUIET_TIME`: the first hour after a new account's first sign-in. */
    App = 7                   /**< `QUNS_APP`: a Windows 8 full-screen app in front. */
  };

  /**
   * @enum FocusProfile
   * @brief The Focus profile in force, from the end of its id (`Microsoft.QuietHoursProfile.<name>`).
   */
  enum class FocusProfile
  {
    Unread = 0,       /**< The profile could not be read (the system object refused, or not Windows). */
    Unrestricted = 1, /**< Nothing held back. */
    PriorityOnly = 2, /**< "Do not disturb", a Focus session: only the allowed apps' banners. */
    AlarmsOnly = 3,   /**< Only alarms: Windows' own rule while an app is in full screen. */
    Unknown = 4       /**< Read, but none of the three: a newer Windows' profile. */
  };

  NotificationState notificationState{ NotificationState::Unread };
  FocusProfile activeProfile{ FocusProfile::Unread };
  bool allowedByProfile{ false }; /**< Our AppUserModelID is among the active priority profile's allowed apps. */
  bool sessionLocked{ false };

  /**
   * @brief The profile a Focus profile id names, matched on its last part and ignoring case.
   *
   * "Microsoft.QuietHoursProfile.PriorityOnly" -> PriorityOnly; an id of
   * none of the three -> Unknown, an empty one included.
   */
  [[nodiscard]] static FocusProfile focusProfileFromId( const QString& profile_id );

  /** @brief One line for the log: every fact by name. */
  [[nodiscard]] QString summary() const;
};

#endif // MM_WINDOWSQUIETFACTS_H
