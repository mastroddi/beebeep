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

#include "BluetoothRecognition.h"
#include "BluetoothBeaconMap.h"
#include "CompactContentKind.h"
#include "CompactPresencePayload.h"
#include "CompactTaggedPayload.h"

namespace
{

constexpr quint8 c_presenceKind = static_cast<quint8>( CompactContentKind::Presence );

} // anonymous namespace

BluetoothRecognition::BluetoothRecognition( CompactPairKeysCache& keys )
 : m_keys( keys )
{
}

QUuid BluetoothRecognition::recognise( const QByteArray& key, const QByteArray& presence, const QList<Contact>& contacts, quint64 now_time_slot )
{
  bool ok = false;
  const CompactTaggedPayload tagged = CompactTaggedPayload::fromByteArray( presence, &ok );
  if( !ok || tagged.contentKind() != c_presenceKind )
    return QUuid();
  const CompactPresencePayload content = CompactPresencePayload::fromByteArray( tagged.content(), &ok );
  if( !ok )
    return QUuid();
  if( !BluetoothBeaconMap::isDeviceKey( key ) && content.beaconId() != key )
    return QUuid();
  if( content.counter() + content.validityMinutes() < now_time_slot )
    return QUuid();

  for( const Contact& contact : contacts )
  {
    const CompactPairKeys* keys = m_keys.keysFor( contact.user, contact.identityKey );
    if( keys == nullptr || !tagged.isFromPeer( *keys ) )
      continue;
    const auto last = m_lastTimeSlot.constFind( contact.user );
    if( last != m_lastTimeSlot.cend() && content.counter() < *last )
      return QUuid(); // a replay of an older rotation
    m_lastTimeSlot.insert( contact.user, content.counter() );
    return contact.user;
  }
  return QUuid();
}

QByteArray BluetoothRecognition::presenceFor( const QByteArray& beacon_id, quint64 time_slot, quint16 validity_minutes, const QList<Contact>& recipients,
                                              quint8 hop_limit )
{
  if( beacon_id.size() != CompactPresencePayload::c_beaconIdSize )
    return QByteArray();

  const CompactPresencePayload content( time_slot, validity_minutes, 0, beacon_id, hop_limit );
  CompactTaggedPayload tagged( c_presenceKind, content.toByteArray() );
  for( const Contact& recipient : recipients )
  {
    if( tagged.slotCount() >= CompactTaggedPayload::c_slotCount )
      break;
    const CompactPairKeys* keys = m_keys.keysFor( recipient.user, recipient.identityKey );
    if( keys != nullptr && !tagged.addRecipient( *keys ) )
      break;
  }
  tagged.fillUnusedSlots();
  return tagged.toByteArray();
}

void BluetoothRecognition::forget( const QUuid& user )
{
  m_keys.forget( user );
  m_lastTimeSlot.remove( user );
}
