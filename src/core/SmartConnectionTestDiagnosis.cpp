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

#include "SmartConnectionTestDiagnosis.h"

#include <QStringList>

#include <algorithm>

namespace
{

using Step = ConnectionTestStep::Step;
using Verdict = ConnectionTestStep::Verdict;

ConnectionTestStep makeStep( Step step, Verdict verdict, const QString& code = QString(), const QVariantMap& details = QVariantMap() )
{
  ConnectionTestStep result;
  result.step = step;
  result.verdict = verdict;
  result.code = code;
  result.details = details;
  return result;
}

/** A step that cannot run because the one it needs did not pass: still waiting while that one waits, else skipped. */
ConnectionTestStep afterNotPassed( Step step, const ConnectionTestStep& needed )
{
  return makeStep( step, needed.verdict == Verdict::Pending ? Verdict::Pending : Verdict::Skipped );
}

/** Our own Bye, when it refused the peer's Hello for its seal: another password (or a newer format) on the other side. Any other Bye of ours says nothing of who answered. */
std::optional<LinkByeReason> sealRefusal( const std::optional<LinkByeReason>& sent_bye_reason )
{
  if( sent_bye_reason == LinkByeReason::NetworkPasswordMismatch || sent_bye_reason == LinkByeReason::HelloSealNewer )
    return sent_bye_reason;
  return std::nullopt;
}

} // anonymous namespace

QList<ConnectionTestStep> SmartConnectionTestDiagnosis::steps( const ConnectionTestFacts& facts )
{
  const ConnectionTestStep name = nameStep( facts );
  const ConnectionTestStep tcp = tcpStep( facts, name );
  const ConnectionTestStep answerer = answererStep( facts, tcp );
  return { name, placeStep( facts, name ), tcp, answerer, theirViewStep( facts, answerer ), wayBackStep( facts, answerer ), ourSideStep( facts ) };
}

QString SmartConnectionTestDiagnosis::cause( const ConnectionTestFacts& facts, const QList<ConnectionTestStep>& steps )
{
  if( !isFinished( steps ) )
    return QString();

  for( const ConnectionTestStep& step : steps )
  {
    if( step.verdict != Verdict::Failed )
      continue;

    switch( step.step )
    {
    case Step::Name:
      return step.code == QLatin1String( "onlyThisDevice" ) ? QStringLiteral( "thisDevice" ) : QStringLiteral( "checkName" );
    case Step::Tcp:
      if( step.code == QLatin1String( "notAllowed" ) || step.code == QLatin1String( "blocked" ) )
        return step.code;
      if( step.code == QLatin1String( "refused" ) )
        return QStringLiteral( "notRunning" );
      if( step.code == QLatin1String( "unreachable" ) )
        return facts.isOnOwnNetwork ? QStringLiteral( "notThere" ) : QStringLiteral( "routerOrVpn" );
      return facts.isOnOwnNetwork ? QStringLiteral( "firewallOrIsolation" ) : QStringLiteral( "routerOrVpn" );
    case Step::Answerer:
      if( step.code == QLatin1String( "otherPassword" ) )
        return QStringLiteral( "networkPassword" );
      if( step.code == QLatin1String( "outOfSight" ) )
        return QStringLiteral( "noSharedCircle" );
      if( step.code == QLatin1String( "incompatible" ) )
        return QStringLiteral( "incompatibleSettings" );
      if( step.code == QLatin1String( "notAskedWithPassword" ) )
        return facts.isLegacySearchSilent ? QStringLiteral( "olderNotReached" ) : QStringLiteral( "olderDialsIn" ); // no way out to promise where no search reaches a 5.x
      return QStringLiteral( "otherProgram" );
    case Step::WayBack:
      // Whatever stopped the answerer's dial is on our side of the path:
      // this machine's firewall when it says so, else a network that
      // carries one direction only (a NAT, a client isolation that lets
      // one side through).
      return facts.firewallVerdict == SmartFirewallJudge::Verdict::Blocked ? QStringLiteral( "ourFirewall" ) : QStringLiteral( "oneWay" );
    case Step::OurSide:
      return QStringLiteral( "notListening" );
    case Step::Place:
    case Step::TheirView:
    case Step::NumSteps:
      break; // never Failed
    }
  }
  return QStringLiteral( "none" );
}

