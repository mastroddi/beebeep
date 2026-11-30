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

#ifndef MM_SMARTBLUETOOTHSCANWATCHDOG_H
#define MM_SMARTBLUETOOTHSCANWATCHDOG_H

#include <QtGlobal>

/**
 * @class SmartBluetoothScanWatchdog
 * @brief Tells a dead scan: one that should be listening and has heard nothing, from any device, for too long.
 *
 * A scan can stop on the air while the platform's agent still calls itself
 * active, with no error and no end: Android's with the adapter off, and
 * Linux's, likely, after BlueZ paused the scan for a dial and refused the
 * restart Qt asked for once. Nothing tells the application, and the
 * listening windows that follow take the agent at its word. **Deliberately
 * no cause needed**: around a device that listens, something advertises
 * -- a phone, a watch, a television -- so a long silence while listening is
 * itself the sign, and starting the scan again is cheap where it was not
 * dead.
 *
 * **Only the listening time counts**: the silence adds up across the
 * duty cycle's windows, never during its rests, and anything heard starts
 * it again. A limit of 0 turns the watchdog off.
 *
 * **Pure**: the caller passes the times (a monotonic clock, in ms) and
 * asks isDead() when msecsUntilDead() said.
 */
class SmartBluetoothScanWatchdog
{
public:
  /** @brief The silence, while listening, after which the scan is dead; 0 never. */
  void setSilenceLimitMsecs( qint64 limit_msecs ) noexcept;
  /** @brief The scan listens from now_msecs; nothing if it listened already. */
  void listeningStarted( qint64 now_msecs ) noexcept;
  /** @brief The scan rests from now_msecs: the silence so far is kept for the next window. */
  void listeningStopped( qint64 now_msecs ) noexcept;
  /** @brief The scan heard something at now_msecs: the silence starts again, and the next restart is a first one. */
  void heard( qint64 now_msecs ) noexcept;
  /** @brief The scan was started again at now_msecs: a silence from zero, listening. */
  void restarted( qint64 now_msecs ) noexcept;

  /**
   * @brief Whether a restart now repeats one with nothing heard since: in a room where nothing advertises, every limit.
   *
   * **Deliberately for the log alone**: the first restart of a silence is worth a warning, its repeats a debug line --
   * one warning a minute all night says nothing the first did not. The restart itself happens either way.
   */
  [[nodiscard]] bool repeatsARestart() const noexcept { return m_restartedSinceHeard; }

  [[nodiscard]] bool isListening() const noexcept { return m_isListening; }
  /** @brief Whether the scan, listening, has been silent for the limit at now_msecs. */
  [[nodiscard]] bool isDead( qint64 now_msecs ) const noexcept;
  /** @brief How long from now_msecs until it is dead if nothing is heard: 0 when it is, -1 while resting or with the watchdog off. */
  [[nodiscard]] qint64 msecsUntilDead( qint64 now_msecs ) const noexcept;

private:
  /** @brief The silence while listening, up to now_msecs. */
  [[nodiscard]] qint64 silenceMsecs( qint64 now_msecs ) const noexcept;

  qint64 m_limitMsecs = 0;
  bool m_isListening = false;
  qint64 m_silenceBeforeMsecs = 0; /**< The silence of the windows before this one, since the last thing heard. */
  qint64 m_silentSinceMsecs = 0;   /**< While listening: when this window's silence began. */
  bool m_restartedSinceHeard = false; /**< restarted() with nothing heard() since. */
};

#endif // MM_SMARTBLUETOOTHSCANWATCHDOG_H
