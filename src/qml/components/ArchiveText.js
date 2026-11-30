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

// What an archive of BeeBEEP 5.x says about itself in one line -- "6
// messages, March 2025 to June 2025" -- the same on its card in a chat, on
// a contact's or a group's screen and in the Archive list. The months are
// written in BeeBEEP's language (appController.languageLocale), as every
// date in words.

function period( first_at, last_at, locale )
{
  if( !first_at || isNaN( first_at.getTime() ) )
    return ""
  const first = first_at.toLocaleDateString( locale, "MMMM yyyy" )
  const last = last_at && !isNaN( last_at.getTime() ) ? last_at.toLocaleDateString( locale, "MMMM yyyy" ) : first
  return first === last ? first : qsTr( "%1 to %2" ).arg( first ).arg( last )
}

function summary( entry_count, first_at, last_at, locale )
{
  const count = qsTr( "%n message(s)", "", entry_count )
  const when = period( first_at, last_at, locale )
  return when.length > 0 ? count + ", " + when : count
}