bool SmartConnectionTestDiagnosis::isFinished( const QList<ConnectionTestStep>& steps )
{
  return std::ranges::none_of( steps, []( const ConnectionTestStep& step ) { return step.verdict == Verdict::Pending; } );
}

ConnectionTestStep SmartConnectionTestDiagnosis::nameStep( const ConnectionTestFacts& facts )
{
  if( facts.isLiteralAddress )
    return makeStep( Step::Name, Verdict::Passed, QStringLiteral( "address" ), { { QStringLiteral( "addresses" ), QStringList{ facts.host } } } );
  if( !facts.isLookupDone )
    return makeStep( Step::Name, Verdict::Pending );

  if( facts.dialedAddress.isHostAddressValid() )
  {
    QStringList addresses;
    for( const QHostAddress& address : facts.lookedUpAddresses )
      addresses.append( address.toString() );
    return makeStep( Step::Name, Verdict::Passed, QStringLiteral( "found" ),
                     { { QStringLiteral( "addresses" ), addresses }, { QStringLiteral( "chosen" ), facts.dialedAddress.hostAddress().toString() } } );
  }
  return makeStep( Step::Name, Verdict::Failed, facts.isOnlyThisDevice ? QStringLiteral( "onlyThisDevice" ) : QStringLiteral( "notFound" ) );
}

ConnectionTestStep SmartConnectionTestDiagnosis::placeStep( const ConnectionTestFacts& facts, const ConnectionTestStep& name )
{
  if( name.verdict != Verdict::Passed )
    return afterNotPassed( Step::Place, name );
  if( !facts.dialedAddress.isHostAddressValid() )
    return makeStep( Step::Place, Verdict::Pending );
  if( facts.isDialedAddressThisDevice )
    return makeStep( Step::Place, Verdict::Info, QStringLiteral( "thisDevice" ) );
  if( facts.isOnOwnNetwork )
    return makeStep( Step::Place, Verdict::Info, QStringLiteral( "ownNetwork" ), { { QStringLiteral( "network" ), facts.ownNetworkName } } );
  return makeStep( Step::Place, Verdict::Info, QStringLiteral( "elsewhere" ) );
}

ConnectionTestStep SmartConnectionTestDiagnosis::tcpStep( const ConnectionTestFacts& facts, const ConnectionTestStep& name )
{
  if( name.verdict != Verdict::Passed )
    return afterNotPassed( Step::Tcp, name );

  const QVariantMap timed = { { QStringLiteral( "msecs" ), facts.connectMsecs } };
  switch( facts.dialEnding )
  {
  case ConnectionTestFacts::DialEnding::NotYet:
    return makeStep( Step::Tcp, Verdict::Pending );
  case ConnectionTestFacts::DialEnding::NotAllowed:
    return makeStep( Step::Tcp, Verdict::Failed, QStringLiteral( "notAllowed" ) );
  case ConnectionTestFacts::DialEnding::Blocked:
    return makeStep( Step::Tcp, Verdict::Failed, QStringLiteral( "blocked" ) );
  case ConnectionTestFacts::DialEnding::AlreadyConnected:
    return makeStep( Step::Tcp, Verdict::Passed, QStringLiteral( "alreadyConnected" ) );
  case ConnectionTestFacts::DialEnding::Handshaked:
    return makeStep( Step::Tcp, Verdict::Passed, QStringLiteral( "connected" ), timed );
  case ConnectionTestFacts::DialEnding::Ended:
    break;
  }

  // Whatever happened after it, a connection that was accepted proves the
  // path and the port: who answered is the next step's question.
  if( facts.dialEndFacts.reachedPeer )
    return makeStep( Step::Tcp, Verdict::Passed, QStringLiteral( "connected" ), timed );
  if( !facts.dialOutcome.has_value() )
    return makeStep( Step::Tcp, Verdict::Failed, QStringLiteral( "noAnswer" ) );
  switch( *facts.dialOutcome )
  {
  case DialOutcome::Refused:
    return makeStep( Step::Tcp, Verdict::Failed, QStringLiteral( "refused" ) );
  case DialOutcome::Unreachable:
    return makeStep( Step::Tcp, Verdict::Failed, QStringLiteral( "unreachable" ) );
  case DialOutcome::Handshaked:
  case DialOutcome::ClosedBeforeHello:
    return makeStep( Step::Tcp, Verdict::Passed, QStringLiteral( "connected" ), timed );
  case DialOutcome::Timeout:
  case DialOutcome::NumDialOutcomes:
    break;
  }
  return makeStep( Step::Tcp, Verdict::Failed, QStringLiteral( "noAnswer" ) );
}

