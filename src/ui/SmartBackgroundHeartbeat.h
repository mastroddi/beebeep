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

#ifndef MM_SMARTBACKGROUNDHEARTBEAT_H
#define MM_SMARTBACKGROUNDHEARTBEAT_H

#include <QObject>

/**
 * @class SmartBackgroundHeartbeat
 * @brief Decides whether a phone app's shared heartbeat runs: in front always, in the background only while something keeps the process alive.
 *
 * The heartbeat drives everything that waits for a tick -- the outbox's
 * drain (a read receipt, a fan-out, every retry), the keepalives, the
 * announces. **Paused in the background unless kept alive**: without a
 * foreground service a phone gives a background app no reliable time, and
 * the heartbeat would only fight it for network access; **with one** (on
 * Android, "Run in the background" or a call needing the microphone) the
 * process is kept running for exactly this work, and a paused heartbeat
 * held every read receipt until BeeBEEP was opened again. iOS has no
 * foreground service: nothing ever calls setKeptAlive() there.
 *
 * **Both ways while in the background**: a service started there (a call)
 * restarts the heartbeat, one stopped there (the call's end with the
 * preference off) pauses it.
 *
 * Facts in (setInFront(), setKeptAlive()), one verdict out
 * (runningChanged()): the caller pauses or resumes the heartbeat, and
 * reopens what the system may have taken on a return to front -- nothing
 * here knows the platform. A desktop never asks it: a desktop messenger
 * keeps working while minimized.
 */
class SmartBackgroundHeartbeat : public QObject
{
  Q_OBJECT
public:
  explicit SmartBackgroundHeartbeat( QObject* parent = nullptr );

  /** @brief Whether BeeBEEP is in front (active or inactive) or in the background (hidden or suspended). */
  void setInFront( bool in_front );
  /** @brief Whether something keeps the process alive in the background: a phone's foreground service running. */
  void setKeptAlive( bool kept_alive );

  /** @brief The verdict now: true while the heartbeat should run. */
  [[nodiscard]] bool isRunning() const noexcept;

signals:
  /** @brief The verdict changed: resume the heartbeat (true) or pause it (false). */
  void runningChanged( bool running );

private:
  /** @brief Recomputes the verdict and tells it when it changed. */
  void reconsider();

  bool m_inFront = true;
  bool m_keptAlive = false;
  bool m_running = true;
};

#endif // MM_SMARTBACKGROUNDHEARTBEAT_H
