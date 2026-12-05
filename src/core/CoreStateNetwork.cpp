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


#include "CoreStateNetwork.h"
#include "ConnectionTestRunner.h"
#include "Core.h"
#include "NetworkClassifier.h"

#include <QDir>

#include <algorithm>

CoreStateNetwork CoreStateNetwork::fromCore( const Core& core )
{
  CoreStateNetwork network;
  const NetworkClassifier& classifier = core.networkClassifier();
  network.m_joinedNetworks = classifier.joinedNetworks();
  network.m_classifications = classifier.classifications();
  const FirewallWatcher& firewall = core.firewallWatcher();
  network.m_firewallJudgement = { firewall.verdict(), firewall.reason(), firewall.isCertain() };
  network.m_firewallAllowedAppsFileName = firewall.allowedAppsFileName();
  network.m_firewallProgramPath = QDir::toNativeSeparators( firewall.programPath() );
  network.m_firewallIsAdministrator = firewall.facts().isAdministrator;
  network.m_firewallOtherCopyPaths = firewall.facts().otherCopyPaths;
  network.m_firewallDisproved = firewall.isDisproved();
  network.m_announceConfig = core.announceConfig();
  network.m_searchDistance = core.searchDistance();
  network.m_unansweredRunAddresses = core.unansweredRunAddresses();
  network.m_searchesBeyondOwnNetwork = core.searchesBeyondOwnNetwork();
  const ConnectionTestRunner& runner = core.connectionTestRunner();
  network.m_connectionTestRunning = runner.isRunning();
  network.m_connectionTestId = runner.testId();
  network.m_connectionTestHost = runner.host();
  network.m_connectionTestPort = runner.port();
  network.m_connectionTestSteps = runner.steps();
  network.m_connectionTestCause = runner.cause();
  return network;
}

NetworkClassification CoreStateNetwork::classification( const QString& network_id ) const
{
  const auto it = std::find_if( m_classifications.cbegin(), m_classifications.cend(), [ &network_id ]( const NetworkClassification& classification )
  {
    return classification.networkId == network_id;
  } );
  return it == m_classifications.cend() ? NetworkClassification() : *it;
}

QStringList CoreStateNetwork::differences( const CoreStateNetwork& whole ) const
{
  QStringList differences;
  if( m_joinedNetworks != whole.m_joinedNetworks )
    differences << QStringLiteral( "joinedNetworks" );
  // Compared as sets: the classifier keeps them in a hash.
  QList<NetworkClassification> mine = m_classifications;
  QList<NetworkClassification> theirs = whole.m_classifications;
  const auto by_id = []( const NetworkClassification& one, const NetworkClassification& other ) { return one.networkId < other.networkId; };
  std::sort( mine.begin(), mine.end(), by_id );
  std::sort( theirs.begin(), theirs.end(), by_id );
  if( mine != theirs )
    differences << QStringLiteral( "classifications" );
  if( m_firewallJudgement != whole.m_firewallJudgement )
    differences << QStringLiteral( "firewallJudgement" );
  if( m_firewallAllowedAppsFileName != whole.m_firewallAllowedAppsFileName )
    differences << QStringLiteral( "firewallAllowedAppsFileName" );
  if( m_firewallProgramPath != whole.m_firewallProgramPath )
    differences << QStringLiteral( "firewallProgramPath" );
  if( m_firewallIsAdministrator != whole.m_firewallIsAdministrator )
    differences << QStringLiteral( "firewallIsAdministrator" );
  if( m_firewallOtherCopyPaths != whole.m_firewallOtherCopyPaths )
    differences << QStringLiteral( "firewallOtherCopyPaths" );
  if( m_firewallDisproved != whole.m_firewallDisproved )
    differences << QStringLiteral( "firewallDisproved" );
  if( !( m_announceConfig == whole.m_announceConfig ) )
    differences << QStringLiteral( "announceConfig" );
  if( m_searchDistance != whole.m_searchDistance )
    differences << QStringLiteral( "searchDistance" );
  if( m_unansweredRunAddresses != whole.m_unansweredRunAddresses )
    differences << QStringLiteral( "unansweredRunAddresses" );
  if( m_searchesBeyondOwnNetwork != whole.m_searchesBeyondOwnNetwork )
    differences << QStringLiteral( "searchesBeyondOwnNetwork" );
  if( m_connectionTestRunning != whole.m_connectionTestRunning || m_connectionTestId != whole.m_connectionTestId || m_connectionTestHost != whole.m_connectionTestHost
      || m_connectionTestPort != whole.m_connectionTestPort || m_connectionTestSteps != whole.m_connectionTestSteps || m_connectionTestCause != whole.m_connectionTestCause )
    differences << QStringLiteral( "connectionTest" );
  return differences;
}
