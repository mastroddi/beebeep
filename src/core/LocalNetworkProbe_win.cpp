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

#include "LocalNetworkProbe.h"
#include "Log.h"
#include "NetworkFingerprint.h"
#include "NetworkListManagerRules.h"

#include <QDateTime>
#include <QHash>
#include <QNetworkInterface>
#include <QTimeZone>
#include <QUuid>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#include <netlistmgr.h>
#include <objbase.h>
#include <oleauto.h>

namespace
{

NetworkCategory categoryFromNlm( NLM_NETWORK_CATEGORY category )
{
  switch( category )
  {
  case NLM_NETWORK_CATEGORY_PRIVATE:
  case NLM_NETWORK_CATEGORY_DOMAIN_AUTHENTICATED:
    return NetworkCategory::Private;
  case NLM_NETWORK_CATEGORY_PUBLIC:
    return NetworkCategory::Public;
  }
  return NetworkCategory::Unclassified;
}

/** Returns the interface index (what QNetworkInterface::index() reports on Windows) of the adapter with adapter_id; 0 if unknown. */
int interfaceIndexFromAdapterId( const GUID& adapter_id )
{
  NET_LUID luid;
  if( ConvertInterfaceGuidToLuid( &adapter_id, &luid ) != NO_ERROR )
    return 0;

  NET_IFINDEX index = 0;
  if( ConvertInterfaceLuidToIndex( &luid, &index ) != NO_ERROR )
    return 0;

  return static_cast<int>( index );
}

/** Returns a SYSTEMTIME's fields as a QDateTime with a UTC spec, **never converted** between time zones; invalid if it names no date. */
QDateTime stampFromSystemTime( const SYSTEMTIME& system_time )
{
  const QDate date( system_time.wYear, system_time.wMonth, system_time.wDay );
  const QTime time( system_time.wHour, system_time.wMinute, system_time.wSecond, system_time.wMilliseconds );
  return date.isValid() && time.isValid() ? QDateTime( date, time, QTimeZone::UTC ) : QDateTime();
}

/**
 * Returns a FILETIME the Network List Manager stamped, given as its two halves, as a stamp for NetworkListManagerRules; invalid for zero.
 *
 * **Deliberately not converted**: INetwork::GetTimeCreatedAndConnected()'s
 * stamps are the machine's local wall time, not UTC as a FILETIME usually
 * is (measured: a network created at 10:03:14 local, 08:03:14 UTC, reads
 * 10:03:14; Microsoft's documentation does not say), and the rules compare
 * them with the wall clock as it reads, so no time-zone rule is applied.
 */
QDateTime stampFromFileTime( DWORD low, DWORD high )
{
  const FILETIME file_time{ low, high };
  SYSTEMTIME system_time{};
  if( ( low == 0 && high == 0 ) || !FileTimeToSystemTime( &file_time, &system_time ) )
    return QDateTime();

  return stampFromSystemTime( system_time );
}

/**
 * Returns what the Network List Manager says about each connected adapter's network, keyed by interface index.
 *
 * **Deliberately polled from NetworkClassifier's own cadence rather than
 * subscribed through INetworkListManagerEvents**: a COM event sink is
 * far more code for a change (the user editing the category in the
 * Windows settings) that a few seconds' delay does not hurt.
 */
QHash<int, NetworkListManagerAnswer> systemNetworksByInterfaceIndex()
{
  QHash<int, NetworkListManagerAnswer> result;

  // S_FALSE (already initialized on this thread, e.g. by Qt's own
  // OleInitialize()) still needs its matching CoUninitialize();
  // RPC_E_CHANGED_MODE (a multithreaded apartment already) does not, and
  // COM is usable either way.
  const HRESULT init_result = CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED );
  const bool must_uninitialize = SUCCEEDED( init_result );
  if( FAILED( init_result ) && init_result != RPC_E_CHANGED_MODE )
    return result;

