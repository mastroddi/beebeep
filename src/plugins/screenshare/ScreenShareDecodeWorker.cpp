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


#include "ScreenShareDecodeWorker.h"

ScreenShareDecodeWorker::ScreenShareDecodeWorker( qint64 cache_bytes, QObject* parent )
  : QObject( parent )
  , m_canvas( cache_bytes )
{
}

void ScreenShareDecodeWorker::apply( const ScreenShareFramePayload& part )
{
  if( part.hasFlag( ScreenShareFramePayload::Keyframe ) && part.partIndex() == 0 )
    m_broken = false;
  if( !m_broken )
  {
    QString reason;
    if( !m_canvas.apply( part, &reason ) )
    {
      m_broken = true;
      emit partFailed( part.frameSeq(), reason );
    }
  }
  if( part.hasFlag( ScreenShareFramePayload::LastPart ) )
  {
    // A copy, not the canvas's own image: the next part writes into the canvas, never into what was handed out.
    emit frameDone( part.frameSeq(), !m_broken, m_canvas.image().copy(), m_canvas.cursorPosition(), m_canvas.cursorShape(), m_canvas.cursorHotSpot(),
                    m_canvas.cacheHits(), m_canvas.cachedTiles(), m_canvas.operationsApplied() );
  }
}
