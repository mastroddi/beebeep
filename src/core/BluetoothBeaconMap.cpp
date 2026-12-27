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

#include "BluetoothBeaconMap.h"

#include <algorithm>

namespace
{

/** Before a device key, so it can never equal a 16-byte beacon id. */
constexpr auto c_deviceKeyPrefix = "device:";

} // anonymous namespace

QByteArray BluetoothBeaconMap::keyOf( const QByteArray& beacon_id, const QString& device_key )
{
  if( !beacon_id.isEmpty() )
    return beacon_id;
  return QByteArray( c_deviceKeyPrefix ) + device_key.toUtf8();
}

bool BluetoothBeaconMap::isDeviceKey( const QByteArray& key )
{
  return key.startsWith( c_deviceKeyPrefix );
}

void BluetoothBeaconMap::setLimits( qint64 lifetime_msecs, int max_entries, qint64 retry_msecs ) noexcept
{
  m_lifetimeMsecs = std::max<qint64>( 1, lifetime_msecs );
  m_maxEntries = std::max( 1, max_entries );
  m_retryMsecs = std::max<qint64>( 0, retry_msecs );
}

BluetoothBeaconMap::Entry BluetoothBeaconMap::heard( const QByteArray& beacon_id, const QString& device_key, int rssi, qint64 now_msecs )
{
  const QByteArray key = keyOf( beacon_id, device_key );
  auto it = m_entries.find( key );
  if( it == m_entries.end() )
  {
    makeRoom();
    Entry added;
    added.key = key;
    added.firstHeardMsecs = now_msecs;
    it = m_entries.insert( key, added );
  }
  it->deviceKey = device_key;
  it->rssi = rssi;
  it->lastHeardMsecs = now_msecs;
  return *it;
}

bool BluetoothBeaconMap::wantsRead( const QByteArray& key, qint64 now_msecs ) const
{
  const auto it = m_entries.constFind( key );
  return it != m_entries.cend() && it->state == State::Unread && now_msecs >= it->readNotBeforeMsecs;
}

void BluetoothBeaconMap::startReading( const QByteArray& key )
{
  const auto it = m_entries.find( key );
  if( it != m_entries.end() )
    it->state = State::Reading;
}

void BluetoothBeaconMap::setOwner( const QByteArray& key, const QUuid& owner, const QByteArray& owner_static_key )
{
  const auto it = m_entries.find( key );
  if( it == m_entries.end() )
    return;
  it->state = State::Recognised;
  it->owner = owner;
  it->ownerStaticKey = owner_static_key;
  it->failures = 0; // read
}

void BluetoothBeaconMap::setStranger( const QByteArray& key )
{
  const auto it = m_entries.find( key );
  if( it == m_entries.end() )
    return;
  it->state = State::Stranger;
  it->owner = QUuid();
  it->failures = 0; // read
}

void BluetoothBeaconMap::readFoundNoService( const QByteArray& key )
{
  const auto it = m_entries.find( key );
  if( it != m_entries.end() )
    it->failures = std::max( it->failures, 2 );
}

void BluetoothBeaconMap::readFailed( const QByteArray& key, qint64 now_msecs )
{
  const auto it = m_entries.find( key );
  if( it == m_entries.end() )
    return;
  it->state = State::Unread;
  it->readNotBeforeMsecs = now_msecs + retryPauseMsecs( ++it->failures );
}

bool BluetoothBeaconMap::wantsMeshLink( const QByteArray& key, qint64 now_msecs ) const
{
  const auto it = m_entries.constFind( key );
  return it != m_entries.cend() && !it->hasNoMesh && now_msecs >= it->meshNotBeforeMsecs;
}

void BluetoothBeaconMap::meshLinkFailed( const QByteArray& key, qint64 now_msecs )
{
  const auto it = m_entries.find( key );
  if( it != m_entries.end() )
    it->meshNotBeforeMsecs = now_msecs + retryPauseMsecs( ++it->failures );
}

qint64 BluetoothBeaconMap::retryPauseMsecs( int failures ) const noexcept
{
  qint64 pause_msecs = m_retryMsecs;
  for( int failure = 1; failure < failures && pause_msecs < m_lifetimeMsecs; ++failure )
    pause_msecs *= 2;
  return std::min( pause_msecs, m_lifetimeMsecs );
}

void BluetoothBeaconMap::linked( const QByteArray& key )
{
  const auto it = m_entries.find( key );
  if( it != m_entries.end() )
    it->failures = 0;
}

void BluetoothBeaconMap::setNoMesh( const QByteArray& key )
{
  const auto it = m_entries.find( key );
  if( it != m_entries.end() )
    it->hasNoMesh = true;
}

void BluetoothBeaconMap::forgetOwner( const QUuid& owner )
{
  m_entries.removeIf( [ &owner ]( const QHash<QByteArray, Entry>::iterator it ) { return it->state == State::Recognised && it->owner == owner; } );
}

std::optional<BluetoothBeaconMap::Entry> BluetoothBeaconMap::entry( const QByteArray& key ) const
{
  const auto it = m_entries.constFind( key );
  if( it == m_entries.cend() )
    return std::nullopt;
  return *it;
}

QString BluetoothBeaconMap::deviceKeyOf( const QUuid& owner ) const
{
  const Entry* latest = nullptr;
  for( const Entry& candidate : m_entries )
  {
    if( candidate.state == State::Recognised && candidate.owner == owner && ( !latest || candidate.lastHeardMsecs > latest->lastHeardMsecs ) )
      latest = &candidate;
  }
  return latest ? latest->deviceKey : QString();
}

QByteArray BluetoothBeaconMap::keyAt( const QString& device_key ) const
{
  const Entry* latest = nullptr;
  for( const Entry& candidate : m_entries )
  {
    if( candidate.deviceKey == device_key && ( !latest || candidate.lastHeardMsecs > latest->lastHeardMsecs ) )
      latest = &candidate;
  }
  return latest ? latest->key : QByteArray();
}

QList<BluetoothBeaconMap::Entry> BluetoothBeaconMap::expire( qint64 now_msecs )
{
  QList<Entry> expired;
  for( auto it = m_entries.begin(); it != m_entries.end(); )
  {
    if( now_msecs - it->firstHeardMsecs >= m_lifetimeMsecs )
    {
      expired.append( *it );
      it = m_entries.erase( it );
    }
    else
      ++it;
  }
  return expired;
}

int BluetoothBeaconMap::size() const noexcept
{
  return static_cast<int>( m_entries.size() );
}

void BluetoothBeaconMap::makeRoom()
{
  while( !m_entries.isEmpty() && m_entries.size() >= m_maxEntries )
  {
    const auto oldest = std::ranges::min_element( m_entries, {}, &Entry::lastHeardMsecs );
    m_entries.erase( oldest );
  }
}
