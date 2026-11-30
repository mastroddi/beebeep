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

#include "NetworkClassifier.h"
#include "ClockGuard.h"
#include "Log.h"

#include <QDateTime>
#include <QNetworkInterface>
#include <QSet>
#include <QUuid>

#include <tuple>
#include <utility>

namespace
{

/** True if the two lists describe the same networks, so a UI list built on them would not change. */
bool sameJoinedNetworks( const QList<JoinedNetwork>& left, const QList<JoinedNetwork>& right )
{
  if( left.size() != right.size() )
    return false;

  for( qsizetype i = 0; i < left.size(); ++i )
  {
    const JoinedNetwork& a = left.at( i );
    const JoinedNetwork& b = right.at( i );
    if( a.networkId != b.networkId || a.name != b.name || a.interfaceIndex != b.interfaceIndex || a.interfaceType != b.interfaceType
        || a.addressEntries != b.addressEntries || a.systemCategory != b.systemCategory )
      return false;
  }
  return true;
}

/** True if address (already unmapped from IPv4-mapped IPv6) is inside one of network's address entries. */
bool networkContainsAddress( const JoinedNetwork& network, const QHostAddress& address )
{
  const QString scope_id = address.scopeId();
  if( address.protocol() == QAbstractSocket::IPv6Protocol && address.isLinkLocal() && !scope_id.isEmpty()
      && scope_id != QNetworkInterface::interfaceNameFromIndex( network.interfaceIndex )
      && scope_id != QString::number( network.interfaceIndex ) )
    return false;

  QHostAddress unscoped_address = address;
  unscoped_address.setScopeId( QString() );

  for( const QNetworkAddressEntry& entry : network.addressEntries )
  {
    QHostAddress entry_address = entry.ip();
    if( entry_address.protocol() != unscoped_address.protocol() )
      continue;

    entry_address.setScopeId( QString() );
    const int prefix_length = entry.prefixLength();
    if( prefix_length >= 0 && unscoped_address.isInSubnet( entry_address, prefix_length ) )
      return true;
  }
  return false;
}

/** True if classification is somebody's decision -- the person's or the system's -- and so belongs in the database. */
bool isDecided( const NetworkClassification& classification )
{
  return classification.category != NetworkCategory::Unclassified && !classification.decidedByRule;
}

}

NetworkClassifier::NetworkClassifier( QObject* parent )
 : QObject( parent )
{
  setObjectName( "NetworkClassifier" );
}

bool NetworkClassifier::isLinkLocalOnly( const JoinedNetwork& network )
{
  if( network.addressEntries.isEmpty() )
    return false;

  for( const QNetworkAddressEntry& entry : network.addressEntries )
  {
    if( !entry.ip().isLinkLocal() )
      return false;
  }
  return true;
}

void NetworkClassifier::setProbe( LocalNetworkProbeInterface* probe )
{
  mp_probe = probe;
  if( mp_probe )
    mp_probe->setIdentificationHoldSecs( m_config.networkIdentificationHoldSecs );
}

void NetworkClassifier::setConfig( const NetworkClassifierConfig& config )
{
  m_config = config;
  if( mp_probe )
    mp_probe->setIdentificationHoldSecs( m_config.networkIdentificationHoldSecs );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "holds a network the system is still identifying for" << m_config.networkIdentificationHoldSecs << "s";
}

