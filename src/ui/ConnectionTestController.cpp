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

#include "ConnectionTestController.h"
#include "CoreClient.h"
#include "HostEndpoint.h"

ConnectionTestController::ConnectionTestController( CoreClient& core_client, QObject* parent )
  : QObject( parent ),
    m_coreClient( core_client )
{
  setObjectName( "ConnectionTestController" );
  connect( &m_coreClient, &CoreClient::connectionTestStepsChanged, this, &ConnectionTestController::onStepsChanged );
  connect( &m_coreClient, &CoreClient::connectionTestFinished, this, &ConnectionTestController::onFinished );
}

bool ConnectionTestController::isRunning() const
{
  return isFollowed() && network().isConnectionTestRunning();
}

bool ConnectionTestController::hasResult() const
{
  return isFollowed();
}

QString ConnectionTestController::host() const
{
  return isFollowed() ? network().connectionTestHost() : QString();
}

int ConnectionTestController::port() const
{
  return isFollowed() ? network().connectionTestPort() : 0;
}

QVariantList ConnectionTestController::steps() const
{
  QVariantList steps;
  if( !isFollowed() )
    return steps;
  for( const ConnectionTestStep& step : network().connectionTestSteps() )
  {
    steps.append( QVariantMap{ { QStringLiteral( "step" ), ConnectionTestStep::stepName( step.step ) },
                               { QStringLiteral( "verdict" ), ConnectionTestStep::verdictName( step.verdict ) },
                               { QStringLiteral( "code" ), step.code },
                               { QStringLiteral( "details" ), step.details } } );
  }
  return steps;
}

QString ConnectionTestController::cause() const
{
  return isFollowed() ? network().connectionTestCause() : QString();
}

QString ConnectionTestController::start( const QString& host, int port )
{
  bool parsed = false;
  HostEndpoint endpoint = HostEndpoint::fromString( host, &parsed );
  if( !parsed || ( endpoint.port == 0 && ( port <= 0 || port > 65535 ) ) )
    return QStringLiteral( "invalidAddress" );
  if( endpoint.port == 0 )
    endpoint.port = static_cast<quint16>( port );

  m_coreClient.startConnectionTest( endpoint, this, [ this ]( const std::pair<QUuid, QString>& answer )
  {
    if( answer.first.isNull() )
    {
      emit startRefused( answer.second );
      return;
    }
    // After the turn's state: the steps the start made are published already.
    m_testId = answer.first;
    m_said.clear();
    emit changed();
  } );
  return QString();
}

void ConnectionTestController::reset()
{
  if( m_testId.isNull() )
    return;
  m_testId = QUuid();
  m_said.clear();
  emit changed();
}

void ConnectionTestController::onStepsChanged( const QUuid& test_id )
{
  // Replayed for the start's own turn too, before its answer sets
  // m_testId: that first list is read when the answer says changed().
  if( test_id != m_testId )
    return;

  const QList<ConnectionTestStep> steps = network().connectionTestSteps();
  while( m_said.size() < steps.size() )
    m_said.append( QString() );
  emit changed();
  for( qsizetype index = 0; index < steps.size(); ++index )
  {
    const ConnectionTestStep& step = steps.at( index );
    if( step.verdict == ConnectionTestStep::Verdict::Pending )
      continue;
    const QString said = ConnectionTestStep::verdictName( step.verdict ) + QLatin1Char( '/' ) + step.code;
    if( m_said.at( index ) == said )
      continue;
    m_said[ index ] = said;
    emit stepCompleted( static_cast<int>( index ) );
  }
}

void ConnectionTestController::onFinished( const QUuid& test_id )
{
  if( test_id != m_testId )
    return;
  emit changed();
  emit finished();
}

bool ConnectionTestController::isFollowed() const
{
  return !m_testId.isNull() && network().connectionTestId() == m_testId;
}

const CoreStateNetwork& ConnectionTestController::network() const noexcept
{
  return m_coreClient.state().network();
}
