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

#include "DialOutcome.h"

const char* dialOutcomeName( DialOutcome outcome ) noexcept
{
  switch( outcome )
  {
  case DialOutcome::Handshaked:        return "Handshaked";
  case DialOutcome::Refused:           return "Refused";
  case DialOutcome::Unreachable:       return "Unreachable";
  case DialOutcome::Timeout:           return "Timeout";
  case DialOutcome::ClosedBeforeHello: return "ClosedBeforeHello";
  case DialOutcome::NumDialOutcomes:   break;
  }
  return "Unknown";
}