ConnectionTestStep SmartConnectionTestDiagnosis::answererStep( const ConnectionTestFacts& facts, const ConnectionTestStep& tcp )
{
  if( tcp.verdict != Verdict::Passed )
    return afterNotPassed( Step::Answerer, tcp );

  if( facts.dialEnding == ConnectionTestFacts::DialEnding::AlreadyConnected || facts.dialEnding == ConnectionTestFacts::DialEnding::Handshaked )
  {
    // Its circles judged us after the handshake and closed the link: a
    // BeeBEEP that is there, for which we do not exist.
    if( facts.linkEndedBye.has_value() && !facts.reply.has_value()
        && ( *facts.linkEndedBye == LinkByeReason::OutOfSight || *facts.linkEndedBye == LinkByeReason::SightNotDeclared ) )
      return makeStep( Step::Answerer, Verdict::Failed, QStringLiteral( "outOfSight" ) );
    const QString version = facts.reply.has_value() && !facts.reply->appVersion().isEmpty() ? facts.reply->appVersion() : facts.peerAppVersion;
    return makeStep( Step::Answerer, Verdict::Passed, QStringLiteral( "beebeep6" ), { { QStringLiteral( "version" ), version } } );
  }

  if( facts.isLegacyAnswered )
    return makeStep( Step::Answerer, Verdict::Passed, QStringLiteral( "beebeep5" ) );
  if( facts.isLegacyRetrying )
    return makeStep( Step::Answerer, Verdict::Pending );
  // A listener that said nothing, not asked with the old HELLO: a 5.x may
  // be there, and only its own dial would say so.
  if( facts.isLegacyWithheld )
    return makeStep( Step::Answerer, Verdict::Failed, QStringLiteral( "notAskedWithPassword" ) );

  // Who refused whom does not matter here: a Hello that one side could not
  // open says the same thing whichever side said Bye.
  const std::optional<LinkByeReason> bye_reason = facts.dialEndFacts.receivedBye ? std::optional<LinkByeReason>( facts.dialEndFacts.byeReason )
                                                                                 : sealRefusal( facts.dialEndFacts.sentByeReason );
  if( bye_reason.has_value() )
  {
    switch( *bye_reason )
    {
    case LinkByeReason::NetworkPasswordMismatch:
      return makeStep( Step::Answerer, Verdict::Failed, QStringLiteral( "otherPassword" ) );
    case LinkByeReason::HelloSealNewer:
      // The format byte is not authenticated: a newer BeeBEEP and another
      // password look the same from here.
      return makeStep( Step::Answerer, Verdict::Failed, QStringLiteral( "otherPassword" ), { { QStringLiteral( "orNewer" ), true } } );
    case LinkByeReason::OutOfSight:
    case LinkByeReason::SightNotDeclared:
      return makeStep( Step::Answerer, Verdict::Failed, QStringLiteral( "outOfSight" ) );
    default:
      return makeStep( Step::Answerer, Verdict::Failed, QStringLiteral( "incompatible" ),
                       { { QStringLiteral( "reason" ), QString::fromLatin1( linkByeReasonName( *bye_reason ) ) } } );
    }
  }
  return makeStep( Step::Answerer, Verdict::Failed, QStringLiteral( "otherProgram" ) );
}

