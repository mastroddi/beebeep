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

#ifndef MM_FOREGROUNDSERVICEINTERFACE_H
#define MM_FOREGROUNDSERVICEINTERFACE_H

struct ForegroundServiceNotice;

/**
 * @class ForegroundServiceInterface
 * @brief What keeps BeeBEEP alive while it is not in front -- its network, and the microphone while a session needs it: a phone's foreground service.
 *
 * An owned interface: the platform's service has no seam a test could
 * hook, so one real adapter (AndroidForegroundService) and an in-memory
 * fake in the tests. **The adapter only does what it is told**;
 * SmartForegroundService decides whether, when and with which notice, and
 * every word it shows comes from there, translated. A press on the
 * notification's button comes back as the adapter's own signal.
 */
class ForegroundServiceInterface
{
public:
  ForegroundServiceInterface() = default;
  virtual ~ForegroundServiceInterface() = default;
  ForegroundServiceInterface( const ForegroundServiceInterface& ) = delete;
  ForegroundServiceInterface& operator=( const ForegroundServiceInterface& ) = delete;
  ForegroundServiceInterface( ForegroundServiceInterface&& ) = delete;
  ForegroundServiceInterface& operator=( ForegroundServiceInterface&& ) = delete;

  /**
   * @brief Starts the service with this notice, or shows it on the one running.
   *
   * @return False when the system refused it (no microphone permission for a notice with it, BeeBEEP not in front for a start): what ran before, if anything, runs on unchanged.
   */
  [[nodiscard]] virtual bool show( const ForegroundServiceNotice& notice ) = 0;
  /** @brief Stops the service and withdraws its notification; nothing when none runs. */
  virtual void stop() = 0;
};

#endif // MM_FOREGROUNDSERVICEINTERFACE_H
