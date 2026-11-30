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

#include "NetworkController.h"

#include "CoreClient.h"
#include "NameCollator.h"
#include "NetworkClassifier.h"
#include "NetworkFingerprint.h"
#include "Log.h"
#if defined( Q_OS_WIN )
#include "LocalNetworkProbe.h"
#endif

#include <QNetworkInterface>
#include <QOperatingSystemVersion>
#include <QSet>
#include <QSettings>

#include <algorithm>

namespace
{

/** Where earlier builds kept the networks put off ("Later"): removed at construction. */
constexpr auto c_questionPutOffKey = "Networks/QuestionPutOff";

QString categoryToString( NetworkCategory category )
{
  switch( category )
  {
  case NetworkCategory::Public:
    return QStringLiteral( "Public" );
  case NetworkCategory::Private:
    return QStringLiteral( "Private" );
  default:
    return QStringLiteral( "Unclassified" );
  }
}

/** The kind of the interface a network is reached through, as QML reads it: "wifi", "cable" or "other". */
QString kindOf( const JoinedNetwork& network )
{
  switch( network.interfaceType )
  {
  case QNetworkInterface::Wifi:
    return QStringLiteral( "wifi" );
  case QNetworkInterface::Ethernet:
    return QStringLiteral( "cable" );
  default:
    return QStringLiteral( "other" );
  }
}

/** The network's address range, as "192.168.1.0/24"; empty with no address. */
QString rangeOf( const JoinedNetwork& network )
{
  return NetworkFingerprint::subnetText( NetworkFingerprint::preferredEntry( network.addressEntries ) );
}

/** A network of another kind by the system's name, without the range shown beside it. */
QString nameWithoutRange( const QString& name, const JoinedNetwork& network )
{
  const QString range_suffix = QStringLiteral( " (" ) + rangeOf( network ) + QLatin1Char( ')' );
  return name.endsWith( range_suffix ) ? name.chopped( range_suffix.size() ) : name;
}

}

NetworkController::NetworkController( CoreClient& core_client, QSettings* settings, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "NetworkController" ) );
#if defined( Q_OS_WIN )
  // Windows' Private and domain networks spare the welcome's question, as they spare the classifier's (a probe of its own:
  // the classifier's waits for the database, opened only once the welcome is done).
  m_systemNetworkLister = []() { return LocalNetworkProbe().joinedNetworks(); };
#endif
  if( settings && settings->contains( QLatin1String( c_questionPutOffKey ) ) )
  {
    settings->remove( QLatin1String( c_questionPutOffKey ) );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "removed the networks put off by an earlier build: \"Later\" lasts one run now";
  }

  connect( &m_coreClient, &CoreClient::joinedNetworksChanged, this, &NetworkController::onJoinedNetworksChanged );
  connect( &m_coreClient, &CoreClient::firewallVerdictChanged, this, &NetworkController::firewallPromptComesChanged );
  connect( &m_coreClient, &CoreClient::classificationPersistRequested, this, &NetworkController::networksChanged );
  connect( &m_coreClient, &CoreClient::networkCategoryChanged, this, &NetworkController::onCategoryChanged );
  connect( &m_coreClient, &CoreClient::networkPromotionsRevocable, this, &NetworkController::onPromotionsRevocable );
}

QVariantList NetworkController::networks() const
{
  const CoreStateNetwork& network_state = m_coreClient.state().network();
  QSet<QString> joined_ids;
  for( const JoinedNetwork& joined : network_state.joinedNetworks() )
    joined_ids.insert( joined.networkId );

  // Joined first, then the latest seen; a tie by name, then by id: the list never reorders itself.
  QList<NetworkClassification> classifications = network_state.classifications();
  const QCollator collator = NameCollator::create();
  std::sort( classifications.begin(), classifications.end(), [ &joined_ids, &collator ]( const NetworkClassification& a, const NetworkClassification& b )
  {
    const bool a_joined = joined_ids.contains( a.networkId );
    const bool b_joined = joined_ids.contains( b.networkId );
    if( a_joined != b_joined )
      return a_joined;
    if( a.lastSeen != b.lastSeen )
      return a.lastSeen > b.lastSeen;
    const int by_name = collator.compare( a.name, b.name );
    return by_name != 0 ? by_name < 0 : a.networkId < b.networkId;
  } );

  QVariantList result;
  for( const NetworkClassification& classification : std::as_const( classifications ) )
    result.append( networkToMap( classification.networkId ) );
  return result;
}

