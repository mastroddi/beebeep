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


#include "ScreenShareVideoDetector.h"

ScreenShareVideoDetector::ScreenShareVideoDetector( int tiles_min, qint64 detect_msecs ) noexcept
  : m_tilesMin( tiles_min )
  , m_detectMsecs( detect_msecs )
{
}

void ScreenShareVideoDetector::reset() noexcept
{
  m_video = false;
  m_otherSideSinceMsecs = -1;
}

void ScreenShareVideoDetector::update( int moving_tiles, qint64 now_msecs ) noexcept
{
  const bool says_video = moving_tiles >= m_tilesMin;
  if( says_video == m_video )
  {
    m_otherSideSinceMsecs = -1;
    return;
  }
  if( m_otherSideSinceMsecs < 0 )
    m_otherSideSinceMsecs = now_msecs;
  if( now_msecs - m_otherSideSinceMsecs < m_detectMsecs )
    return;
  m_video = says_video;
  m_otherSideSinceMsecs = -1;
  if( m_video )
    ++m_switchesOn;
}
