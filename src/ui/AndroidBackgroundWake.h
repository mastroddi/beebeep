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



#ifndef MM_ANDROIDBACKGROUNDWAKE_H
#define MM_ANDROIDBACKGROUNDWAKE_H

#include "WakeConfig.h"

#include <QObject>

#include <functional>

/**
 * @class AndroidBackgroundWake
 * @brief The periodic wake while BeeBEEP runs in the background on Android: the Java class BeeWake's alarm, and woke() for Core at each one.
 *
 * BeeWake arms an alarm while the foreground service runs, every
 * WakeConfig::backgroundWakeIntervalMsecs, and holds the CPU
 * backgroundWakeHoldMsecs at each; this hands it the numbers (at the
 * start and whenever they change: configure()) and posts its call back
 * to the wake's receiver (setWakeReceiver()); Main connects
 * Core::backgroundWakeSettled() to release(), which lets the CPU sleep
 * before the hold ends. One instance.
 *
 * **Deliberately posted straight to Core's side**, never through the GUI
 * thread: Android wakes BeeBEEP in the background, and a GUI thread that
 * is stalled must not hold the wake back.
 */
class AndroidBackgroundWake : public QObject
{
  Q_OBJECT
public:
  explicit AndroidBackgroundWake( QObject* parent = nullptr );
  ~AndroidBackgroundWake() override;

  /** @brief The interval and the hold to BeeWake: armed or cancelled at once while the service runs; an interval of 0 means no wake. */
  void configure( const WakeConfig& wake_config );

  /** @brief The wake's work settled: BeeWake releases its wake lock now rather than at the hold's end; nothing when no wake is open. */
  void release();

  /**
   * @brief What an alarm runs, and on whose thread: posted there from Android's thread at each wake.
   *
   * **The context is CoreServices**, built on Core's thread with the
   * services, so the wake reaches Core with the GUI thread out of the way.
   * **A wake before this is set is dropped** (logged): the first alarm
   * comes an interval after the service starts, and a start does that work
   * anyway; Java's own guard covers a wake before the native method exists.
   * @param context Clear it (nullptr) before context ends; the destructor clears it too.
   * @param act Run on context's thread at each wake; ignored when context is null.
   */
  void setWakeReceiver( QObject* context, std::function<void()> act );
};

#endif // MM_ANDROIDBACKGROUNDWAKE_H
