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


#include "CorePublisher.h"
#include "Core.h"
#include "CoreStateNetwork.h"
#include "FirewallWatcher.h"
#include "Log.h"
#include "NetworkClassifier.h"

void CorePublisher::trackNetwork()
{
  // A network joined, left or classified, the firewall judged again, a
  // search distance chosen, a connection test's step: the domain is copied
  // again, whole, at the turn's end.
  const auto changed = [ this ]() { noteDirty( Domain::Network ); };
  connect( &m_core.networkClassifier(), &NetworkClassifier::joinedNetworksChanged, this, changed, Qt::DirectConnection );
  connect( &m_core.networkClassifier(), &NetworkClassifier::categoryChanged, this, changed, Qt::DirectConnection );
  connect( &m_core.networkClassifier(), &NetworkClassifier::classificationPersistRequested, this, changed, Qt::DirectConnection );
  connect( &m_core.firewallWatcher(), &FirewallWatcher::verdictChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::announceConfigChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::searchDistanceChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::connectionTestStepsChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::connectionTestFinished, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::savedDataLoaded, this, changed, Qt::DirectConnection ); // the stored classifications, loaded with no signal of their own
}

void CorePublisher::rebuildNetwork( CoreState& state ) const
{
  state.m_network = CoreStateNetwork::fromCore( m_core );
}

void CorePublisher::verifyNetwork( const CoreState& state ) const
{
  const QStringList differences = state.m_network.differences( CoreStateNetwork::fromCore( m_core ) );
  if( !differences.isEmpty() )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the networks changed with no signal, the published copy differs from a whole rebuild:"
                        << qPrintable( differences.join( QStringLiteral( ", " ) ) );
}
