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
#include "Log.h"

#include <QOperatingSystemVersion>
#include <QSettings>

namespace
{

/** Where earlier builds kept the networks put off ("Later"), by their fingerprints: removed at construction. */
constexpr auto c_questionPutOffKey = "Networks/QuestionPutOff";

}

NetworkController::NetworkController( CoreClient& core_client, QSettings* settings, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "NetworkController" ) );
  // **Not kept**: a list of networks' fingerprints, which nothing reads any more.
  if( settings && settings->contains( QLatin1String( c_questionPutOffKey ) ) )
  {
    settings->remove( QLatin1String( c_questionPutOffKey ) );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "removed the networks an earlier build had put off";
  }

  connect( &m_coreClient, &CoreClient::firewallVerdictChanged, this, &NetworkController::firewallPromptComesChanged );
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
