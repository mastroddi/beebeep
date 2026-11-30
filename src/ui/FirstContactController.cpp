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


#include "FirstContactController.h"
#include "CoreClient.h"
#include "JoinedNetwork.h"
#include "Log.h"
#include "NetworkDefaults.h"
#include "SearchDistance.h"
#include "SmartFirewallJudge.h"
#include "SmartUnicastAnnounce.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QProcess>
#include <QUrl>

#include <algorithm>

namespace
{
/** A cable before a Wi-Fi before anything else: the cable is the likelier way to the other devices of an office. */
int interfaceRank( QNetworkInterface::InterfaceType type ) noexcept
{
  switch( type )
  {
  case QNetworkInterface::Ethernet: return 0;
  case QNetworkInterface::Wifi:     return 1;
  default:                          return 2;
  }
}
}

FirstContactController::FirstContactController( CoreClient& core_client, int patience_msecs, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "FirstContactController" ) );
  m_patienceTimer.setSingleShot( true );
  m_patienceTimer.setInterval( patience_msecs );
  connect( &m_patienceTimer, &QTimer::timeout, this, [ this ]() { if( !m_isSystemQuestionPending ) emit lookingChanged(); } );
  connect( &m_coreClient, &CoreClient::joinedNetworksChanged, this, &FirstContactController::refreshAddresses );
  connect( &m_coreClient, &CoreClient::firewallVerdictChanged, this, &FirstContactController::firewallVerdictChanged );
  connect( &m_coreClient, &CoreClient::firewallVerdictChanged, this, [ this ]()
  {
    setSystemQuestionPending( m_coreClient.state().network().firewallVerdict() == SmartFirewallJudge::Verdict::PromptComes );
  } );
  connect( &m_coreClient, &CoreClient::unansweredRunAddressesChanged, this, &FirstContactController::unansweredRunAddressesChanged );
  connect( &m_coreClient, &CoreClient::joinedNetworksChanged, this, &FirstContactController::refreshSearchSteps );
  connect( &m_coreClient, &CoreClient::announceConfigChanged, this, &FirstContactController::refreshSearchSteps );
  connect( &m_coreClient, &CoreClient::searchDistanceChanged, this, &FirstContactController::searchDistanceChanged );
  refreshAddresses();
  refreshSearchSteps();
  m_patienceTimer.start();
  setSystemQuestionPending( m_coreClient.state().network().firewallVerdict() == SmartFirewallJudge::Verdict::PromptComes );
}

bool FirstContactController::isLooking() const
{
  return m_isSystemQuestionPending || m_patienceTimer.isActive();
}

bool FirstContactController::isSystemQuestionPending() const noexcept
{
  return m_isSystemQuestionPending;
}

void FirstContactController::setSystemQuestionPending( bool pending )
{
  if( pending == m_isSystemQuestionPending )
    return;
  const bool was_looking = isLooking();
  m_isSystemQuestionPending = pending;
  if( pending )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "keeps looking while the system's question is open";
  }
  else
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "starts its patience again: the system's question has ended";
    m_patienceTimer.start();
  }
  if( was_looking != isLooking() )
    emit lookingChanged();
}

const QString& FirstContactController::ownAddress() const noexcept
{
  return m_ownAddress;
}

const QStringList& FirstContactController::ownAddresses() const noexcept
{
  return m_ownAddresses;
}

QString FirstContactController::ownSubnetPrefix() const
{
  if( m_ranked.isEmpty() || m_ranked.constFirst().prefixLength() != 24 )
    return {};
  return m_ownAddress.left( m_ownAddress.lastIndexOf( QLatin1Char( '.' ) ) + 1 );
}

int FirstContactController::discoveryPort() const noexcept
{
  return NetworkDefaults::c_broadcastPort;
}

int FirstContactController::unansweredRunAddresses() const
{
  return m_coreClient.state().network().unansweredRunAddresses();
}

QString FirstContactController::firewallVerdict() const
{
  return SmartFirewallJudge::verdictName( m_coreClient.state().network().firewallVerdict() );
}

QString FirstContactController::firewallRowName() const
{
  const QString file_name = m_coreClient.state().network().firewallAllowedAppsFileName();
  return file_name.isEmpty() ? QCoreApplication::applicationName() : file_name;
}

int FirstContactController::searchDistance() const
{
  return static_cast<int>( m_coreClient.state().network().searchDistance() );
}

