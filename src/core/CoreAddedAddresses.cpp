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


// The addresses a person added by hand: the list, and who answers there.

#include "Core.h"
#include "Log.h"

#include <QSettings>

#include <algorithm>

namespace
{
constexpr auto c_addedAddressesSettingsKey = "Network/AddedAddresses";

using Refusal = AddressFieldReader::Refusal;

bool isSameHost( const QHostAddress& first, const QHostAddress& second )
{
  return first.isEqual( second, QHostAddress::TolerantConversion );
}
} // namespace

void Core::loadAddedAddresses()
{
  if( !mp_settings )
    return;
  int left_out = 0;
  m_addedAddresses = AddedAddresses::fromLines( mp_settings->value( QLatin1String( c_addedAddressesSettingsKey ) ).toStringList(), &left_out );
  if( left_out > 0 )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "leaves out" << left_out << "line(s) of the added addresses: not an address or a private network, twice there, or too many";
}

void Core::setListedHostsPolicy( const ListedHostsPolicy& policy )
{
  m_listedHostsPolicy = policy;
  m_searchesBeyondOwnNetwork = policy.searchesBeyondOwnNetwork();
  emit addedAddressesChanged();
}

void Core::setHostsFileLines( const QList<HostToContact>& user_hosts, const QList<HostToContact>& administrator_hosts )
{
  m_userHostsFileLines = user_hosts;
  m_administratorHostsFileLines = administrator_hosts;
  emit addedAddressesChanged();
}

void Core::setInitialBlockedAddresses( const QList<NetworkAddress>& blocked_addresses )
{
  m_blockedNetworkAddresses = blocked_addresses;
}

QList<QPair<QHostAddress, int>> Core::listedNetworks() const
{
  QList<QPair<QHostAddress, int>> networks;
  const auto append = [ &networks ]( const QList<HostToContact>& hosts )
  {
    for( const HostToContact& host : hosts )
    {
      if( host.way == HostToContact::Way::Subnet )
        networks.append( { QHostAddress( host.endpoint.host ), host.prefixLength } );
    }
  };
  append( m_userHostsFileLines );
  append( m_administratorHostsFileLines );
  if( asksAddedNetworks() )
    append( m_addedAddresses.hosts() );
  return networks;
}

int Core::networksLeft() const
{
  int networks = m_addedAddresses.networks();
  for( const QList<HostToContact>* lines : { &m_userHostsFileLines, &m_administratorHostsFileLines } )
  {
    for( const HostToContact& line : *lines )
      networks += line.networks();
  }
  return std::max( 0, m_announceConfig.subnetLinesMaxNetworks - networks );
}

bool Core::isNetworkAddressBlocked( const QHostAddress& address, quint16 port ) const
{
  return std::ranges::any_of( m_blockedNetworkAddresses, [ &address, port ]( const NetworkAddress& blocked )
  {
    return isSameHost( blocked.hostAddress(), address ) && ( !blocked.isHostPortValid() || blocked.hostPort() == port );
  } );
}

AddressFieldReader::Refusal Core::refusalOf( const HostEndpoint& endpoint ) const
{
  if( !endpoint.isLiteralAddress() )
    return Refusal::None;
  const QHostAddress address( endpoint.host );
  const quint16 port = endpoint.port != 0 ? endpoint.port : NetworkDefaults::c_listenerPort;

  const QList<QNetworkAddressEntry> own_addresses = m_ownLanAddressesReader ? m_ownLanAddressesReader() : m_ownLanAddresses;
  const bool is_own = address.isLoopback() || std::ranges::any_of( own_addresses, [ &address ]( const QNetworkAddressEntry& entry ) { return isSameHost( entry.ip(), address ); } );
  if( is_own && port == m_localListenPort )
    return Refusal::ThisDevice;
  if( isNetworkAddressBlocked( address, port ) )
    return Refusal::Blocked;
  return m_listedHostsPolicy.allowsLinkWith( address ) ? Refusal::None : Refusal::NotListed;
}

AddressFieldReader::Refusal Core::addAddress( AddressFieldReader::Kind kind, const QString& text, SearchAskedBy asked_by )
{
  const bool is_network = kind == AddressFieldReader::Kind::Network;
  if( is_network && !asksAddedNetworks() )
    return Refusal::NotAllowed;
  const AddressFieldReader::Reading reading = is_network ? AddressFieldReader::readNetwork( text, m_announceConfig.subnetLinesMaxNetworks )
                                                         : AddressFieldReader::readUser( text );
  if( reading.refusal != Refusal::None )
    return reading.refusal;
  if( is_network && !searchMechanisms().network )
    return Refusal::NetworkSearchOff;
  if( const Refusal refusal = refusalOf( reading.host.endpoint ); !is_network && refusal != Refusal::None )
    return refusal;

  switch( m_addedAddresses.add( reading.host, networksLeft() + m_addedAddresses.networks() ) )
  {
    case AddedAddresses::Added::UsersFull:
      return Refusal::UsersFull;
    case AddedAddresses::Added::NetworksFull:
      return Refusal::NetworksFull;
    case AddedAddresses::Added::New:
      qCDebug( lcCore ) << qPrintable( objectName() ) << "adds" << qPrintable( reading.host.toLine() ) << "to the addresses tried at every start and search";
      if( QSettings* settings = writableSettings() )
        settings->setValue( QLatin1String( c_addedAddressesSettingsKey ), m_addedAddresses.toLines() );
      emit addedHostsChanged( m_addedAddresses.hosts() );
      emit addedAddressesChanged();
      break;
    case AddedAddresses::Added::AlreadyThere:
      break;
  }

  if( is_network )
    searchAddedNetwork( reading.host, asked_by );
  else if( !connectToHost( reading.host.endpoint ) )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dials" << qPrintable( reading.host.toLine() ) << "when the network starts";
  return Refusal::None;
}

