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

#include "SmartInFrontJudge.h"

SmartInFrontJudge::Step SmartInFrontJudge::judge( Qt::ApplicationState state ) noexcept
{
  bool in_front = m_inFront;
  if( state == Qt::ApplicationActive )
    in_front = true;
  else if( state == Qt::ApplicationHidden || state == Qt::ApplicationSuspended )
    in_front = false;
  if( in_front == m_inFront )
    return Step::Stays;
  m_inFront = in_front;
  return in_front ? Step::ComesToFront : Step::GoesToBack;
}

bool SmartInFrontJudge::isInFront() const noexcept
{
  return m_inFront;
}