void NetworkClassifier::loadSaved( const QList<NetworkClassification>& saved_classifications )
{
  m_classifications.clear();
  QList<QUuid> undecided_row_ids;
  for( const NetworkClassification& saved : saved_classifications )
  {
    if( saved.networkId.isEmpty() || saved.rowId.isNull() )
      continue;

    if( !isDecided( saved ) )
    {
      undecided_row_ids.append( saved.rowId );
      continue;
    }

    m_classifications.insert( saved.networkId, saved );
  }
  m_savedLoaded = true;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << m_classifications.size() << "stored network classification(s)";
  if( !undecided_row_ids.isEmpty() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "forgets" << undecided_row_ids.size() << "stored network(s) nobody decided about";

  for( const QUuid& row_id : std::as_const( undecided_row_ids ) )
    emit classificationRemovalRequested( row_id );

  refresh();
}

void NetworkClassifier::setClockGuard( const ClockGuard* clock_guard ) noexcept
{
  mp_clockGuard = clock_guard;
}

void NetworkClassifier::refresh()
{
  if( !m_savedLoaded || !mp_probe )
    return;

  const QList<JoinedNetwork> joined_networks = mp_probe->joinedNetworks();
  const QDateTime now = mp_clockGuard != nullptr ? mp_clockGuard->nowUtc() : QDateTime::currentDateTimeUtc();

  QSet<QString> previously_joined_ids;
  for( const JoinedNetwork& network : std::as_const( m_joinedNetworks ) )
    previously_joined_ids.insert( network.networkId );

  QList<NetworkClassification> to_persist;
  QList<QUuid> to_remove;
  QStringList unclassified_joined_ids;
  QList<std::tuple<QString, NetworkCategory, NetworkCategory>> category_changes;
  QSet<QString> seen_this_refresh;

  for( const JoinedNetwork& network : joined_networks )
  {
    // One network reached through two interfaces is handled once.
    if( network.networkId.isEmpty() || seen_this_refresh.contains( network.networkId ) )
      continue;

    seen_this_refresh.insert( network.networkId );
    const bool newly_joined = !previously_joined_ids.contains( network.networkId );
    const bool link_local_only = isLinkLocalOnly( network );
    // The system's answer spares a question only when it is Private (a
    // domain's or one it calls Private); its Public is no answer: Windows
    // makes every new network that is not a domain's Public.
    const NetworkCategory system_answer = network.systemCategory == NetworkCategory::Private ? NetworkCategory::Private : NetworkCategory::Unclassified;
    const bool system_answers = system_answer != NetworkCategory::Unclassified;
    auto stored = m_classifications.find( network.networkId );

    if( stored == m_classifications.end() )
    {
      NetworkClassification classification;
      classification.rowId = QUuid::createUuid();
      classification.networkId = network.networkId;
      classification.name = network.name;
      classification.category = link_local_only ? NetworkCategory::Public : system_answer;
      classification.decidedBySystem = !link_local_only && system_answers;
      classification.decidedByRule = link_local_only;
      classification.firstSeen = now;
      classification.lastSeen = now;
      m_classifications.insert( network.networkId, classification );
      if( isDecided( classification ) )
        to_persist.append( classification );
      if( classification.category == NetworkCategory::Unclassified )
        unclassified_joined_ids.append( network.networkId );
      qCDebug( lcCore ) << qPrintable( objectName() ) << "joined a network never seen before:" << network.name
                        << ( link_local_only ? "(link-local only: public by rule)" : "" );
      continue;
    }

    const bool was_decided = isDecided( stored.value() );
    bool changed = false;
    // The rule only ever stands for nobody: a row it decided goes back to
    // the question once a router gives the network a routable address, and
    // a row nobody answered takes it once only link-local addresses are left.
    if( stored->decidedByRule && !link_local_only )
    {
      category_changes.append( { network.networkId, stored->category, NetworkCategory::Unclassified } );
      stored->category = NetworkCategory::Unclassified;
      stored->decidedByRule = false;
      changed = true;
      if( !newly_joined && !system_answers )
        unclassified_joined_ids.append( network.networkId );
    }
    else if( !stored->decidedByRule && link_local_only && stored->category == NetworkCategory::Unclassified )
    {
      category_changes.append( { network.networkId, stored->category, NetworkCategory::Public } );
      stored->category = NetworkCategory::Public;
      stored->decidedByRule = true;
      changed = true;
    }
    if( newly_joined )
    {
      stored->lastSeen = now;
      changed = true;
    }
    if( stored->name != network.name )
    {
      stored->name = network.name;
      changed = true;
    }
    // Followed while the system's answer stands for the person's -- it
    // answered, or nobody did -- never once the person decided.
    const bool follows_system = !stored->decidedByRule
                                && ( stored->decidedBySystem || ( stored->category == NetworkCategory::Unclassified && system_answers ) );
    if( follows_system && stored->category != system_answer )
    {
      category_changes.append( { network.networkId, stored->category, system_answer } );
      stored->category = system_answer;
      changed = true;
    }
    if( follows_system && stored->decidedBySystem != system_answers )
    {
      stored->decidedBySystem = system_answers;
      changed = true;
    }

    if( changed && isDecided( stored.value() ) )
      to_persist.append( stored.value() );
    else if( changed && was_decided )
      to_remove.append( stored->rowId );
    if( newly_joined && stored->category == NetworkCategory::Unclassified )
      unclassified_joined_ids.append( network.networkId );
  }

  // A row nobody decided lives only while its network is joined.
  for( auto it = m_classifications.begin(); it != m_classifications.end(); )
  {
    if( !isDecided( it.value() ) && !seen_this_refresh.contains( it.key() ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "left a network nobody decided about, forgotten:" << it->name;
      it = m_classifications.erase( it );
    }
    else
      ++it;
  }

  const bool joined_changed = !sameJoinedNetworks( m_joinedNetworks, joined_networks );
  m_joinedNetworks = joined_networks;

  for( const NetworkClassification& classification : std::as_const( to_persist ) )
    emit classificationPersistRequested( classification );
  for( const QUuid& row_id : std::as_const( to_remove ) )
    emit classificationRemovalRequested( row_id );
  for( const auto& [ network_id, previous_category, category ] : std::as_const( category_changes ) )
    emit categoryChanged( network_id, previous_category, category );
  for( const QString& network_id : std::as_const( unclassified_joined_ids ) )
    emit unclassifiedNetworkJoined( network_id );
  if( joined_changed )
    emit joinedNetworksChanged();
}

QString NetworkClassifier::networkIdForAddress( const QHostAddress& peer_address ) const
{
  QHostAddress address = peer_address;
  bool is_ipv4 = false;
  const quint32 ipv4_address = address.toIPv4Address( &is_ipv4 );
  if( is_ipv4 )
    address = QHostAddress( ipv4_address );

  for( const JoinedNetwork& network : m_joinedNetworks )
  {
    if( networkContainsAddress( network, address ) )
      return network.networkId;
  }
  return QString();
}

NetworkClassification NetworkClassifier::classification( const QString& network_id ) const
{
  return m_classifications.value( network_id );
}

QList<NetworkClassification> NetworkClassifier::classifications() const
{
  return m_classifications.values();
}

bool NetworkClassifier::isPrivate( const QString& network_id ) const
{
  const auto stored = m_classifications.constFind( network_id );
  return stored != m_classifications.cend() && stored->category == NetworkCategory::Private;
}

CircleNetworkRule NetworkClassifier::circleNetworkRule() const
{
  QList<CircleNetworkRule::Network> networks;
  networks.reserve( m_joinedNetworks.size() );
  for( const JoinedNetwork& joined : m_joinedNetworks )
    networks.append( CircleNetworkRule::Network{ joined.interfaceIndex, joined.addressEntries, isPrivate( joined.networkId ) } );
  return CircleNetworkRule( networks, m_config.vpnCirclesPrivate != 0 );
}

bool NetworkClassifier::setCategory( const QString& network_id, NetworkCategory category )
{
  if( category != NetworkCategory::Private && category != NetworkCategory::Public )
    return false;

  auto stored = m_classifications.find( network_id );
  if( stored == m_classifications.end() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot classify an unknown network";
    return false;
  }
  if( stored->decidedByRule )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot classify a network with only link-local addresses: it is public by rule";
    return false;
  }

  const NetworkCategory previous_category = stored->category;
  if( previous_category == category && !stored->decidedBySystem )
    return true;

  stored->category = category;
  stored->decidedBySystem = false; // the person's answer, over the system's for good
  const NetworkClassification classification = stored.value();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "classified" << classification.name << "as" << ( category == NetworkCategory::Private ? "private" : "public" );

  emit classificationPersistRequested( classification );
  if( previous_category != category )
    emit categoryChanged( network_id, previous_category, category );
  return true;
}
