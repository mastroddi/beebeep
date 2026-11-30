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

#ifndef MM_AUDIOPLAYOUTCONFIG_H
#define MM_AUDIOPLAYOUTCONFIG_H

#include <algorithm>

/**
 * @brief The numbers of an AudioPlayout: its tick, its ring, and how close to empty the ring may run.
 */
struct AudioPlayoutConfig
{
  int tickMsecs = 10;     ///< 5..20: the steady tick; each writes this much PCM into the ring (the processor's 10 ms chunk by default)
  int ringMsecs = 400;    ///< 100..2000: the ring's capacity -- the largest device batch it can serve, plus two ticks
  int marginMsecs = 5;    ///< 0..50: the least a device's pull should leave in the ring: its timing's slack against the tick's
  int windowMsecs = 2000; ///< 500..10000: how long every pull must find the ring long before one tick is skipped

  /** @brief The same numbers inside their bounds. */
  [[nodiscard]] AudioPlayoutConfig clamped() const noexcept
  {
    AudioPlayoutConfig config;
    config.tickMsecs = std::clamp( tickMsecs, 5, 20 );
    config.ringMsecs = std::clamp( ringMsecs, 100, 2000 );
    config.marginMsecs = std::clamp( marginMsecs, 0, 50 );
    config.windowMsecs = std::clamp( windowMsecs, 500, 10000 );
    return config;
  }
};

#endif // MM_AUDIOPLAYOUTCONFIG_H