std::optional<ConnectionTestStep> SmartConnectionTestDiagnosis::withoutReply( Step step, const ConnectionTestFacts& facts, const ConnectionTestStep& answerer )
{
  if( answerer.verdict != Verdict::Passed )
    return afterNotPassed( step, answerer );
  if( answerer.code == QLatin1String( "beebeep5" ) )
    return makeStep( step, Verdict::NotAvailable, QStringLiteral( "notAvailable" ) );
  if( facts.reply.has_value() )
    return std::nullopt;
  if( facts.isRequestRefused )
    return makeStep( step, Verdict::NotAvailable, QStringLiteral( "olderVersion" ) );
  if( facts.isReplyTimedOut )
    return makeStep( step, Verdict::NotAvailable, QStringLiteral( "noReply" ) );
  return makeStep( step, Verdict::Pending );
}

ConnectionTestStep SmartConnectionTestDiagnosis::theirViewStep( const ConnectionTestFacts& facts, const ConnectionTestStep& answerer )
{
  if( const std::optional<ConnectionTestStep> without_reply = withoutReply( Step::TheirView, facts, answerer ); without_reply.has_value() )
    return *without_reply;

  const ConnectionTestReplyPayload& reply = *facts.reply;
  const QVariantMap details = { { QStringLiteral( "observedHost" ), reply.observedHost() },
                                { QStringLiteral( "observedPort" ), reply.observedListenPort() },
                                { QStringLiteral( "listenPort" ), reply.listenPort() } };
  // A port forward, a NAT or a VPN in between: it works, and the person
  // helping should know the address is not the machine's own.
  if( !reply.isDialedHostOwn() )
    return makeStep( Step::TheirView, Verdict::Warning, QStringLiteral( "notTheirAddress" ), details );
  if( !reply.isDialedPortListener() )
    return makeStep( Step::TheirView, Verdict::Warning, QStringLiteral( "notTheirPort" ), details );
  return makeStep( Step::TheirView, Verdict::Passed, QStringLiteral( "matches" ), details );
}

ConnectionTestStep SmartConnectionTestDiagnosis::wayBackStep( const ConnectionTestFacts& facts, const ConnectionTestStep& answerer )
{
  if( const std::optional<ConnectionTestStep> without_reply = withoutReply( Step::WayBack, facts, answerer ); without_reply.has_value() )
    return *without_reply;

  const ConnectionTestReplyPayload& reply = *facts.reply;
  switch( reply.wayBack() )
  {
  case ConnectionTestWayBack::Connected:
    return makeStep( Step::WayBack, Verdict::Passed, QStringLiteral( "connected" ), { { QStringLiteral( "msecs" ), reply.wayBackMsecs() } } );
  case ConnectionTestWayBack::Refused:
    return makeStep( Step::WayBack, Verdict::Failed, QStringLiteral( "refused" ) );
  case ConnectionTestWayBack::NoAnswer:
    return makeStep( Step::WayBack, Verdict::Failed, QStringLiteral( "noAnswer" ) );
  case ConnectionTestWayBack::Unreachable:
    return makeStep( Step::WayBack, Verdict::Failed, QStringLiteral( "unreachable" ) );
  case ConnectionTestWayBack::RateLimited:
    return makeStep( Step::WayBack, Verdict::NotAvailable, QStringLiteral( "rateLimited" ) );
  case ConnectionTestWayBack::NotTried:
  case ConnectionTestWayBack::NumConnectionTestWayBacks:
    break;
  }
  return makeStep( Step::WayBack, Verdict::NotAvailable, QStringLiteral( "notTried" ) );
}

ConnectionTestStep SmartConnectionTestDiagnosis::ourSideStep( const ConnectionTestFacts& facts )
{
  if( facts.localListenPort == 0 )
    return makeStep( Step::OurSide, Verdict::Failed, QStringLiteral( "notListening" ) );
  const QVariantMap details = { { QStringLiteral( "port" ), facts.localListenPort } };
  if( facts.firewallVerdict == SmartFirewallJudge::Verdict::Blocked )
    return makeStep( Step::OurSide, Verdict::Warning, QStringLiteral( "firewallBlocks" ), details );
  return makeStep( Step::OurSide, Verdict::Passed, QStringLiteral( "listening" ), details );
}
