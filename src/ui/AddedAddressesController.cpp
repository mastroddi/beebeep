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
#include "AddedAddressesController.h"
#include "AddressFieldReader.h"
#include "CoreClient.h"
#include "SmartUnicastAnnounce.h"

#include <QHostAddress>

namespace
{
constexpr int c_refreshDelayMsecs = 100;
} // namespace

AddedAddressesController::AddedAddressesController( CoreClient& client, QObject* parent )
  : QObject( parent ),
    m_client( client )
{
  setObjectName( "AddedAddressesController" );
  m_refreshTimer.setSingleShot( true );
  m_refreshTimer.setInterval( c_refreshDelayMsecs );
  connect( &m_refreshTimer, &QTimer::timeout, this, &AddedAddressesController::refresh );
  connect( &m_client, &CoreClient::addedAddressesChanged, this, &AddedAddressesController::refreshSoon );
  connect( &m_client, &CoreClient::userConnected, this, &AddedAddressesController::refreshSoon );
  connect( &m_client, &CoreClient::userDisconnected, this, &AddedAddressesController::refreshSoon );
  connect( &m_client, &CoreClient::userUpdated, this, &AddedAddressesController::refreshSoon ); // a name, another link
  connect( &m_client, &CoreClient::userBlockedChanged, this, &AddedAddressesController::refreshSoon );
  connect( &m_client, &CoreClient::pictureApplied, this, &AddedAddressesController::refreshSoon );
}

void AddedAddressesController::setActive( bool active )
{
  if( m_active == active )
    return;
  m_active = active;
  if( active )
    refresh();
  else
    m_refreshTimer.stop();
  emit activeChanged();
}

bool AddedAddressesController::isOnlyNetwork( const QString& text ) const
{
  return AddressFieldReader::isOnlyNetwork( text );
}

QVariantMap AddedAddressesController::networkReach( const QString& text ) const
{
  const AnnounceConfig& config = m_client.state().network().announceConfig();
  const AddressFieldReader::Reading reading = AddressFieldReader::readNetwork( text, config.subnetLinesMaxNetworks );
  if( reading.refusal != AddressFieldReader::Refusal::None )
    return QVariantMap();

  const QHostAddress network( reading.host.endpoint.host );
  const QList<QHostAddress> targets = SmartUnicastAnnounce::subnetLineTargets( { { network, reading.host.prefixLength } }, config.subnetLinesMaxNetworks );
  if( targets.isEmpty() )
    return QVariantMap();
  return QVariantMap{ { QStringLiteral( "first" ), targets.constFirst().toString() },
                      { QStringLiteral( "last" ), targets.constLast().toString() },
                      { QStringLiteral( "seconds" ), SmartUnicastAnnounce::searchSeconds( static_cast<int>( targets.size() ), config ) } };
}

void AddedAddressesController::addNetwork( const QString& text )
{
  m_client.addAddress( AddressFieldReader::Kind::Network, text, this, [ this ]( const QString& refusal )
  {
    if( refusal.isEmpty() )
      emit networkAdded();
    else
      emit networkRefused( refusal );
  } );
}

void AddedAddressesController::remove( const QString& line )
{
  QString refusal;
  const HostToContact host = HostToContact::fromLine( line, &refusal );
  if( refusal.isEmpty() )
    m_client.removeAddedAddress( host );
}

void AddedAddressesController::refreshSoon()
{
  if( m_active && !m_refreshTimer.isActive() )
    m_refreshTimer.start();
}

void AddedAddressesController::refresh()
{
  m_client.askAddedAddresses( this, [ this ]( const AddedAddressesAnswer& answer )
  {
    QVariantList rows;
    for( const AddedAddressRow& row : answer.rows )
    {
      const bool is_network = row.host.way == HostToContact::Way::Subnet;
      const QString user_name = row.userId != ID_INVALID ? m_client.state().users().findUser( row.userId ).profile().displayName() : QString();
      rows.append( QVariantMap{ { QStringLiteral( "line" ), row.host.toLine() },
                                { QStringLiteral( "title" ), is_network ? row.host.toLine() : row.host.endpoint.toString() },
                                { QStringLiteral( "network" ), is_network },
                                { QStringLiteral( "origin" ), AddedAddressRow::originName( row.origin ) },
                                { QStringLiteral( "state" ), AddedAddressRow::stateName( row.state ) },
                                { QStringLiteral( "userName" ), user_name },
                                { QStringLiteral( "onlineUsers" ), row.onlineUsers } } );
    }
    if( rows == m_rows && answer.networksAllowed == m_networksAllowed )
      return;
    m_rows = rows;
    m_networksAllowed = answer.networksAllowed;
    emit changed();
  } );
}
