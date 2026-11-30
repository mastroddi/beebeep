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

#ifndef MM_FOREGROUNDSERVICENOTICE_H
#define MM_FOREGROUNDSERVICENOTICE_H

#include <QString>
#include <QUuid>

/**
 * @struct ForegroundServiceNotice
 * @brief What a phone's foreground service shows and holds: its ongoing notification's words, and whether it keeps the microphone too.
 *
 * Every word already translated (SmartForegroundService chooses them):
 * the adapter shows them as given and knows nothing of what runs.
 */
struct ForegroundServiceNotice
{
  bool withMicrophone = false; ///< A session that needs the microphone: the call's notification (Hang up), the service keeps the microphone too; false: BeeBEEP running in the background (Quit).
  QUuid sessionId;             ///< The call the notification's Hang up ends; null for BeeBEEP's own notice.
  QString title;               ///< Who the session is with ("Laura"), or BeeBEEP's own name.
  QString text;                ///< What runs ("Voice call in progress", "3 people online").
  QString actionText;          ///< The notification's one button: Hang up or Quit, where the system does not word it itself.
  QString channelName;         ///< The notification channel's name, as the system's settings list it.
  qint64 startedAtMsecs = 0;   ///< When the session started, milliseconds since the epoch: the notification's own timer counts from it; 0 for no timer.
  QString stoppedText;         ///< What the system's restart of the service says after BeeBEEP's process died -- it starts nothing, a tap opens BeeBEEP; kept by Android for that moment.

  [[nodiscard]] bool operator==( const ForegroundServiceNotice& ) const = default;
};

#endif // MM_FOREGROUNDSERVICENOTICE_H
