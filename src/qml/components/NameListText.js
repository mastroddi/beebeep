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

// People named in a sentence: "Alessandra", "Alessandra and Laura",
// "Alessandra, Laura and 3 others". One place for the chat's line about
// messages waiting and the "Not delivered" dialog, so the two never name
// people differently.

/** names (at most the first two are used) and how many more there are beyond them. */
function join( names, others )
{
  if( !names || names.length === 0 )
    return ""
  if( names.length === 1 && others === 0 )
    return names[ 0 ]
  if( names.length === 1 )
    //: A list of names; %n is the number of the rest.
    return qsTr( "%1 and %n other(s)", "", others ).arg( names[ 0 ] )
  if( others === 0 )
    return qsTr( "%1 and %2" ).arg( names[ 0 ] ).arg( names[ 1 ] )
  //: A list of names or networks; %n is the number of the rest.
  return qsTr( "%1, %2 and %n other(s)", "", others ).arg( names[ 0 ] ).arg( names[ 1 ] )
}

/** Every name of a list, the first two named and the rest counted. */
function joinAll( names )
{
  return join( names.slice( 0, 2 ), Math.max( 0, names.length - 2 ) )
}
