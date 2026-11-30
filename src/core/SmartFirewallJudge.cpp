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

#include "SmartFirewallJudge.h"

#include <QStringList>

namespace
{

/** @brief How bad a verdict is, for combining the profiles: the larger wins. */
[[nodiscard]] int severity( SmartFirewallJudge::Verdict verdict ) noexcept
{
  switch( verdict )
  {
  case SmartFirewallJudge::Verdict::Open:
    return 1;
  case SmartFirewallJudge::Verdict::Allowed:
    return 2;
  case SmartFirewallJudge::Verdict::PromptComes:
    return 3;
  case SmartFirewallJudge::Verdict::Blocked:
    return 4;
  default:
    return 0;
  }
}

[[nodiscard]] SmartFirewallJudge::Verdict judgeProfile( const FirewallFacts& facts, const FirewallFacts::ProfileFacts& profile,
                                                        quint16 tcp_port, quint16 udp_port, bool is_listening )
{
  using Verdict = SmartFirewallJudge::Verdict;
  using Protocol = FirewallFacts::Protocol;

  if( !profile.enabled )
    return Verdict::Open;
  if( profile.blockAllInbound )
    return Verdict::Blocked;

  bool tcp_allowed = false;
  bool udp_allowed = false;
  bool any_rule = false;
  for( const FirewallFacts::RuleFacts& rule : facts.rules )
  {
    if( !rule.enabled || !( rule.profiles & static_cast<int>( profile.profile ) ) )
      continue;
    const bool covers_tcp = SmartFirewallJudge::ruleCovers( rule, Protocol::Tcp, tcp_port );
    const bool covers_udp = SmartFirewallJudge::ruleCovers( rule, Protocol::Udp, udp_port );
    if( !covers_tcp && !covers_udp )
      continue;
    any_rule = true;
    if( !rule.allow )
      return Verdict::Blocked;
    tcp_allowed = tcp_allowed || covers_tcp;
    udp_allowed = udp_allowed || covers_udp;
  }

  if( tcp_allowed && udp_allowed )
    return Verdict::Allowed;
  if( any_rule )
    return Verdict::Blocked; // one protocol only: discovery or chat is left out
  if( !profile.defaultInboundBlocks )
    return Verdict::Open;
  if( is_listening || profile.notificationsDisabled )
    return Verdict::Blocked;
  return Verdict::PromptComes;
}

} // namespace

SmartFirewallJudge::Verdict SmartFirewallJudge::judge( const FirewallFacts& facts, quint16 tcp_port, quint16 udp_port, bool is_listening )
{
  if( !facts.isRead || facts.currentProfiles.isEmpty() )
    return Verdict::Unknown;
  if( facts.thirdPartyProducts > 0 )
    return Verdict::ThirdParty;

  Verdict worst = Verdict::Unknown;
  for( const FirewallFacts::ProfileFacts& profile : facts.currentProfiles )
  {
    const Verdict verdict = judgeProfile( facts, profile, tcp_port, udp_port, is_listening );
    if( severity( verdict ) > severity( worst ) )
      worst = verdict;
  }

  if( facts.localPolicy != FirewallFacts::LocalPolicy::LocalRulesDecide && worst != Verdict::Open )
    return Verdict::Policy;
  return worst;
}

QString SmartFirewallJudge::verdictName( Verdict verdict )
{
  switch( verdict )
  {
  case Verdict::Open:
    return QStringLiteral( "open" );
  case Verdict::Allowed:
    return QStringLiteral( "allowed" );
  case Verdict::Blocked:
    return QStringLiteral( "blocked" );
  case Verdict::PromptComes:
    return QStringLiteral( "promptComes" );
  case Verdict::ThirdParty:
    return QStringLiteral( "thirdParty" );
  case Verdict::Policy:
    return QStringLiteral( "policy" );
  case Verdict::Unknown:
  case Verdict::NumVerdicts:
    break;
  }
  return QString();
}

bool SmartFirewallJudge::portsCover( const QString& local_ports, quint16 port )
{
  const QString trimmed = local_ports.trimmed();
  if( trimmed.isEmpty() || trimmed == QLatin1String( "*" ) )
    return true;

  for( const QString& part : trimmed.split( QLatin1Char( ',' ), Qt::SkipEmptyParts ) )
  {
    const QString item = part.trimmed();
    const qsizetype dash = item.indexOf( QLatin1Char( '-' ) );
    bool first_ok = false;
    bool last_ok = false;
    const uint first = ( dash < 0 ? item : item.left( dash ) ).toUInt( &first_ok );
    const uint last = dash < 0 ? first : item.mid( dash + 1 ).toUInt( &last_ok );
    if( !first_ok || ( dash >= 0 && !last_ok ) )
      continue; // a keyword (RPC, Teredo, ...): none of our ports
    if( port >= first && port <= last )
      return true;
  }
  return false;
}

bool SmartFirewallJudge::ruleCovers( const FirewallFacts::RuleFacts& rule, FirewallFacts::Protocol protocol, quint16 port )
{
  if( rule.protocol != FirewallFacts::Protocol::Any && rule.protocol != protocol )
    return false;
  // A rule for "any protocol" has no port list: it covers every port.
  return rule.protocol == FirewallFacts::Protocol::Any || portsCover( rule.localPorts, port );
}
