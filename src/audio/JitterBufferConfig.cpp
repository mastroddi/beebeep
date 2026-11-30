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

#include "JitterBufferConfig.h"

#include <algorithm>

JitterBufferConfig JitterBufferConfig::clamped() const noexcept
{
  JitterBufferConfig config = *this;
  config.frameMsecs = std::clamp( frameMsecs, 10, 120 );
  config.minMsecs = std::clamp( minMsecs, c_lowestDelayMsecs, c_highestDelayMsecs );
  config.maxMsecs = std::clamp( maxMsecs, config.minMsecs, c_highestDelayMsecs );
  config.initialMsecs = std::clamp( initialMsecs, config.minMsecs, config.maxMsecs );
  config.windowFrames = std::clamp( windowFrames, 20, 1000 );
  config.lowerStepMsecs = std::clamp( lowerStepMsecs, 1, 100 );
  config.lowerAfterMsecs = std::clamp( lowerAfterMsecs, 100, 10000 );
  config.dropAboveMsecs = std::clamp( dropAboveMsecs, 0, c_highestDelayMsecs );
  config.dropAfterMsecs = std::clamp( dropAfterMsecs, 0, 10000 );
  config.maxConcealFrames = std::clamp( maxConcealFrames, 1, 50 );
  config.maxFrames = std::clamp( maxFrames, 10, 500 );
  config.clockJumpMsecs = std::clamp( clockJumpMsecs, 200, 60000 );
  return config;
}
