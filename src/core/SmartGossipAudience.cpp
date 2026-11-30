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


#include "SmartGossipAudience.h"

bool SmartGossipAudience::isOwedEvent( const QSet<int>& subject_interfaces, const QSet<int>& recipient_interfaces )
{
  for( const int interface_index : subject_interfaces )
  {
    // Index 0 is "the OS did not say": two claims carrying it may come
    // from two different interfaces, so it proves nothing shared.
    if( interface_index != 0 && recipient_interfaces.contains( interface_index ) )
      return false;
  }
  return true;
}
