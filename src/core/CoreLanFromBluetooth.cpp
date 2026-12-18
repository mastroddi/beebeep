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

// Core's LAN found through Bluetooth: the endpoints sent over a proven
// Bluetooth link, and the dials SmartLanFromBluetooth asks for.

#include "Core.h"
#include "LanEndpointsPayload.h"
#include "Log.h"
#include "OwnLanAddresses.h"

#include <algorithm>

void Core::setOwnLanAddressesReaderForTest( const std::function<QList<QNetworkAddressEntry>()>& reader )
{
  m_ownLanAddressesReader = reader;
}

QList<LanEndpoint> Core::peerLanEndpoints( VNumber user_id ) const
{
  return m_peerLanEndpoints.value( user_id );
}

void Core::refreshLocalLanEndpoints()
{
  const QList<QNetworkInterface> network_interfaces = QNetworkInterface::allInterfaces();
  const QStringList verdicts = m_interfaceVerdicts.note( network_interfaces );
  for( const QString& verdict : verdicts )
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( verdict );
  const QList<QNetworkAddressEntry> addresses = m_ownLanAddressesReader ? m_ownLanAddressesReader() : OwnLanAddresses::read( network_interfaces );
  QList<LanEndpoint> endpoints;
  if( m_localListenPort != 0 )
  {
    for( const QNetworkAddressEntry& entry : addresses )
    {
      if( endpoints.size() == LanEndpointsPayload::c_maxEndpoints )
        break;
      QHostAddress address = entry.ip();
      address.setScopeId( QString() );
      // **No fingerprint told**: the neighbour judges "same network" by the
      // subnet; a gateway's MAC is where we are, and never leaves memory.
      endpoints.append( LanEndpoint{ address, entry.prefixLength(), m_localListenPort, QString() } );
    }
  }

  m_ownLanAddresses = addresses;
  if( endpoints == m_localLanEndpoints )
    return;

  m_localLanEndpoints = endpoints;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "our LAN endpoints are now" << endpoints.size() << "-- telling the peers proven over Bluetooth, forgetting every isolation remembered";
  m_lanFromBluetooth.forgetAll();
  const QList<VNumber> linked_peers = m_peerLinks.userIds();
  for( VNumber user_id : linked_peers )
    sendLanEndpointsIfDue( user_id );
  const QList<VNumber> peers_with_endpoints = m_peerLanEndpoints.keys();
  for( VNumber user_id : peers_with_endpoints )
    dialLanFromBluetooth( user_id, false );
}

bool Core::isOverBluetooth( VNumber user_id ) const
{
  return m_bluetoothReachableUsers.contains( user_id ) && primaryLinkIsBluetooth( user_id );
}

void Core::noteTransportOf( VNumber user_id )
{
  const bool over_bluetooth = isOverBluetooth( user_id );
  if( over_bluetooth == m_usersOverBluetooth.contains( user_id ) )
    return;
  if( over_bluetooth )
    m_usersOverBluetooth.insert( user_id );
  else
    m_usersOverBluetooth.remove( user_id );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << ( over_bluetooth ? "is now reached over Bluetooth only" : "is no longer reached over Bluetooth only" );
  emit userTransportChanged( user_id );
}

quint64 Core::provenBluetoothLinkId( VNumber user_id ) const
{
  const QByteArray pinned_key = m_userManager.findUser( user_id ).e2ePublicKey();
  if( pinned_key.isEmpty() )
    return 0;
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  const auto proven = std::ranges::find_if( links, [ &pinned_key ]( const PeerLink& link ) { return link.isBluetooth() && link.staticKey == pinned_key; } );
  return proven != links.end() ? proven->linkId : 0;
}

