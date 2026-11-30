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

#include "BluetoothWriteProof.h"
#include "BluetoothDefaults.h"

#include <algorithm>

namespace
{

constexpr int c_attWriteHeaderBytes = 3;

} // anonymous namespace

bool BluetoothWriteProof::noteWrite( qsizetype value_size ) noexcept
{
  const qsizetype value_bytes = std::min<qsizetype>( value_size, BluetoothDefaults::c_maxAttributeValueLength );
  if( value_bytes <= 0 )
    return false;
  const int proved = static_cast<int>( value_bytes ) + c_attWriteHeaderBytes;
  if( proved <= m_mtu )
    return false;
  m_mtu = proved;
  return true;
}

int BluetoothWriteProof::linkMtu( int platform_mtu ) const noexcept
{
  if( platform_mtu > 0 || m_mtu <= 0 )
    return platform_mtu;
  return m_mtu;
}
