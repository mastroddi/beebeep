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

#include "BonjourDiscoverer.h"
#include "BonjourBackendInterface.h"
#include "BonjourTxtRecord.h"
#include "Log.h"
#include "NetworkDiscoveryProtocol.h"

#include <QRandomGenerator>
#include <QtEndian>

#include <algorithm>

BonjourDiscoverer::BonjourDiscoverer( BonjourBackendInterface& backend, QObject* parent )
  : QObject( parent )
  , m_backend( backend )
  , m_retryTimer( this )
{
  setObjectName( "BonjourDiscoverer" );
  m_retryTimer.setSingleShot( true );
  connect( &m_retryTimer, &QTimer::timeout, this, &BonjourDiscoverer::retryLostRequests );
}

BonjourDiscoverer::~BonjourDiscoverer()
{
  stop();
}

bool BonjourDiscoverer::start( quint16 listen_port )
{
  if( m_isActive )
    return true;

  m_listenPort = listen_port;
  m_requestedInstanceName = QStringLiteral( "BeeBEEP-%1" ).arg( QRandomGenerator::global()->generate64(), 16, 16, QLatin1Char( '0' ) );
  m_registeredInstanceName.clear();
  m_isRegistrationLost = false;
  m_isBrowsingLost = false;
  m_retryDelayMs = m_firstRetryDelayMs;
  m_backend.setObserver( this );

  // Withheld, browsing alone says whether Bonjour is here.
  if( !m_isRegistrationWithheld && !registerService() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "Bonjour is not available here";
    m_backend.setObserver( nullptr );
    return false;
  }

  if( !m_backend.startBrowsing() )
  {
    if( m_isRegistrationWithheld )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "Bonjour is not available here";
    else
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to browse for Bonjour services";
    m_backend.unregisterService();
    m_backend.setObserver( nullptr );
    return false;
  }

  m_isActive = true;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "publishing" << qPrintable( m_requestedInstanceName ) << "on port" << listen_port << "and browsing";
  return true;
}

void BonjourDiscoverer::stop()
{
  if( !m_isActive )
    return;

  m_retryTimer.stop();
  m_isRegistrationLost = false;
  m_isBrowsingLost = false;
  m_backend.stopBrowsing();
  m_backend.unregisterService();
  m_backend.setObserver( nullptr );
  m_isActive = false;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "stopped";
  setLocalNetworkDenied( false ); // nothing asks any more: no answer to tell
}

bool BonjourDiscoverer::isActive() const noexcept
{
  return m_isActive;
}

void BonjourDiscoverer::setRetryDelays( int first_msecs, int max_msecs )
{
  const int first = std::max( 1, first_msecs );
  const int longest = std::max( first, max_msecs );
  if( first == m_firstRetryDelayMs && longest == m_maxRetryDelayMs )
    return; // another announce parameter changed: the pauses already grown stay

  m_firstRetryDelayMs = first;
  m_maxRetryDelayMs = longest;
  m_retryDelayMs = m_firstRetryDelayMs;
}

bool BonjourDiscoverer::registerService()
{
  return m_backend.registerService( m_requestedInstanceName, m_listenPort, BonjourTxtRecord::pack( NetworkDiscoveryProtocol::c_protocolVersion ) );
}

void BonjourDiscoverer::setDeniedRetryDelay( int msecs )
{
  m_deniedRetryDelayMs = std::max( 1, msecs );
}

bool BonjourDiscoverer::isLocalNetworkDenied() const noexcept
{
  return m_isLocalNetworkDenied;
}

void BonjourDiscoverer::retryNow()
{
  if( !m_isActive || !m_isLocalNetworkDenied || !( m_isRegistrationLost || m_isBrowsingLost ) )
    return;
  m_retryTimer.stop();
  retryLostRequests();
}

