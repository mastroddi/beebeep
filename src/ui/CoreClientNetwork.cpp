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
#include "NetworkClassifier.h"

void CoreClient::relayNetwork()
{
  constexpr CorePublisher::Domain c_domain = CorePublisher::Domain::Network;
  m_relays << m_publisher.relay( c_domain, &m_core.firewallWatcher(), &FirewallWatcher::verdictChanged, [ this ]() { emit firewallVerdictChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::announceConfigChanged, [ this ]( const AnnounceConfig& announce_config ) { emit announceConfigChanged( announce_config ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::searchDistanceChanged, [ this ]( SearchDistance distance ) { emit searchDistanceChanged( distance ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::unansweredRunAddressesChanged, [ this ]() { emit unansweredRunAddressesChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core.networkClassifier(), &NetworkClassifier::classificationPersistRequested, [ this ]( const NetworkClassification& classification )
  {
    emit classificationPersistRequested( classification );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::networkPromotionsRevocable, [ this ]( const QString& network_id, int user_count )
  {
    emit networkPromotionsRevocable( network_id, user_count );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::connectionTestStepsChanged, [ this ]( const QUuid& test_id ) { emit connectionTestStepsChanged( test_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::connectionTestFinished, [ this ]( const QUuid& test_id ) { emit connectionTestFinished( test_id ); } );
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

void CoreClient::setNetworkCategory( const QString& network_id, NetworkCategory category )
{
  post( [ network_id, category ]( Core& core ) { (void)core.networkClassifier().setCategory( network_id, category ); } );
}

void CoreClient::revertNetworkPromotions( const QString& network_id, QObject* context, std::function<void()> then )
{
  askChanging<int>( CorePublisher::Domain::Users, [ network_id ]( Core& core ) { return core.revertNetworkPromotions( network_id ); }, context,
                    [ then = std::move( then ) ]( int ) { then(); } );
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