QVariantMap NetworkController::pendingQuestion() const
{
  if( m_askingSuspended )
    return {}; // the console took the window: see closeAsked()

  const QStringList unanswered = unansweredNetworkIds();
  if( unanswered.isEmpty() )
    return {};
  return { { QStringLiteral( "networkId" ), unanswered.first() }, { QStringLiteral( "name" ), titleOf( unanswered.first() ) } };
}

bool NetworkController::recognisesNetworks() noexcept
{
#if defined( Q_OS_IOS )
  return false; // the probe sees no network there yet: every peer counts as public, nothing to ask
#else
  return true;
#endif
}

const JoinedNetwork* NetworkController::joinedNetwork( const QString& network_id ) const
{
  for( const JoinedNetwork& joined : m_coreClient.state().network().joinedNetworks() )
  {
    if( !network_id.isEmpty() && joined.networkId == network_id )
      return &joined;
  }
  return nullptr;
}

bool NetworkController::isUnanswered( const QString& network_id ) const
{
  if( m_answering.contains( network_id ) || !joinedNetwork( network_id ) )
    return false;
  const NetworkClassification classification = m_coreClient.state().network().classification( network_id );
  return !classification.rowId.isNull() && classification.category == NetworkCategory::Unclassified;
}

QStringList NetworkController::unansweredNetworkIds() const
{
  QStringList result;
  for( const JoinedNetwork& joined : m_coreClient.state().network().joinedNetworks() )
  {
    if( !m_putOff.contains( joined.networkId ) && !result.contains( joined.networkId ) && isUnanswered( joined.networkId ) )
      result.append( joined.networkId );
  }
  return result;
}

QString NetworkController::titleOf( const QString& network_id ) const
{
  const JoinedNetwork* joined = joinedNetwork( network_id );
  const QString name = m_coreClient.state().network().classification( network_id ).name;
  if( !joined )
    return name;

  const QString kind = kindOf( *joined );
  if( kind == QLatin1String( "wifi" ) )
    return tr( "Wi-Fi" );
  if( kind == QLatin1String( "cable" ) )
    return tr( "Network cable" );
  return nameWithoutRange( name, *joined ); // another kind: the system's own name
}

bool NetworkController::firewallPromptComes() const
{
  return m_coreClient.state().network().firewallVerdict() == FirewallWatcher::Verdict::PromptComes;
}

bool NetworkController::localNetworkPromptComes() noexcept
{
#if defined( Q_OS_MACOS )
  return QOperatingSystemVersion::current() >= QOperatingSystemVersion::MacOSSequoia;
#else
  return false; // iOS asks too, and says so in the first-contact panel's own words
#endif
}

void NetworkController::readFirewallBeforeListening()
{
  m_coreClient.readFirewallBeforeListening();
}

bool NetworkController::answerFirstRun( const QString& category )
{
  if( category != QLatin1String( "Private" ) && category != QLatin1String( "Public" ) && category != QLatin1String( "Later" ) )
    return false;

  m_firstRunAnswer = category;
  emit firstRunAnswered( category );
  if( !m_coreClient.state().network().joinedNetworks().isEmpty() )
    onJoinedNetworksChanged(); // the first look already happened
  return true;
}

void NetworkController::putOff( const QString& network_id )
{
  if( network_id.isEmpty() || m_putOff.contains( network_id ) )
    return;

  m_putOff.insert( network_id );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the question about network" << network_id << "put off for this run";
  emit networksChanged();
}

QString NetworkController::askedNetworkName() const
{
  return m_askedNetworkId.isEmpty() ? QString() : titleOf( m_askedNetworkId );
}