void FirstContactController::setSearchDistance( int distance )
{
  if( distance < 0 || distance >= static_cast<int>( SearchDistance::NumSearchDistances ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignores the search distance" << distance << "-- out of range";
    return;
  }
  m_coreClient.setSearchDistance( static_cast<SearchDistance>( distance ) );
}

void FirstContactController::restart()
{
  const bool was_looking = isLooking();
  m_patienceTimer.start();
  m_coreClient.recheckFirewall();
  if( !was_looking )
    emit lookingChanged();
}

bool FirstContactController::openFirewallSettings()
{
  switch( firewallWindowFor( firewallVerdict() ) )
  {
  case FirewallWindow::AllowedApps:
#if defined( Q_OS_WIN )
    return QProcess::startDetached( QStringLiteral( "control.exe" ),
                                    { QStringLiteral( "/name" ), QStringLiteral( "Microsoft.WindowsFirewall" ), QStringLiteral( "/page" ), QStringLiteral( "pageConfigureApps" ) } );
#else
    // Windows' own control panel page: elsewhere (iOS has no QProcess at all) the verdict has no window to open.
    break;
#endif
  case FirewallWindow::WindowsSecurity:
    return QDesktopServices::openUrl( QUrl( QStringLiteral( "windowsdefender://network/" ) ) );
  case FirewallWindow::None:
    break;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "has no firewall window to open for the verdict" << firewallVerdict();
  return false;
}

FirstContactController::FirewallWindow FirstContactController::firewallWindowFor( const QString& verdict ) noexcept
{
  if( verdict == QLatin1String( "blocked" ) )
    return FirewallWindow::AllowedApps;
  if( verdict == QLatin1String( "thirdParty" ) )
    return FirewallWindow::WindowsSecurity;
  return FirewallWindow::None;
}

QList<QNetworkAddressEntry> FirstContactController::rankShownAddresses( const QList<JoinedNetwork>& networks,
                                                                       const std::function<QNetworkInterface::InterfaceType( int )>& type_of )
{
  QList<std::pair<int, QNetworkAddressEntry>> ranked;
  for( const JoinedNetwork& network : networks )
  {
    const int rank = interfaceRank( type_of( network.interfaceIndex ) );
    for( const QNetworkAddressEntry& entry : network.addressEntries )
    {
      if( entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.ip().isLoopback() )
        ranked.append( { rank, entry } );
    }
  }
  std::ranges::stable_sort( ranked, {}, &std::pair<int, QNetworkAddressEntry>::first );

  QList<QNetworkAddressEntry> entries;
  for( const auto& [ rank, entry ] : std::as_const( ranked ) )
    entries.append( entry );
  return entries;
}

void FirstContactController::refreshAddresses()
{
  m_ranked = rankShownAddresses( m_coreClient.state().network().joinedNetworks(), []( int interface_index )
  {
    return QNetworkInterface::interfaceFromIndex( interface_index ).type();
  } );

  QStringList addresses;
  for( const QNetworkAddressEntry& entry : std::as_const( m_ranked ) )
    addresses.append( entry.ip().toString() );
  if( addresses == m_ownAddresses )
    return;

  const bool shown_changed = addresses.value( 0 ) != m_ownAddress;
  m_ownAddresses = addresses;
  m_ownAddress = addresses.value( 0 );
  emit ownAddressChanged();
  // Another network: what was not found on the old one says nothing yet.
  if( shown_changed && !m_ownAddress.isEmpty() )
    restart();
}

void FirstContactController::refreshSearchSteps()
{
  QList<QNetworkAddressEntry> own_entries;
  const CoreStateNetwork& network_state = m_coreClient.state().network();
  for( const JoinedNetwork& network : network_state.joinedNetworks() )
    own_entries.append( network.addressEntries );

  QVariantList steps;
  QList<int> addresses;
  for( int distance = 0; distance < static_cast<int>( SearchDistance::NumSearchDistances ); ++distance )
  {
    const SmartUnicastAnnounce::SearchReach reach = SmartUnicastAnnounce::searchReach( own_entries, network_state.announceConfig(), static_cast<SearchDistance>( distance ),
                                                                                       network_state.searchesBeyondOwnNetwork() );
    steps.append( QVariantMap{ { QStringLiteral( "seconds" ), reach.seconds }, { QStringLiteral( "beyondOwnNetwork" ), reach.beyondOwnNetwork } } );
    addresses.append( reach.addresses );
  }
  const bool matters = addresses.constLast() > addresses.constFirst();
  if( steps == m_searchSteps && matters == m_searchDistanceMatters )
    return;

  m_searchSteps = steps;
  m_searchDistanceMatters = matters;
  emit searchStepsChanged();
}
