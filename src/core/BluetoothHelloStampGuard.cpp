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



#include "BluetoothHelloStampGuard.h"

#include <algorithm>
#include <utility>

void BluetoothHelloStampGuard::setAnswerable( const QHash<QByteArray, quint64>& records )
{
  QHash<QByteArray, quint64> next = records;
  for( auto it = next.begin(); it != next.end(); ++it )
    it.value() = std::max( it.value(), m_records.value( it.key(), 0 ) );
  m_records = std::move( next );
}

bool BluetoothHelloStampGuard::admit( const QByteArray& static_key, quint64 stamp )
{
  const auto it = m_records.find( static_key );
  if( it == m_records.end() || stamp <= it.value() )
    return false;
  it.value() = stamp;
  return true;
}