QString NetworkController::askedNetworkKind() const
{
  const JoinedNetwork* joined = joinedNetwork( m_askedNetworkId );
  return joined ? kindOf( *joined ) : QString();
}

QString NetworkController::askedNetworkRange() const
{
  const JoinedNetwork* joined = joinedNetwork( m_askedNetworkId );
  return joined ? rangeOf( *joined ) : QString();
}

int NetworkController::askedIndex() const
{
  return m_askedNetworkId.isEmpty() ? -1 : static_cast<int>( m_round.indexOf( m_askedNetworkId ) );
}

QVariantList NetworkController::askedDone() const
{
  QVariantList result;
  for( const QString& network_id : m_round )
    result.append( !isUnanswered( network_id ) );
  return result;
}

void NetworkController::askNext()
{
  if( m_askedNetworkId.isEmpty() )
  {
    m_round.clear();
    m_roundAnswered = 0;
  }
  moveOn();
}

void NetworkController::moveOn()
{
  // The round keeps its order: a network left unanswered goes, one joined
  // since joins at the end, one answered anywhere stays, done.
  m_round.removeIf( [ this ]( const QString& network_id )
  {
    const NetworkClassification classification = m_coreClient.state().network().classification( network_id );
    return !m_answering.contains( network_id ) && ( classification.rowId.isNull() || classification.category == NetworkCategory::Unclassified )
           && !isUnanswered( network_id );
  } );
  for( const QString& network_id : unansweredNetworkIds() )
  {
    if( !m_round.contains( network_id ) )
      m_round.append( network_id );
  }

  QString next_network_id;
  for( const QString& network_id : std::as_const( m_round ) )
  {
    if( isUnanswered( network_id ) && !m_putOff.contains( network_id ) )
    {
      next_network_id = network_id;
      break;
    }
  }

  const bool closing = next_network_id.isEmpty() && !m_askedNetworkId.isEmpty();
  const int answered = m_roundAnswered;
  if( next_network_id.isEmpty() )
  {
    m_round.clear();
    m_roundAnswered = 0;
  }
  // The counter changes with the round even when the network asked stays.
  if( m_askedNetworkId == next_network_id )
    emit askedNetworkChanged();
  setAskedNetworkId( next_network_id );
  if( closing && answered > 0 )
    emit questionsAnswered( answered );
}

void NetworkController::answerAsked( const QString& category )
{
  if( m_askedNetworkId.isEmpty() || !setCategory( m_askedNetworkId, category ) )
    return;
  ++m_roundAnswered;
  moveOn();
}

void NetworkController::putOffAsked()
{
  if( m_askedNetworkId.isEmpty() )
    return;

  for( const QString& network_id : std::as_const( m_round ) )
  {
    if( isUnanswered( network_id ) )
      putOff( network_id );
  }
  m_round.clear();
  m_roundAnswered = 0;
  setAskedNetworkId( QString() );
}

void NetworkController::closeAsked()
{
  const bool was_suspended = m_askingSuspended;
  m_askingSuspended = true;
  m_round.clear();
  m_roundAnswered = 0;
  setAskedNetworkId( QString() );
  if( !was_suspended )
    emit networksChanged(); // pendingQuestion() is empty from now on
}

void NetworkController::setAskedNetworkId( const QString& network_id )
{
  if( m_askedNetworkId == network_id )
    return;
  m_askedNetworkId = network_id;
  emit askedNetworkChanged();
}

void NetworkController::onJoinedNetworksChanged()
{
  // The welcome's answer, for the networks its first look finds: every
  // one this machine is on at once is the same place.
  if( !m_firstRunAnswer.isEmpty() && !m_coreClient.state().network().joinedNetworks().isEmpty() )
  {
    const QString answer = m_firstRunAnswer;
    m_firstRunAnswer.clear();
    for( const QString& network_id : unansweredNetworkIds() )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "network" << network_id << "is" << answer << "by the welcome's answer";
      if( answer == QLatin1String( "Later" ) )
        putOff( network_id );
      else
        (void)setCategory( network_id, answer );
    }
  }
  // A network of the round left, or one joined: the page follows.
  if( !m_askedNetworkId.isEmpty() )
    moveOn();
  emit networksChanged();
}

