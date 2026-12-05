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

void FirewallWatcher::setLanProfiles( int profiles ) noexcept
{
  m_lanProfiles = profiles;
}

int FirewallWatcher::lanProfilesOf( const QList<JoinedNetwork>& networks )
{
  int profiles = 0;
  for( const JoinedNetwork& network : networks )
    profiles |= FirewallFacts::profilesOfCategory( network.systemCategory == NetworkCategory::Private );
  return profiles;
}

FirewallWatcher::Verdict FirewallWatcher::verdict() const noexcept
{
  return m_judgement.verdict;
}

FirewallWatcher::Reason FirewallWatcher::reason() const noexcept
{
  return m_judgement.reason;
}

bool FirewallWatcher::isCertain() const noexcept
{
  return m_judgement.isCertain;
}

const QString& FirewallWatcher::programPath() const noexcept
{
  return m_programPath;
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

void FirewallWatcher::noteInboundLink( const QString& peer_host, const QString& local_host, int joined_networks )
{
  if( !keepsPeersOut( m_judgement.verdict ) || m_isDisproved )
    return;
  const QString verdict_name = SmartFirewallJudge::verdictName( m_judgement.verdict );
  if( joined_networks != 1 )
  {
    if( !m_isUndecidedInboundLogged )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "heard" << qPrintable( peer_host ) << "connect in to" << qPrintable( local_host )
                             << "although the verdict is" << qPrintable( verdict_name ) << "-- this computer is on" << joined_networks
                             << "networks and which one's profile let it in is not known: the verdict stays";
    m_isUndecidedInboundLogged = true;
    return;
  }
  m_isDisproved = true;
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "sets the verdict" << qPrintable( verdict_name ) << "aside:" << qPrintable( peer_host )
                         << "connected in to" << qPrintable( local_host ) << "-- the rules read are contradicted by a peer that came in,"
                         << "until the networks or the rules change";
  emit verdictChanged();
}

void FirewallWatcher::forgetDisproof()
{
  m_isUndecidedInboundLogged = false;
  if( !m_isDisproved )
    return;
  m_isDisproved = false;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no longer sets the verdict aside: the networks changed";
  emit verdictChanged();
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
  FirewallFacts facts = m_read.result();
  facts.lanProfiles = m_lanProfiles;
  const Judgement judged = SmartFirewallJudge::judgeWithReason( facts, m_tcpPort, m_udpPort, m_isListening );
  const Verdict verdict = heldBack( judged.verdict );
  const Judgement judgement = verdict == judged.verdict ? judged : Judgement{ verdict };
  const bool is_verdict_changed = judgement.verdict != m_judgement.verdict;
  const bool is_changed = judgement != m_judgement || facts.isAdministrator != m_facts.isAdministrator || facts.otherCopyPaths != m_facts.otherCopyPaths;
  m_facts = facts;
  m_judgement = judgement;
  if( is_verdict_changed )
  {
    if( m_isDisproved )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no longer sets the verdict aside: the rules read now say something else";
    m_isDisproved = false;
    m_isUndecidedInboundLogged = false;
  }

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
    const QString why = judgement.reason == Reason::None ? QString()
                                                         : QStringLiteral( "(%1%2) " ).arg( SmartFirewallJudge::reasonName( judgement.reason ),
                                                                                           judgement.isCertain ? QString() : QStringLiteral( ", uncertain" ) );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "verdict" << ( verdict == Verdict::Unknown ? QStringLiteral( "unknown" ) : SmartFirewallJudge::verdictName( verdict ) )
                         << qPrintable( why + QStringLiteral( "for TCP" ) ) << m_tcpPort << "and UDP" << m_udpPort << "--" << qPrintable( facts.summary() );
    // The one line a support question starts from, at the first verdict and at each change only.
    const QString warning = verdictWarning( judgement, facts, QFileInfo( m_programPath ).fileName() );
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
  if( m_judgement.verdict != Verdict::PromptComes || !m_isListening || m_isQuestionWaitOver )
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

QString FirewallWatcher::verdictWarning( const Judgement& judgement, const FirewallFacts& facts, const QString& program_file )
{
  switch( judgement.verdict )
  {
  case Verdict::Blocked:
  {
    QString why;
    switch( judgement.reason )
    {
    case Reason::BlockAllInbound:
      why = QStringLiteral( "\"Block all incoming connections\" is on: no allowed app is let in" );
      break;
    case Reason::BlockRule:
      why = QStringLiteral( "a block rule: the prompt refused or cancelled, or a security program's" );
      break;
    case Reason::RuleDisabled:
      why = QStringLiteral( "its rule is disabled" );
      break;
    case Reason::RuleOtherProfile:
      why = QStringLiteral( "its rule allows another profile only" );
      break;
    case Reason::OneProtocolOnly:
      why = QStringLiteral( "allowed for TCP or UDP only" );
      break;
    case Reason::NoRule:
    case Reason::None:
    case Reason::NumReasons:
      why = QStringLiteral( "no inbound rule for this path: the installer's rule missing, a copy started from elsewhere, or the prompt never answered" );
      break;
    }
    if( !judgement.isCertain )
      return QStringLiteral( "Windows Firewall may block incoming connections to %1 on the %2 profile (%3), though not certainly on our networks or past an allow rule for every program" )
        .arg( program_file, facts.currentProfileNames(), why );
    return QStringLiteral( "Windows Firewall blocks incoming connections to %1 on the %2 profile: no peer can connect to this PC, it can only connect out (%3)" )
      .arg( program_file, facts.currentProfileNames(), why );
  }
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

bool FirewallWatcher::keepsPeersOut( Verdict verdict ) noexcept
{
  return verdict == Verdict::Blocked || verdict == Verdict::ThirdParty || verdict == Verdict::Policy;
}