  INetworkListManager* manager = nullptr;
  if( SUCCEEDED( CoCreateInstance( CLSID_NetworkListManager, nullptr, CLSCTX_ALL, IID_INetworkListManager, reinterpret_cast<void**>( &manager ) ) ) && manager )
  {
    IEnumNetworkConnections* connections = nullptr;
    if( SUCCEEDED( manager->GetNetworkConnections( &connections ) ) && connections )
    {
      INetworkConnection* connection = nullptr;
      ULONG fetched = 0;
      while( connections->Next( 1, &connection, &fetched ) == S_OK && connection )
      {
        GUID adapter_id{};
        INetwork* network = nullptr;
        if( SUCCEEDED( connection->GetAdapterId( &adapter_id ) ) && SUCCEEDED( connection->GetNetwork( &network ) ) && network )
        {
          const int index = interfaceIndexFromAdapterId( adapter_id );
          GUID network_id{};
          NLM_NETWORK_CATEGORY category = NLM_NETWORK_CATEGORY_PUBLIC;
          if( index != 0 && !result.contains( index )
              && SUCCEEDED( network->GetNetworkId( &network_id ) ) && SUCCEEDED( network->GetCategory( &category ) ) )
          {
            NetworkListManagerAnswer answer;
            answer.networkId = QUuid( network_id );
            answer.category = categoryFromNlm( category );

            BSTR name = nullptr;
            if( SUCCEEDED( network->GetName( &name ) ) && name )
              answer.name = QString::fromWCharArray( name );
            if( name )
              SysFreeString( name );

            DWORD created_low = 0;
            DWORD created_high = 0;
            DWORD connected_low = 0;
            DWORD connected_high = 0;
            if( SUCCEEDED( network->GetTimeCreatedAndConnected( &created_low, &created_high, &connected_low, &connected_high ) ) )
              answer.createdStamp = stampFromFileTime( created_low, created_high );

            result.insert( index, answer );
          }
          network->Release();
        }
        connection->Release();
        connection = nullptr;
      }
      connections->Release();
    }
    manager->Release();
  }

  if( must_uninitialize )
    CoUninitialize();

  return result;
}

}

QList<JoinedNetwork> LocalNetworkProbe::joinedNetworks()
{
  const QHash<int, NetworkListManagerAnswer> system_networks = systemNetworksByInterfaceIndex();

  // NLM's own clock, read as wall time both ways -- see NetworkListManagerRules::isBeingIdentified().
  SYSTEMTIME local_time{};
  SYSTEMTIME utc_time{};
  GetLocalTime( &local_time );
  GetSystemTime( &utc_time );
  const QDateTime local_now_stamp = stampFromSystemTime( local_time );
  const QDateTime utc_now_stamp = stampFromSystemTime( utc_time );

  QHash<int, std::pair<QUuid, QDateTime>> held_networks;
  QList<JoinedNetwork> networks;
  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    if( !NetworkFingerprint::isUsableInterface( network_interface ) )
      continue;

    const int index = network_interface.index();
    JoinedNetwork network = NetworkFingerprint::subnetFallbackNetwork( network_interface );
    const auto system_network = system_networks.constFind( index );
    const bool is_held = system_network != system_networks.cend()
                      && NetworkListManagerRules::isHeld( system_network.value(), local_now_stamp, utc_now_stamp, m_identificationHoldSecs );
    if( system_network != system_networks.cend() )
      network = NetworkListManagerRules::withSystemNetwork( network, system_network.value(), local_now_stamp, utc_now_stamp, m_identificationHoldSecs );

    // Each transition is logged once, not on every poll.
    if( is_held )
    {
      const std::pair<QUuid, QDateTime> held( system_network->networkId, system_network->createdStamp );
      held_networks.insert( index, held );
      if( m_heldNetworks.value( index ) != held )
        qCDebug( lcCore ) << "LocalNetworkProbe: Windows is still identifying the network on" << network_interface.humanReadableName()
                          << "-- its network" << system_network->name << "is" << system_network->createdStamp.secsTo( local_now_stamp )
                          << "s old; not joined until it is identified";
    }
    else if( m_heldNetworks.contains( index ) )
    {
      qCDebug( lcCore ) << "LocalNetworkProbe: Windows no longer identifying the network on" << network_interface.humanReadableName() << "-- now on"
                        << ( system_network != system_networks.cend() && !system_network->networkId.isNull() ? network.name : QStringLiteral( "no network Windows names" ) );
    }
    networks.append( network );
  }
  m_heldNetworks = held_networks;
  return networks;
}
