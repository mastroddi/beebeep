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


#include "OfficeOffer.h"

OfficeOffer::Offer OfficeOffer::offer( const Facts& facts ) noexcept
{
  const OfficeSwitches::Facts& switches = facts.switches;
  if( switches.locked || !facts.nobodyOnline )
    return None;

  // What the person's switches put in use, the rc's circles left out: neither switch takes those away.
  const bool password_in_use = facts.passwordSaved && OfficeSwitches::passwordApplies( switches );
  const bool own_circles_in_use = facts.circlesNamed && !switches.circlesByRc && OfficeSwitches::circlesApply( switches );
  if( ( password_in_use && facts.otherPasswordHeard ) || ( own_circles_in_use && facts.peersOutOfSight ) )
    return TurnOfficeOff;

  const bool circles_off = facts.circlesNamed && !switches.circlesByRc && !OfficeSwitches::circlesApply( switches );
  if( !OfficeSwitches::isEnabled( switches ) )
  {
    // Only what the master's on would bring back: each option's own switch as stored.
    const bool password_back = facts.passwordSaved && switches.usePassword && facts.ownPasswordHeard;
    const bool circles_back = circles_off && !switches.circlesPaused && facts.peersOutOfSight;
    return password_back || circles_back ? TurnOfficeOn : None;
  }
  return circles_off && switches.circlesPaused && facts.peersOutOfSight ? UseCirclesAgain : None;
}
