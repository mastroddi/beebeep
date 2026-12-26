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

#include <algorithm>

void PendingSightTable::open( const SightPeer& peer, bool minted, qint64 deadline_msecs )
{
  if( m_entries.contains( peer ) )
    return;

  Entry entry;
  entry.minted = minted;
  entry.deadlineMsecs = deadline_msecs;
  entry.openedOrder = m_nextOpenedOrder++;
  m_entries.insert( peer, entry );
  m_keysOf[ peer.userId ].append( peer.key );
}

bool PendingSightTable::isWaiting( const SightPeer& peer ) const noexcept
{
  const auto it = m_entries.constFind( peer );
  return it != m_entries.cend() && it->state == State::Waiting;
}

bool PendingSightTable::isMinted( const SightPeer& peer ) const noexcept
{
  const auto it = m_entries.constFind( peer );
  return it != m_entries.cend() && it->minted;
}

bool PendingSightTable::isRefused( const SightPeer& peer ) const noexcept
{
  const auto it = m_entries.constFind( peer );
  return it != m_entries.cend() && it->state == State::Refused;
}

void PendingSightTable::noteLinkToCome( const SightPeer& peer )
{
  const auto it = m_entries.find( peer );
  if( it != m_entries.end() )
    ++it->linksToCome;
}

void PendingSightTable::noteLinkUp( const SightPeer& peer )
{
  const auto it = m_entries.find( peer );
  if( it != m_entries.end() && it->linksToCome > 0 )
    --it->linksToCome;
}

void PendingSightTable::openAgain( const SightPeer& peer, const Entry& gone, qint64 deadline_msecs )
{
  if( m_entries.contains( peer ) )
    return;
  open( peer, gone.minted, deadline_msecs );
  m_entries[ peer ].linksToCome = gone.linksToCome;
}

void PendingSightTable::noteNetworkArrival( const SightPeer& peer, const NetworkArrival& arrival )
{
  const auto it = m_entries.find( peer );
  if( it != m_entries.end() )
    it->network = arrival;
}

void PendingSightTable::noteBluetoothArrival( const SightPeer& peer )
{
  const auto it = m_entries.find( peer );
  if( it != m_entries.end() )
    it->bluetooth = true;
}

bool PendingSightTable::takeDeclarationToSend( const SightPeer& peer )
{
  const auto it = m_entries.find( peer );
  if( it == m_entries.end() || it->state != State::Waiting || it->declarationSent )
    return false;
  it->declarationSent = true;
  return true;
}

PendingSightTable::Hold PendingSightTable::hold( const SightPeer& peer, const Message& message, qint64 message_bytes, qint64 bytes_per_peer_max, bool relayed,
                                                bool plaintext_relay )
{
  const auto it = m_entries.find( peer );
  if( it == m_entries.end() || it->state != State::Waiting || it->held.size() >= c_maxHeldMessages )
    return Hold::Full;
  if( it->heldBytes + message_bytes > bytes_per_peer_max )
    return Hold::TooManyBytes;
  it->held.append( HeldMessage{ message, relayed, plaintext_relay } );
  it->heldBytes += message_bytes;
  m_heldBytes += message_bytes;
  return Hold::Held;
}

qint64 PendingSightTable::heldBytesOf( const SightPeer& peer ) const noexcept
{
  const auto it = m_entries.constFind( peer );
  return it == m_entries.cend() ? 0 : it->heldBytes;
}

std::optional<SightPeer> PendingSightTable::largestHolder() const noexcept
{
  std::optional<SightPeer> largest;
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

void PendingSightTable::refuse( const SightPeer& peer, LinkByeReason reason, qint64 deadline_msecs )
{
  const auto it = m_entries.find( peer );
  if( it == m_entries.end() )
    return;
  it->state = State::Refused;
  it->refusal = reason;
  it->deadlineMsecs = deadline_msecs;
  dropHeld( *it );
}

std::optional<PendingSightTable::Entry> PendingSightTable::take( const SightPeer& peer )
{
  const auto it = m_entries.find( peer );
  if( it == m_entries.end() )
    return std::nullopt;
  m_heldBytes -= it->heldBytes; // what it held leaves with it, delivered or not
  Entry entry = std::move( *it );
  m_entries.erase( it );
  const auto keys = m_keysOf.find( peer.userId );
  if( keys != m_keysOf.end() )
  {
    keys->removeAll( peer.key );
    if( keys->isEmpty() )
      m_keysOf.erase( keys );
  }
  return entry;
}

bool PendingSightTable::isUserMinted( VNumber user_id ) const
{
  return std::ranges::any_of( m_keysOf.value( user_id ), [ this, user_id ]( const QByteArray& key ) { return isMinted( SightPeer{ user_id, key } ); } );
}

void PendingSightTable::setMinted( const SightPeer& peer, bool minted )
{
  const auto it = m_entries.find( peer );
  if( it != m_entries.end() )
    it->minted = minted;
}

void PendingSightTable::rekey( const SightPeer& peer, const QByteArray& new_key )
{
  const SightPeer renamed{ peer.userId, new_key };
  if( peer == renamed || !m_entries.contains( peer ) || m_entries.contains( renamed ) )
    return;
  const SightPeer old = peer;
  m_entries.insert( renamed, m_entries.take( old ) );
  QList<QByteArray>& keys = m_keysOf[ old.userId ];
  keys.replace( keys.indexOf( old.key ), new_key );
}

std::optional<PendingSightTable::Entry> PendingSightTable::noteTransportGone( const SightPeer& peer, bool bluetooth )
{
  const auto it = m_entries.find( peer );
  if( it == m_entries.end() )
    return std::nullopt;

  if( bluetooth )
    it->bluetooth = false;
  else
    it->network.reset();

  if( it->bluetooth || it->network.has_value() )
    return std::nullopt;
  return take( peer );
}

std::optional<PendingSightTable::Entry> PendingSightTable::entry( const SightPeer& peer ) const
{
  const auto it = m_entries.constFind( peer );
  if( it == m_entries.cend() )
    return std::nullopt;
  return *it;
}

QList<SightPeer> PendingSightTable::waiting() const
{
  QList<SightPeer> result;
  for( auto it = m_entries.cbegin(); it != m_entries.cend(); ++it )
  {
    if( it->state == State::Waiting )
      result.append( it.key() );
  }
  return result;
}

QList<SightPeer> PendingSightTable::due( qint64 now_msecs ) const
{
  QList<SightPeer> result;
  for( auto it = m_entries.cbegin(); it != m_entries.cend(); ++it )
  {
    if( it->deadlineMsecs <= now_msecs )
      result.append( it.key() );
  }
  return result;
}
