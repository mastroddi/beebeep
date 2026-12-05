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

#ifndef MM_IDLEWATCHER_H
#define MM_IDLEWATCHER_H

#include <QObject>

class InputIdleProbe;

/**
 * @class IdleWatcher
 * @brief Decides whether this computer is left alone, for Core's Away: the one place that does.
 *
 * Idle while the minutes are not 0 and either the probe says nobody used
 * the computer for that long (or its screen is locked) or the session is
 * away from the screen (SessionActivityWatcher: locked, a screen saver,
 * another user). In use again at once at the probe's return, the session's
 * return or BeeBEEP becoming the active application. Every input is an
 * event, nothing polled. **Desktop only**: a phone builds none --
 * backgrounding is a phone's normal state.
 */
class IdleWatcher : public QObject
{
  Q_OBJECT

public:
  /**
   * @param probe The platform's input; outlives the watcher.
   * @param parent The QObject parent.
   */
  explicit IdleWatcher( InputIdleProbe& probe, QObject* parent = nullptr );

  /** @brief True while this computer counts as left alone. */
  [[nodiscard]] bool isIdle() const noexcept;

  /** @brief Core's awayAfterMinutes(): the probe's wait; 0 never idle. */
  void setAwayAfterMinutes( int minutes );

  /** @brief The session on the screen, or away from it (SessionActivityWatcher::sessionActivityChanged()). */
  void setSessionActive( bool active );

  /** @brief BeeBEEP made the active application, or no longer: made active, the person is here. */
  void setApplicationActive( bool active );

signals:
  /** @brief isIdle() changed: meant for Core::setOwnIdle(). */
  void idleChanged( bool idle );

private:
  /** @brief Recomputes isIdle() and tells a change. */
  void decide();

  InputIdleProbe& m_probe;
  int m_awayAfterMinutes{ 0 };
  bool m_sessionActive{ true };
  bool m_idle{ false };
};

#endif // MM_IDLEWATCHER_H
