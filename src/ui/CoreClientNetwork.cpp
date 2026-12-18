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


#include "CoreClient.h"

#include "Core.h"
#include "FirewallWatcher.h"

void CoreClient::relayNetwork()
{
  constexpr CorePublisher::Domain c_domain = CorePublisher::Domain::Network;
  m_relays << m_publisher.relay( c_domain, &m_core.firewallWatcher(), &FirewallWatcher::verdictChanged, [ this ]() { emit firewallVerdictChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::announceConfigChanged, [ this ]( const AnnounceConfig& announce_config ) { emit announceConfigChanged( announce_config ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::addedAddressesChanged, [ this ]() { emit addedAddressesChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::searchDistanceChanged, [ this ]( SearchDistance distance ) { emit searchDistanceChanged( distance ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::unansweredRunAddressesChanged, [ this ]() { emit unansweredRunAddressesChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::connectionTestStepsChanged, [ this ]( const QUuid& test_id ) { emit connectionTestStepsChanged( test_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::connectionTestFinished, [ this ]( const QUuid& test_id ) { emit connectionTestFinished( test_id ); } );
}

void CoreClient::askAddedAddresses( QObject* context, std::function<void( AddedAddressesAnswer )> then )
{
  ask<AddedAddressesAnswer>( []( Core& core ) { return AddedAddressesAnswer{ core.addedAddressRows(), core.asksAddedNetworks() }; }, context, std::move( then ) );
}

void CoreClient::addAddress( AddressFieldReader::Kind kind, const QString& text, QObject* context, std::function<void( QString )> then )
{
  ask<QString>( [ kind, text ]( Core& core )
  {
    const AddressFieldReader::Refusal refusal = core.addAddress( kind, text, SearchAskedBy::Person );
    if( refusal != AddressFieldReader::Refusal::None )
      return AddressFieldReader::refusalName( refusal );
    return core.isNetworkStarted() ? QString() : QStringLiteral( "networkNotStarted" );
  }, context, std::move( then ) );
}

void CoreClient::removeAddedAddress( const HostToContact& host )
{
  post( [ host ]( Core& core ) { (void)core.removeAddedAddress( host ); } );
}

void CoreClient::setSearchDistance( SearchDistance distance )
{
  post( [ distance ]( Core& core ) { (void)core.setSearchDistance( distance ); } );
}

void CoreClient::recheckFirewall()
{
  post( []( Core& core ) { core.firewallWatcher().recheck(); } );
}

void CoreClient::readFirewallBeforeListening()
{
  post( []( Core& core ) { core.firewallWatcher().readBeforeListening(); } );
}

void CoreClient::startConnectionTest( const HostEndpoint& endpoint, QObject* context, std::function<void( std::pair<QUuid, QString> )> then )
{
  askChanging<std::pair<QUuid, QString>>( CorePublisher::Domain::Network, [ endpoint ]( Core& core )
  {
    QString refusal;
    const QUuid test_id = core.startConnectionTest( endpoint, &refusal );
    return std::make_pair( test_id, refusal );
  }, context, std::move( then ) );
}