void Core::sendLanEndpointsIfDue( VNumber user_id )
{
  // **Never before our verdict**: a peer held until judged, or one we are
  // closing out of sight, has our declaration and nothing else of ours;
  // admitPeer() sends them once it is accepted.
  const User user = m_userManager.findUser( user_id );
  const SightPeer peer{ user_id, user.e2ePublicKey() }; // they go on a link proving the pin
  if( m_pendingSight.contains( peer ) || m_linksClosingForSight.contains( peer ) )
    return;
  if( !user.isValid() || isUserBlocked( user.privateUuid() ) || !user.preferences().hasLinkCapability( LinkCapability::LanEndpoints ) )
    return;
  const quint64 link_id = provenBluetoothLinkId( user_id );
  if( link_id == 0 )
    return;

  // Nothing new for that link: the same list again, or an empty one where none was sent.
  const auto sent = m_lanEndpointsSentOnLink.constFind( link_id );
  if( sent != m_lanEndpointsSentOnLink.constEnd() ? *sent == m_localLanEndpoints : m_localLanEndpoints.isEmpty() )
    return;

  m_lanEndpointsSentOnLink.insert( link_id, m_localLanEndpoints );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "sending our" << m_localLanEndpoints.size() << "LAN endpoints to user id" << user_id << "over Bluetooth link" << link_id;
  emit sendBluetoothMessageRequested( user_id, Message( Message::Type::LanEndpoints, LanEndpointsPayload( m_localLanEndpoints ).toByteArray() ), link_id );
}

void Core::onLanEndpointsMessageReceived( VNumber user_id, const Message& message )
{
  if( m_deliveringRelayedMessage )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping relayed LAN endpoints claimed by user id" << user_id;
    return;
  }

  bool ok = false;
  const LanEndpointsPayload payload = LanEndpointsPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }
  if( provenBluetoothLinkId( user_id ) == 0 )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring LAN endpoints from user id" << user_id << "-- no Bluetooth link of it proves its pinned key";
    return;
  }

  const QList<LanEndpoint>& endpoints = payload.endpoints();
  if( m_peerLanEndpoints.value( user_id ) != endpoints )
    m_lanFromBluetooth.forgetPeer( user_id ); // a new list: what failed before says nothing of it
  m_peerLanEndpoints.insert( user_id, endpoints );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "sent" << endpoints.size() << "LAN endpoints over Bluetooth";
  dialLanFromBluetooth( user_id, true );
}

void Core::dialLanFromBluetooth( VNumber user_id, bool report_skipped )
{
  const auto endpoints = m_peerLanEndpoints.constFind( user_id );
  if( endpoints == m_peerLanEndpoints.constEnd() || endpoints->isEmpty() || provenBluetoothLinkId( user_id ) == 0 )
    return;

  SmartLanFromBluetooth::Facts facts;
  facts.peerEndpoints = *endpoints;
  facts.ownAddresses = m_ownLanAddresses;
  // An earlier build still tells its network's fingerprint: matched as before.
  for( const JoinedNetwork& network : m_localNetworks.joinedNetworks() )
  {
    if( !network.networkId.isEmpty() )
      facts.ownNetworkIds.append( network.networkId );
  }
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  facts.peerHasNetworkLink = std::ranges::any_of( links, []( const PeerLink& link ) { return !link.isBluetooth(); } );

  const QList<SmartLanFromBluetooth::Decision> decisions = m_lanFromBluetooth.decide( user_id, facts, m_monotonicClock.elapsed() );
  for( const SmartLanFromBluetooth::Decision& decision : decisions )
  {
    const NetworkAddress address( decision.endpoint.address, decision.endpoint.port );
    LanFromBluetoothOutcome outcome = LanFromBluetoothOutcome::Dialed;
    switch( decision.verdict )
    {
    case SmartLanFromBluetooth::Verdict::Dial: outcome = LanFromBluetoothOutcome::Dialed; break;
    case SmartLanFromBluetooth::Verdict::AlreadyLinked: outcome = LanFromBluetoothOutcome::SkippedLinked; break;
    case SmartLanFromBluetooth::Verdict::OtherNetwork: outcome = LanFromBluetoothOutcome::SkippedOtherNetwork; break;
    case SmartLanFromBluetooth::Verdict::Pending: outcome = LanFromBluetoothOutcome::SkippedPending; break;
    case SmartLanFromBluetooth::Verdict::Unreachable: outcome = LanFromBluetoothOutcome::SkippedUnreachable; break;
    }

    if( outcome == LanFromBluetoothOutcome::Dialed )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "dialing" << qPrintable( address.toString() ) << ", a LAN endpoint user id" << user_id << "sent over Bluetooth";
      emit directConnectRequested( address, DialReason::LanFromBluetooth, m_userManager.findUser( user_id ).privateUuid() );
      emit lanFromBluetoothReported( user_id, address, outcome );
    }
    else if( report_skipped )
    {
      emit lanFromBluetoothReported( user_id, address, outcome );
    }
  }
}
