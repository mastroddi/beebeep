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

#ifndef MM_SESSIONACTIVITYPROBE_H
#define MM_SESSIONACTIVITYPROBE_H

#include <QObject>
#include <QString>

/**
 * @class SessionActivityProbe
 * @brief One question to the system: is the person's desktop session the one on the screen now?
 *
 * Inactive while the session is locked, while a screen saver runs or
 * while another session holds the screen (a switch to another user or
 * another console). An owned interface, since the platform services
 * behind the answer have no virtual seam a test double could hook into:
 * one real adapter per platform, an in-memory fake in the tests. **The
 * adapter only reports the fact**; SessionActivityWatcher decides what
 * the windows do about it. A platform with nothing to read has no adapter,
 * and its session counts as always active.
 */
class SessionActivityProbe : public QObject
{
  Q_OBJECT

public:
  using QObject::QObject;

  /** @brief True while the session is on the screen; true too until the system has answered. */
  [[nodiscard]] virtual bool isActive() const = 0;

  /** @brief The fact behind isActive()'s last change, one English word for the log and the console (e.g. "screenSaver"); empty before any change. */
  [[nodiscard]] virtual QString reason() const = 0;

  /**
   * @brief Whether isActive() is the system's answer yet, not the default of before it.
   *
   * **Deliberately its own question**: isActive() is true until the system
   * answers, so that nothing is hidden on a word never heard; a new window,
   * though, must not be made on that default -- on a session already away
   * its first GL request waits for good. True at once for a probe that
   * answers synchronously, which is every one but a bus's.
   */
  [[nodiscard]] virtual bool isSettled() const { return true; }

signals:
  /** @brief isActive() changed; reason() says why. */
  void activeChanged();

  /** @brief isSettled() turned true; emitted once, after any activeChanged() of the same answer. */
  void settled();

};

#endif // MM_SESSIONACTIVITYPROBE_H
