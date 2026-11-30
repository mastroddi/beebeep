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


#include "PendingSightTable.h"

void PendingSightTable::open( VNumber user_id, bool minted, qint64 deadline_msecs )
{
  if( m_entries.contains( user_id ) )
    return;

  Entry entry;
  entry.minted = minted;
  entry.deadlineMsecs = deadline_msecs;
  entry.openedOrder = m_nextOpenedOrder++;
  m_entries.insert( user_id, entry );
}

bool PendingSightTable::isWaiting( VNumber user_id ) const noexcept
{
  const auto it = m_entries.constFind( user_id );
  return it != m_entries.cend() && it->state == State::Waiting;
}

bool PendingSightTable::isMinted( VNumber user_id ) const noexcept
{
  const auto it = m_entries.constFind( user_id );
  return it != m_entries.cend() && it->minted;
}

bool PendingSightTable::isRefused( VNumber user_id ) const noexcept
{
  const auto it = m_entries.constFind( user_id );
  return it != m_entries.cend() && it->state == State::Refused;
}

void PendingSightTable::noteNetworkArrival( VNumber user_id, const NetworkArrival& arrival )
{
  const auto it = m_entries.find( user_id );
  if( it != m_entries.end() )
    it->network = arrival;
}

void PendingSightTable::noteBluetoothArrival( VNumber user_id )
{
  const auto it = m_entries.find( user_id );
  if( it != m_entries.end() )
    it->bluetooth = true;
}

bool PendingSightTable::takePreferencesToSend( VNumber user_id )
{
  const auto it = m_entries.find( user_id );
  if( it == m_entries.end() || it->state != State::Waiting || it->preferencesSent )
    return false;
  it->preferencesSent = true;
  return true;
}

PendingSightTable::Hold PendingSightTable::hold( VNumber user_id, const Message& message, qint64 message_bytes, qint64 bytes_per_peer_max, bool relayed,
                                                bool plaintext_relay )
{
  const auto it = m_entries.find( user_id );
  if( it == m_entries.end() || it->state != State::Waiting || it->held.size() >= c_maxHeldMessages )
    return Hold::Full;
  if( it->heldBytes + message_bytes > bytes_per_peer_max )
    return Hold::TooManyBytes;
  it->held.append( HeldMessage{ message, relayed, plaintext_relay } );
  it->heldBytes += message_bytes;
  m_heldBytes += message_bytes;
  return Hold::Held;
}

qint64 PendingSightTable::heldBytesOf( VNumber user_id ) const noexcept
{
  const auto it = m_entries.constFind( user_id );
  return it == m_entries.cend() ? 0 : it->heldBytes;
}

VNumber PendingSightTable::largestHolder() const noexcept
{
  VNumber largest = ID_INVALID;
  qint64 largest_bytes = 0;
  quint64 largest_order = 0;
  for( auto it = m_entries.cbegin(); it != m_entries.cend(); ++it )
  {
    if( it->state != State::Waiting || it->heldBytes <= 0 )
      continue;
    if( it->heldBytes > largest_bytes || ( it->heldBytes == largest_bytes && it->openedOrder < largest_order ) )
    {
      largest = it.key();
      largest_bytes = it->heldBytes;
      largest_order = it->openedOrder;
    }
  }
  return largest;
}

void PendingSightTable::dropHeld( Entry& entry ) noexcept
{
  m_heldBytes -= entry.heldBytes;
  entry.heldBytes = 0;
  entry.held.clear();
}

void PendingSightTable::refuse( VNumber user_id, LinkByeReason reason, qint64 deadline_msecs )
{
  const auto it = m_entries.find( user_id );
  if( it == m_entries.end() )
    return;
  it->state = State::Refused;
  it->refusal = reason;
  it->deadlineMsecs = deadline_msecs;
  dropHeld( *it );
}

std::optional<PendingSightTable::Entry> PendingSightTable::take( VNumber user_id )
{
  const auto it = m_entries.find( user_id );
  if( it == m_entries.end() )
    return std::nullopt;
  m_heldBytes -= it->heldBytes; // what it held leaves with it, delivered or not
  Entry entry = std::move( *it );
  m_entries.erase( it );
  return entry;
}

std::optional<PendingSightTable::Entry> PendingSightTable::noteTransportGone( VNumber user_id, bool bluetooth )
{
  const auto it = m_entries.find( user_id );
  if( it == m_entries.end() )
    return std::nullopt;

  if( bluetooth )
    it->bluetooth = false;
  else
    it->network.reset();

  if( it->bluetooth || it->network.has_value() )
    return std::nullopt;
  return take( user_id );
}

std::optional<PendingSightTable::Entry> PendingSightTable::entry( VNumber user_id ) const
{
  const auto it = m_entries.constFind( user_id );
  if( it == m_entries.cend() )
    return std::nullopt;
  return *it;
}

QList<VNumber> PendingSightTable::waiting() const
{
  QList<VNumber> result;
  for( auto it = m_entries.cbegin(); it != m_entries.cend(); ++it )
  {
    if( it->state == State::Waiting )
      result.append( it.key() );
  }
  return result;
}

QList<VNumber> PendingSightTable::due( qint64 now_msecs ) const
{
  QList<VNumber> result;
  for( auto it = m_entries.cbegin(); it != m_entries.cend(); ++it )
  {
    if( it->deadlineMsecs <= now_msecs )
      result.append( it.key() );
  }
  return result;
}
