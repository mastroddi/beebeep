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

#include "SmartWindowsQuietJudge.h"

bool SmartWindowsQuietJudge::isQuiet( const WindowsQuietFacts& facts ) noexcept
{
  switch( facts.notificationState )
  {
  case WindowsQuietFacts::NotificationState::NotPresent:
  case WindowsQuietFacts::NotificationState::Busy:
  case WindowsQuietFacts::NotificationState::RunningD3dFullScreen:
  case WindowsQuietFacts::NotificationState::PresentationMode:
    return true;
  case WindowsQuietFacts::NotificationState::Unread:
  case WindowsQuietFacts::NotificationState::AcceptsNotifications:
  case WindowsQuietFacts::NotificationState::QuietTime:
  case WindowsQuietFacts::NotificationState::App:
    break;
  }

  if( facts.activeProfile == WindowsQuietFacts::FocusProfile::AlarmsOnly )
    return true;
  if( facts.activeProfile == WindowsQuietFacts::FocusProfile::PriorityOnly && !facts.allowedByProfile )
    return true;

  return facts.sessionLocked;
}

bool SmartWindowsQuietJudge::isPersonAway( const WindowsQuietFacts& facts ) noexcept
{
  return facts.sessionLocked || facts.notificationState == WindowsQuietFacts::NotificationState::NotPresent;
}