bool Core::removeAddedAddress( const HostToContact& host )
{
  if( !m_addedAddresses.remove( host ) )
    return false;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "no longer looks for" << qPrintable( host.toLine() );
  if( QSettings* settings = writableSettings() )
    settings->setValue( QLatin1String( c_addedAddressesSettingsKey ), m_addedAddresses.toLines() );
  emit addedHostsChanged( m_addedAddresses.hosts() );
  emit addedAddressesChanged();
  if( host.way == HostToContact::Way::Subnet )
    return true;

  QList<KnownAddress> forgotten;
  const QHostAddress address = host.endpoint.isLiteralAddress() ? QHostAddress( host.endpoint.host ) : QHostAddress();
  m_savedKnownAddresses.removeIf( [ &host, &address, &forgotten ]( const KnownAddress& row )
  {
    const bool is_there = address.isNull() ? row.hostName.compare( host.endpoint.host, Qt::CaseInsensitive ) == 0 : isSameHost( row.networkAddress.hostAddress(), address );
    if( !is_there || ( host.endpoint.port != 0 && row.networkAddress.hostPort() != host.endpoint.port ) )
      return false;
    forgotten.append( row );
    return true;
  } );
  if( !forgotten.isEmpty() )
    emit knownAddressesDeleteRequested( forgotten );
  return true;
}

QList<VNumber> Core::directUsersAt( const std::function<bool( const NetworkAddress& )>& matches ) const
{
  QList<VNumber> user_ids;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.status() != User::Online || user.isHidden() || isUserBlocked( user.privateUuid() ) )
      continue;
    const QList<PeerLink> links = m_peerLinks.links( user.id() );
    if( std::ranges::any_of( links, [ &matches ]( const PeerLink& link ) { return link.linkClass != PeerLink::Class::Bluetooth && matches( link.remoteAddress ); } ) )
      user_ids.append( user.id() );
  }
  return user_ids;
}

void Core::fillComputerRow( AddedAddressRow* row ) const
{
  const HostEndpoint& endpoint = row->host.endpoint;
  const bool is_name = !endpoint.isLiteralAddress();
  const auto looked_up = m_lookedUpHosts.constFind( endpoint.host.toLower() );
  const QHostAddress address = !is_name ? QHostAddress( endpoint.host ) : ( looked_up != m_lookedUpHosts.constEnd() ? *looked_up : QHostAddress() );
  // A line with no port, and one that only announces, reach whatever port answers there.
  const quint16 port = row->host.way == HostToContact::Way::Dial ? endpoint.port : 0;

  if( !address.isNull() )
  {
    const QList<VNumber> user_ids = directUsersAt( [ &address, port ]( const NetworkAddress& remote )
    {
      return isSameHost( remote.hostAddress(), address ) && ( port == 0 || remote.hostPort() == port );
    } );
    if( !user_ids.isEmpty() )
    {
      row->state = AddedAddressRow::State::Online;
      row->userId = user_ids.constFirst();
      return;
    }
  }
  if( !address.isNull() && isNetworkAddressBlocked( address, endpoint.port != 0 ? endpoint.port : NetworkDefaults::c_listenerPort ) )
  {
    row->state = AddedAddressRow::State::Blocked;
    return;
  }
  if( is_name && looked_up != m_lookedUpHosts.constEnd() && looked_up->isNull() )
  {
    row->state = AddedAddressRow::State::NameNotFound;
    return;
  }

  row->state = AddedAddressRow::State::NoAnswer;
  QDateTime last_connected_at;
  for( const KnownAddress& known : m_savedKnownAddresses )
  {
    const bool is_there = is_name ? known.hostName.compare( endpoint.host, Qt::CaseInsensitive ) == 0 : isSameHost( known.networkAddress.hostAddress(), address );
    if( !is_there || ( port != 0 && known.networkAddress.hostPort() != port ) || ( last_connected_at.isValid() && known.lastConnectedAt <= last_connected_at ) )
      continue;
    const User user = m_userManager.findUserByUuid( known.userUuid );
    if( !user.isValid() || user.isHidden() || isUserBlocked( known.userUuid ) )
      continue;
    last_connected_at = known.lastConnectedAt;
    row->state = AddedAddressRow::State::NotOnline;
    row->userId = user.id();
  }
}

QList<AddedAddressRow> Core::addedAddressRows() const
{
  QList<AddedAddressRow> rows;
  const auto append = [ this, &rows ]( const QList<HostToContact>& hosts, AddedAddressRow::Origin origin )
  {
    for( const HostToContact& host : hosts )
    {
      AddedAddressRow row;
      row.host = host;
      row.origin = origin;
      if( host.way != HostToContact::Way::Subnet )
      {
        fillComputerRow( &row );
      }
      else if( origin == AddedAddressRow::Origin::Added && !asksAddedNetworks() )
      {
        row.state = AddedAddressRow::State::NotSearched;
      }
      else
      {
        row.state = AddedAddressRow::State::Network;
        const QHostAddress network( host.endpoint.host );
        row.onlineUsers = static_cast<int>( directUsersAt( [ &network, &host ]( const NetworkAddress& remote )
        {
          return NetworkAddress::normalizedHostAddress( remote.hostAddress() ).isInSubnet( network, host.prefixLength );
        } ).size() );
      }
      rows.append( row );
    }
  };
  append( m_addedAddresses.hosts(), AddedAddressRow::Origin::Added );
  append( m_userHostsFileLines, AddedAddressRow::Origin::HostsFile );
  append( m_administratorHostsFileLines, AddedAddressRow::Origin::Administrator );
  return rows;
}
