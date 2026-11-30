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

#include "NetworkMonitor.h"
#include "Log.h"

#include <QNetworkInformation>

namespace
{

/**
 * BeeBEEP only ever needs LAN reachability for its own broadcast discovery,
 * never actual internet access -- Local and Site (see
 * QNetworkInformation::Reachability's declared order: Unknown, Disconnected,
 * Local, Site, Online) are both perfectly usable for that, so only
 * Disconnected/Unknown mean no usable interface at all.
 */
bool isUsableReachability( QNetworkInformation::Reachability reachability )
{
  return reachability >= QNetworkInformation::Reachability::Local;
}

} // anonymous namespace

NetworkMonitor::NetworkMonitor( QObject* parent )
  : QObject( parent )
{
  setObjectName( "NetworkMonitor" );

  // Loaded by the application's thread (CoreBootstrap::loadNetworkInformation()):
  // this one may be another, so the backend is only listened to, and its
  // value taken from the signal, never read from its object afterwards.
  const QNetworkInformation* info = QNetworkInformation::instance();
  if( !info )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "no QNetworkInformation backend loaded"
                            << "-- network availability will not be detected";
    return;
  }

  m_isUsable = isUsableReachability( info->reachability() ); // once, while the application's thread waits for Core to start
  m_wasOnline = m_isUsable;
  connect( info, &QNetworkInformation::reachabilityChanged, this, [ this ]( QNetworkInformation::Reachability reachability )
  {
    m_isUsable = isUsableReachability( reachability );
    onReachabilityChanged();
  } );
}

NetworkMonitor::~NetworkMonitor() = default;

bool NetworkMonitor::isOnline() const
{
  return m_isUsable;
}
