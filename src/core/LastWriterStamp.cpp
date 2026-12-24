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


#include "LastWriterStamp.h"

QDateTime LastWriterStamp::next( const QDateTime& now, const QDateTime& known, const QDateTime& ceiling ) noexcept
{
  if( !known.isValid() || ( ceiling.isValid() && known > ceiling ) )
    return now; // nothing to beat: the first value this field ever had, or one no reader takes

  if( !now.isValid() )
    return known.addMSecs( 1 ); // no usable clock at all: still strictly newer than what it replaces

  // A comparison, never a subtraction: QDateTime compares the instants, so
  // a local-time now and a UTC known (both spellings exist across the
  // stamping sites) are still ordered correctly. addMSecs() keeps the known
  // value's own time spec, which is what whoever reads it back expects.
  return now > known ? now : known.addMSecs( 1 );
}