QVariantMap NetworkController::revocableNotice() const
{
  return m_revocableNotice;
}

QVariantMap NetworkController::network( const QString& network_id ) const
{
  return networkToMap( network_id );
}

QVariantMap NetworkController::firstLook() const
{
  QList<JoinedNetwork> networks;
  for( const QNetworkInterface& network_interface : QNetworkInterface::allInterfaces() )
  {
    if( NetworkFingerprint::isUsableInterface( network_interface ) )
      networks.append( NetworkFingerprint::subnetFallbackNetwork( network_interface ) );
  }
  QVariantMap look = firstLookOf( networks );
  const bool answered = m_systemNetworkLister && answeredBySystem( m_systemNetworkLister() );
  look.insert( QStringLiteral( "answeredBySystem" ), answered );
  if( answered )
    qCInfo( lcUi ) << qPrintable( objectName() ) << "the system calls every network here private: the welcome does not ask";
  return look;
}

bool NetworkController::answeredBySystem( const QList<JoinedNetwork>& networks )
{
  bool any = false;
  for( const JoinedNetwork& network : networks )
  {
    if( NetworkClassifier::isLinkLocalOnly( network ) )
      continue;
    if( network.networkId.isEmpty() || network.systemCategory != NetworkCategory::Private )
      return false;
    any = true;
  }
  return any;
}

QVariantMap NetworkController::firstLookOf( const QList<JoinedNetwork>& networks )
{
  QStringList kinds;
  QStringList names;
  QString range;
  for( const JoinedNetwork& network : networks )
  {
    if( NetworkClassifier::isLinkLocalOnly( network ) )
      continue;

    const QString kind = kindOf( network );
    // A Wi-Fi or a cable named once whatever their number; another kind by its own name.
    const QString name = kind == QLatin1String( "wifi" ) ? tr( "Wi-Fi" )
                       : kind == QLatin1String( "cable" ) ? ( names.isEmpty() ? tr( "Network cable" ) : tr( "network cable" ) )
                       : nameWithoutRange( network.name, network );
    if( kinds.isEmpty() )
      range = rangeOf( network );
    kinds.append( kind );
    if( !names.contains( name, Qt::CaseInsensitive ) )
      names.append( name );
  }

  QString name;
  if( names.size() == 1 )
    name = names.first();
  else if( names.size() == 2 )
    name = tr( "%1 and %2" ).arg( names.at( 0 ), names.at( 1 ) );
  else if( names.size() > 2 )
    //: A list of names or networks; %n is the number of the rest.
    name = tr( "%1 and %n more", "", static_cast<int>( names.size() - 1 ) ).arg( names.first() );

  return { { QStringLiteral( "name" ), name },
           { QStringLiteral( "kind" ), kinds.value( 0 ) },
           { QStringLiteral( "range" ), kinds.size() == 1 ? range : QString() },
           { QStringLiteral( "count" ), static_cast<int>( kinds.size() ) } };
}

bool NetworkController::setCategory( const QString& network_id, const QString& category )
{
  NetworkCategory chosen = NetworkCategory::Unclassified;
  if( category == QLatin1String( "Private" ) )
    chosen = NetworkCategory::Private;
  else if( category == QLatin1String( "Public" ) )
    chosen = NetworkCategory::Public;
  // The classifier's own refusals, judged on the published rows: a word it has not, a network it does not know or the rule decides.
  const NetworkClassification classification = m_coreClient.state().network().classification( network_id );
  if( chosen == NetworkCategory::Unclassified || classification.rowId.isNull() || classification.decidedByRule )
    return false;

  m_answering.insert( network_id );
  m_coreClient.setNetworkCategory( network_id, chosen );
  return true;
}