void BonjourDiscoverer::setLocalNetworkDenied( bool denied )
{
  if( denied == m_isLocalNetworkDenied )
    return;
  m_isLocalNetworkDenied = denied;
  if( denied )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "the system refuses Bonjour by policy -- on macOS and iOS the Local Network permission refused";
  else
    qCInfo( lcNetwork ) << qPrintable( objectName() ) << "the system allows Bonjour again -- the Local Network permission given";
  emit localNetworkDeniedChanged( denied );
}

void BonjourDiscoverer::onServiceRegistered( const QString& instance_name )
{
  m_registeredInstanceName = instance_name;
  m_retryDelayMs = m_firstRetryDelayMs; // the daemon answers again
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "registered as" << qPrintable( instance_name );
  setLocalNetworkDenied( false );
}

void BonjourDiscoverer::onServiceResolved( const QString& instance_name, const QHostAddress& host_address, quint16 port, const QByteArray& txt_record )
{
  if( !m_isActive || instance_name == m_requestedInstanceName || instance_name == m_registeredInstanceName )
    return;
  if( host_address.isNull() || port == 0 )
    return;

  quint8 discovery_version = 0;
  if( BonjourTxtRecord::unpackDiscoveryVersion( txt_record, discovery_version ) )
  {
    const NetworkAddress network_address( host_address, port );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "found" << qPrintable( instance_name ) << "over Bonjour at" << qPrintable( network_address.toString() );
    emit peerFound( network_address );
    return;
  }

  const NetworkAddress network_address( host_address, qbswap( port ) );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "found old peer" << qPrintable( instance_name ) << "over Bonjour at" << qPrintable( network_address.toString() );
  emit legacyPeerFound( network_address );
}

void BonjourDiscoverer::onRequestFailed( Request request, bool policy_denied )
{
  if( !m_isActive )
    return;

  if( request == Request::Registration )
    m_isRegistrationLost = true;
  else
    m_isBrowsingLost = true;
  if( policy_denied )
  {
    // Said at once, asked again soon and on a pause that never grows: the person may allow it any moment.
    setLocalNetworkDenied( true );
    if( !m_retryTimer.isActive() || m_retryTimer.interval() > m_deniedRetryDelayMs )
      m_retryTimer.start( m_deniedRetryDelayMs );
    return;
  }
  if( !m_retryTimer.isActive() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "lost its" << ( request == Request::Registration ? "registration" : "browsing" )
                           << "-- asking again in" << m_retryDelayMs << "ms";
    m_retryTimer.start( m_retryDelayMs );
  }
}

void BonjourDiscoverer::retryLostRequests()
{
  if( !m_isActive )
    return;

  if( m_isRegistrationLost && ( m_isRegistrationWithheld || registerService() ) )
    m_isRegistrationLost = false;
  if( m_isBrowsingLost && m_backend.startBrowsing() )
    m_isBrowsingLost = false;

  // Longer each time, until a confirmed registration says the daemon is back:
  // a request accepted now may still fail again at once.
  if( !m_isLocalNetworkDenied ) // refused by policy: the pause of its own, the ordinary one back once it clears
    m_retryDelayMs = std::min( m_retryDelayMs * 2, m_maxRetryDelayMs );
  if( m_isRegistrationLost || m_isBrowsingLost )
  {
    const int delay_ms = m_isLocalNetworkDenied ? m_deniedRetryDelayMs : m_retryDelayMs;
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not publish or browse again -- next attempt in" << delay_ms << "ms";
    m_retryTimer.start( delay_ms );
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "publishing" << qPrintable( m_requestedInstanceName ) << "and browsing again";
}

void BonjourDiscoverer::setRegistrationWithheld( bool withheld )
{
  if( withheld == m_isRegistrationWithheld )
    return;
  m_isRegistrationWithheld = withheld;
  if( !m_isActive )
    return; // start() reads it

  if( withheld )
  {
    m_isRegistrationLost = false;
    m_backend.unregisterService();
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "withdraws its registration -- browsing only";
    return;
  }
  if( !registerService() )
  {
    m_isRegistrationLost = true;
    m_retryTimer.start( m_retryDelayMs );
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "publishing" << qPrintable( m_requestedInstanceName ) << "again";
}
