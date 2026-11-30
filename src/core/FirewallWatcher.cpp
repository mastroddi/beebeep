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

#include "FirewallWatcher.h"
#include "FirewallProbeInterface.h"
#include "Log.h"

#include <QFileInfo>
#include <QtConcurrent>

FirewallWatcher::FirewallWatcher( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "FirewallWatcher" ) );
  m_recheckTimer.setInterval( c_recheckIntervalMsecs );
  connect( &m_recheckTimer, &QTimer::timeout, this, &FirewallWatcher::recheck );
  m_questionTimer.setSingleShot( true );
  m_questionTimer.setInterval( c_questionWaitMsecs );
  connect( &m_questionTimer, &QTimer::timeout, this, &FirewallWatcher::onQuestionWaitOver );
  connect( &m_read, &QFutureWatcher<FirewallFacts>::finished, this, &FirewallWatcher::onReadFinished );
}

FirewallWatcher::~FirewallWatcher()
{
  m_read.waitForFinished();
}

void FirewallWatcher::setProbe( FirewallProbeInterface* probe, const QString& program_path )
{
  if( !probe )
    m_read.waitForFinished();
  mp_probe = probe;
  m_programPath = program_path;
}

void FirewallWatcher::setDiscoveryPort( quint16 udp_port ) noexcept
{
  m_udpPort = udp_port;
}

FirewallWatcher::Verdict FirewallWatcher::verdict() const noexcept
{
  return m_verdict;
}

const FirewallFacts& FirewallWatcher::facts() const noexcept
{
  return m_facts;
}

QString FirewallWatcher::allowedAppsFileName() const
{
  if( !m_facts.isRead || m_facts.hasInstallerRule() )
    return QString();
  // The path is Windows', and this class is also tested where a backslash is no separator.
  return QFileInfo( QString( m_programPath ).replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) ) ).fileName();
}

bool FirewallWatcher::isRecheckScheduled() const noexcept
{
  return m_recheckTimer.isActive();
}

bool FirewallWatcher::isQuestionPending() const noexcept
{
  return m_isQuestionPending;
}

void FirewallWatcher::setQuestionWaitMsecs( int msecs )
{
  m_questionTimer.setInterval( msecs );
}

void FirewallWatcher::onListening( quint16 tcp_port )
{
  // A new listen is a new question of Windows: an earlier one's wait that ran out says nothing of it.
  if( tcp_port != m_tcpPort )
    m_isQuestionWaitOver = false;
  m_tcpPort = tcp_port;
  m_isListening = tcp_port != 0;
  recheck();
}

void FirewallWatcher::recheck()
{
  if( !mp_probe || !m_isListening )
    return;
  if( m_read.isRunning() )
  {
    m_isReadAgainAsked = true;
    return;
  }
  startRead();
}

void FirewallWatcher::readBeforeListening()
{
  if( !mp_probe || m_isListening || m_read.isRunning() )
    return;
  startRead();
}

void FirewallWatcher::startRead()
{
  m_isReadAgainAsked = false;
  FirewallProbeInterface* probe = mp_probe;
  using Promise = QPromise<FirewallFacts>;
  m_read.setFuture( QtConcurrent::run( ThreadHandOff::wrapTask<Promise>(
    [ probe, program_path = m_programPath, tcp_port = m_tcpPort, udp_port = m_udpPort, handed = m_read.handed() ]( Promise& promise )
  {
    promise.addResult( probe->read( program_path, tcp_port, udp_port ) );
    handed.release();
  } ) ) );
}

void FirewallWatcher::onReadFinished()
{
  m_read.handed().acquire();
  const FirewallFacts facts = m_read.result();
  const Verdict verdict = heldBack( SmartFirewallJudge::judge( facts, m_tcpPort, m_udpPort, m_isListening ) );
  const bool is_changed = verdict != m_verdict;
  m_facts = facts;
  m_verdict = verdict;

  if( isShownToThePerson( verdict ) )
  {
    const int interval = m_isQuestionPending ? c_questionRecheckIntervalMsecs : c_recheckIntervalMsecs;
    if( !m_recheckTimer.isActive() || m_recheckTimer.interval() != interval )
      m_recheckTimer.start( interval );
  }
  else
  {
    m_recheckTimer.stop();
  }

  if( is_changed )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "verdict" << ( verdict == Verdict::Unknown ? QStringLiteral( "unknown" ) : SmartFirewallJudge::verdictName( verdict ) )
                         << "for TCP" << m_tcpPort << "and UDP" << m_udpPort << "--" << qPrintable( facts.summary() );
    // The one line a support question starts from, at the first verdict and at each change only.
    const QString warning = verdictWarning( verdict, facts, QFileInfo( m_programPath ).fileName() );
    if( !warning.isEmpty() )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << qPrintable( warning );
  }

  if( m_isReadAgainAsked )
    startRead();

  if( is_changed )
    emit verdictChanged();
}

FirewallWatcher::Verdict FirewallWatcher::heldBack( Verdict judged )
{
  if( judged != Verdict::Blocked )
  {
    if( m_isQuestionPending )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "sees Windows' question answered: the rules no longer block";
    m_isQuestionPending = false;
    m_questionTimer.stop();
    return judged;
  }
  if( m_isQuestionPending )
    return Verdict::PromptComes;
  if( m_verdict != Verdict::PromptComes || !m_isListening || m_isQuestionWaitOver )
    return judged;
  // No rule at all before our listen, a block pair right after it: the pair Windows writes as it asks.
  m_isQuestionPending = true;
  m_questionTimer.start();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "holds Blocked back for up to" << m_questionTimer.interval()
                       << "ms: Windows' question is open, its block pair is not an answer yet";
  return Verdict::PromptComes;
}

void FirewallWatcher::onQuestionWaitOver()
{
  if( !m_isQuestionPending )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "believes the block pair: no Allow within" << m_questionTimer.interval() << "ms (Cancel, or no answer)";
  m_isQuestionPending = false;
  m_isQuestionWaitOver = true;
  recheck();
}

bool FirewallWatcher::isShownToThePerson( Verdict verdict ) noexcept
{
  switch( verdict )
  {
  case Verdict::Blocked:
  case Verdict::PromptComes:
  case Verdict::ThirdParty:
  case Verdict::Policy:
    return true;
  default:
    return false;
  }
}

QString FirewallWatcher::verdictWarning( Verdict verdict, const FirewallFacts& facts, const QString& program_file )
{
  switch( verdict )
  {
  case Verdict::Blocked:
    return QStringLiteral( "Windows Firewall blocks incoming connections to %1 on the %2 profile: no peer can connect to this PC, it can only connect out (%3)" )
      .arg( program_file, facts.currentProfileNames(),
            facts.hasEnabledBlockRule() ? QStringLiteral( "a block rule: the prompt refused or cancelled" )
                                        : QStringLiteral( "no inbound rule: the portable zip, or the prompt never answered" ) );
  case Verdict::Policy:
    return QStringLiteral( "An administrator's policy sets this PC's firewall on the %1 profile: peers may not be able to connect to this PC, it can still connect out (ask whoever manages it)" )
      .arg( facts.currentProfileNames() );
  case Verdict::ThirdParty:
    return QStringLiteral( "Another security program controls this PC's firewall: peers may not be able to connect to this PC, it can still connect out (allow %1 in that program)" )
      .arg( program_file );
  case Verdict::Unknown:
  case Verdict::Open:
  case Verdict::Allowed:
  case Verdict::PromptComes:
  case Verdict::NumVerdicts:
    break;
  }
  return QString();
}
