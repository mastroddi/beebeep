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


#include "SupportFacts.h"
#include "BluetoothSearchProblemWords.h"
#include "Core.h"
#include "MeshStatsJson.h"
#include "NetworkStartProblemWords.h"
#include "NetworkStatsJson.h"
#include "SmartFirewallJudge.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonArray>
#include <QSet>
#include <QSysInfo>
#include <QTimeZone>

namespace
{
QString categoryName( NetworkCategory category )
{
  switch( category )
  {
    case NetworkCategory::Public: return QStringLiteral( "Public" );
    case NetworkCategory::Private: return QStringLiteral( "Private" );
    default: return QStringLiteral( "Unclassified" );
  }
}

QString searchDistanceName( SearchDistance distance )
{
  switch( distance )
  {
    case SearchDistance::Near: return QStringLiteral( "Near" );
    case SearchDistance::Medium: return QStringLiteral( "Medium" );
    case SearchDistance::Far: return QStringLiteral( "Far" );
    default: return QStringLiteral( "Unknown" );
  }
}

QJsonObject aboutObject( const QDateTime& made_at )
{
  return QJsonObject{
    { "application", QCoreApplication::applicationName() },
    { "version", QCoreApplication::applicationVersion() },
#ifdef QT_NO_DEBUG
    { "build", QStringLiteral( "release" ) },
#else
    { "build", QStringLiteral( "debug" ) },
#endif
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    { "legacyBridgeBuilt", true },
#else
    { "legacyBridgeBuilt", false },
#endif
    { "qt", QString::fromLatin1( qVersion() ) },
    { "system", QSysInfo::prettyProductName() },
    { "kernel", QSysInfo::kernelType() + QLatin1Char( ' ' ) + QSysInfo::kernelVersion() },
    { "cpu", QSysInfo::currentCpuArchitecture() },
    { "abi", QSysInfo::buildAbi() },
    { "madeAt", made_at.toString( Qt::ISODateWithMs ) },
    { "utcOffsetSecs", made_at.offsetFromUtc() }
  };
}

QJsonObject networksObject( const Core& core )
{
  const NetworkClassifier& classifier = core.networkClassifier();
  QSet<QString> joined_ids;
  QJsonArray joined_networks;
  for( const JoinedNetwork& joined : classifier.joinedNetworks() )
  {
    joined_ids.insert( joined.networkId );
    joined_networks.append( QJsonObject{ { "networkId", joined.networkId }, { "name", joined.name } } );
  }
  QJsonArray networks;
  for( const NetworkClassification& classification : classifier.classifications() )
  {
    networks.append( QJsonObject{
      { "networkId", classification.networkId },
      { "name", classification.name },
      { "category", categoryName( classification.category ) },
      { "decidedBySystem", classification.decidedBySystem },
      { "decidedByRule", classification.decidedByRule },
      { "joined", joined_ids.contains( classification.networkId ) },
      { "firstSeen", classification.firstSeen.isValid() ? classification.firstSeen.toMSecsSinceEpoch() : 0 },
      { "lastSeen", classification.lastSeen.isValid() ? classification.lastSeen.toMSecsSinceEpoch() : 0 } } );
  }
  return QJsonObject{ { "joinedNetworks", joined_networks }, { "networks", networks } };
}

QJsonObject stateObject( const Core& core )
{
  const User& local = core.userManager().localUser();
  const SearchMechanisms mechanisms = core.searchMechanisms();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  const bool legacy_bridge_enabled = core.legacyBridgeEnabled();
#else
  const bool legacy_bridge_enabled = false; // a build with no bridge: the key stays, so every file has one shape
#endif
  return QJsonObject{
    { "localUuid", local.privateUuid().toString( QUuid::WithoutBraces ) },
    { "displayName", local.profile().displayName() },
    { "listenPort", core.localListenPort() },
    { "onlineUserCount", core.userManager().countOnlineUsers() },
    { "firewall", SmartFirewallJudge::verdictName( core.firewallWatcher().verdict() ) },
    { "firewallDisproved", core.firewallWatcher().isDisproved() },
    { "networkStartProblem", NetworkStartProblemWords::problemWord( core.networkStartProblem() ) },
    { "bluetoothSearchProblem", BluetoothSearchProblemWords::problemWord( core.bluetoothSearchProblem() ) },
    { "searchDistance", searchDistanceName( core.searchDistance() ) },
    { "searchesBeyondOwnNetwork", core.searchesBeyondOwnNetwork() },
    { "announcesOnlyOnPrivateNetworks", core.announcesOnlyOnPrivateNetworks() },
    { "searchByNetwork", mechanisms.network },
    { "searchByBluetooth", mechanisms.bluetooth },
    { "searchByMulticast", mechanisms.multicast },
    { "legacyBridgeEnabled", legacy_bridge_enabled },
    { "bonjour", core.useBonjour() },
    { "preferIPv6", core.preferIPv6() },
    { "powerSaving", core.isPowerSaving() },
    { "lowDiskSpace", core.isLowDiskSpace() },
    { "cacheUnavailable", core.isCacheUnavailable() },
    { "identityUnavailable", core.isIdentityUnavailable() },
    { "dataFolderUnwritable", core.isDataFolderUnwritable() },
    { "dataFolderNotPrivate", core.isDataFolderNotPrivate() },
    { "otherPasswordHosts", QJsonArray::fromStringList( core.otherPasswordHosts() ) },
    { "localNetworkUnreachable", core.isLocalNetworkUnreachable() },
    { "previousExit", core.previousExitReason() }
  };
}

QJsonArray peersArray( const Core& core )
{
  QJsonArray peers;
  for( const User& user : core.userManager().remoteUsers() )
  {
    const User hop = core.userManager().findUser( core.reportedRelayHopFor( user.id() ) );
    peers.append( QJsonObject{
      { "uuid", user.privateUuid().toString( QUuid::WithoutBraces ) },
      { "displayName", user.profile().displayName() },
      { "status", user.status() == User::Online ? QStringLiteral( "Online" ) : QStringLiteral( "Offline" ) },
      { "appVersion", user.systemInfo().appVersion() },
      { "operatingSystem", user.systemInfo().operatingSystem() },
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
      { "isLegacy", core.isLegacyPeer( user.id() ) },
#else
      { "isLegacy", false },
#endif
      { "notResponding", core.isUserNotResponding( user.id() ) },
      { "overBluetooth", core.isOverBluetooth( user.id() ) },
      { "relayHop", hop.isValid() ? hop.privateUuid().toString( QUuid::WithoutBraces ) : QString() },
      { "queuedMessages", core.queuedMessageCount( user.id() ) },
      { "lastConnection", user.lastConnection().isValid() ? user.lastConnection().toMSecsSinceEpoch() : 0 },
      { "hidden", user.isHidden() } } );
  }
  return peers;
}
}

SupportFacts SupportFacts::fromCore( Core& core )
{
  SupportFacts facts;
  facts.madeAt = QDateTime::currentDateTime();
  facts.about = aboutObject( facts.madeAt );
  facts.state = stateObject( core );
  facts.networks = networksObject( core );
  facts.networkStats = NetworkStatsJson::of( core );
  facts.meshStats = MeshStatsJson::of( core.meshStats() );
  facts.peers = peersArray( core );
  facts.settingsFilePath = core.settingsFilePath();
  // The log is written beside the settings: both live in the data folder.
  facts.logFolder = facts.settingsFilePath.isEmpty() ? QString() : QFileInfo( facts.settingsFilePath ).absolutePath();
  facts.dataFolder = facts.logFolder; // the logs live in the data folder itself
  facts.rcFilePath = core.rcFilePath();
  facts.hostsFilePaths = core.hostsFilePaths();
  facts.destinationFolder = core.downloadFolder();
  return facts;
}
