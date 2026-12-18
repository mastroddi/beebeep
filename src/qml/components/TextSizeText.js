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

.pragma library

// A step of BeeBEEP's text size in words, for the Appearance page's row and
// the page that chooses it. The key is ThemeController's ("Small",
// "Default", "Large", "Larger", "Largest"), smallest first.

/** The steps, smallest first. */
const steps = [ "Small", "Default", "Large", "Larger", "Largest" ]

/** The step's word. */
function title( step )
{
  switch( step )
  {
  //: How large BeeBEEP writes, beside the device's own text size: smaller than it.
  case "Small": return qsTr( "Small" )
  //: How large BeeBEEP writes: as the device's own text size. An adjective for a size, as "Small" and "Large" are.
  case "Default": return qsTr( "Default" )
  //: How large BeeBEEP writes: the first of three steps over the device's own text size.
  case "Large": return qsTr( "Large" )
  //: How large BeeBEEP writes: the second of three steps over the device's own text size, between "Large" and "Largest".
  case "Larger": return qsTr( "Larger" )
  //: How large BeeBEEP writes: the last and largest of three steps over the device's own text size.
  case "Largest": return qsTr( "Largest" )
  }
  return step
}