QVariantList NetworkController::promotedUsers( const QString& network_id ) const
{
  QList<User> promoted;
  for( const User& user : m_coreClient.state().users().remoteUsers().toList() )
  {
    if( user.isPromotedByNetwork( network_id ) )
      promoted.append( user );
  }
  // By name, then by id: the list never reorders itself.
  const QCollator collator = NameCollator::create();
  std::sort( promoted.begin(), promoted.end(), [ &collator ]( const User& a, const User& b )
  {
    const int by_name = collator.compare( a.profile().displayName(), b.profile().displayName() );
    return by_name != 0 ? by_name < 0 : a.id() < b.id();
  } );

  QVariantList result;
  for( const User& user : std::as_const( promoted ) )
  {
    result.append( QVariantMap{ { QStringLiteral( "userId" ), QVariant::fromValue( user.id() ) },
                                { QStringLiteral( "displayName" ), user.profile().displayName() } } );
  }
  return result;
}

void NetworkController::revertPromotions( const QString& network_id )
{
  if( m_revocableNotice.value( QStringLiteral( "networkId" ) ).toString() == network_id )
  {
    m_revocableNotice.clear();
    emit revocableNoticeChanged();
  }
  // networksChanged() once the demoted users are published: the screen reads promotedUsers() again then.
  m_coreClient.revertNetworkPromotions( network_id, this, [ this ]() { emit networksChanged(); } );
}

QString NetworkController::categoryTitle( const QString& category ) const
{
  if( category == QLatin1String( "Private" ) )
    //: The subject is a network.
    return tr( "Private" );
  if( category == QLatin1String( "Public" ) )
    //: The subject is a network.
    return tr( "Public" );
  //: A value that has not been chosen yet.
  return tr( "Not set" );
}

void NetworkController::dismissRevocableNotice()
{
  if( m_revocableNotice.isEmpty() )
    return;

  m_revocableNotice.clear();
  emit revocableNoticeChanged();
}

void NetworkController::onPromotionsRevocable( const QString& network_id, int user_count )
{
  m_revocableNotice = { { QStringLiteral( "networkId" ), network_id },
                        { QStringLiteral( "name" ), m_coreClient.state().network().classification( network_id ).name },
                        { QStringLiteral( "userCount" ), user_count } };
  emit revocableNoticeChanged();
}

void NetworkController::onCategoryChanged( const QString& network_id, NetworkCategory previous_category, NetworkCategory category )
{
  Q_UNUSED( previous_category )
  m_answering.remove( network_id );

  // Answered: no longer put off; answered from elsewhere while the page asks
  // it, the page moves on; another of the round, its hexagon fills.
  if( category != NetworkCategory::Unclassified )
    m_putOff.remove( network_id );
  if( !m_askedNetworkId.isEmpty() && m_round.contains( network_id ) )
    moveOn();

  // Private again: nothing left to offer for that network.
  if( category == NetworkCategory::Private && m_revocableNotice.value( QStringLiteral( "networkId" ) ).toString() == network_id )
  {
    m_revocableNotice.clear();
    emit revocableNoticeChanged();
  }
  emit networksChanged();
}

QVariantMap NetworkController::networkToMap( const QString& network_id ) const
{
  const CoreStateNetwork& network_state = m_coreClient.state().network();
  const NetworkClassification classification = network_state.classification( network_id );
  if( classification.rowId.isNull() )
    return {};

  const JoinedNetwork* joined = joinedNetwork( network_id );
  return {
    { QStringLiteral( "networkId" ), classification.networkId },
    { QStringLiteral( "name" ), classification.name },
    { QStringLiteral( "title" ), titleOf( network_id ) },
    { QStringLiteral( "kind" ), joined ? kindOf( *joined ) : QString() },
    { QStringLiteral( "range" ), joined ? rangeOf( *joined ) : QString() },
    { QStringLiteral( "category" ), categoryToString( classification.category ) },
    { QStringLiteral( "decidedBySystem" ), classification.decidedBySystem },
    { QStringLiteral( "decidedByRule" ), classification.decidedByRule },
    { QStringLiteral( "joined" ), joined != nullptr },
    { QStringLiteral( "lastSeen" ), classification.lastSeen.isValid() ? QVariant( classification.lastSeen ) : QVariant() },
  };
}
