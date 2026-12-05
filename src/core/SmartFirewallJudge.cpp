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

#include <algorithm>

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

/** @brief One profile's verdict, its why, and whether an allow rule for every program covers both our protocols there. */
struct ProfileJudgement
{
  SmartFirewallJudge::Verdict verdict{ SmartFirewallJudge::Verdict::Unknown };
  SmartFirewallJudge::Reason reason{ SmartFirewallJudge::Reason::None };
  bool isLetInByACatchAll{ false };
};

[[nodiscard]] ProfileJudgement judgeProfile( const FirewallFacts& facts, const FirewallFacts::ProfileFacts& profile, quint16 tcp_port, quint16 udp_port,
                                             bool is_listening )
{
  using Verdict = SmartFirewallJudge::Verdict;
  using Reason = SmartFirewallJudge::Reason;
  using Protocol = FirewallFacts::Protocol;

  if( !profile.enabled )
    return { Verdict::Open };
  if( profile.blockAllInbound )
    return { Verdict::Blocked, Reason::BlockAllInbound };

  const int profile_bit = static_cast<int>( profile.profile );
  bool tcp_allowed = false;
  bool udp_allowed = false;
  bool any_rule = false;
  bool any_disabled = false;
  bool any_allow_elsewhere = false;
  bool catch_all_tcp = false;
  bool catch_all_udp = false;
  for( const FirewallFacts::RuleFacts& rule : facts.rules )
  {
    const bool covers_tcp = SmartFirewallJudge::ruleCovers( rule, Protocol::Tcp, tcp_port );
    const bool covers_udp = SmartFirewallJudge::ruleCovers( rule, Protocol::Udp, udp_port );
    if( !covers_tcp && !covers_udp )
      continue;
    if( rule.isCatchAll )
    {
      // Never a rule of ours: it only makes a missing rule's Blocked uncertain.
      if( rule.enabled && rule.allow && ( rule.profiles & profile_bit ) )
      {
        catch_all_tcp = catch_all_tcp || covers_tcp;
        catch_all_udp = catch_all_udp || covers_udp;
      }
      continue;
    }
    if( !rule.enabled )
    {
      any_disabled = true;
      continue;
    }
    if( !( rule.profiles & profile_bit ) )
    {
      any_allow_elsewhere = any_allow_elsewhere || rule.allow;
      continue;
    }
    any_rule = true;
    if( !rule.allow )
      return { Verdict::Blocked, Reason::BlockRule };
    tcp_allowed = tcp_allowed || covers_tcp;
    udp_allowed = udp_allowed || covers_udp;
  }

  if( tcp_allowed && udp_allowed )
    return { Verdict::Allowed };
  if( any_rule )
    return { Verdict::Blocked, Reason::OneProtocolOnly }; // discovery or chat is left out
  if( !profile.defaultInboundBlocks )
    return { Verdict::Open };
  if( is_listening || profile.notificationsDisabled )
  {
    const Reason reason = any_allow_elsewhere ? Reason::RuleOtherProfile : ( any_disabled ? Reason::RuleDisabled : Reason::NoRule );
    return { Verdict::Blocked, reason, catch_all_tcp && catch_all_udp };
  }
  return { Verdict::PromptComes };
}

} // namespace

SmartFirewallJudge::Verdict SmartFirewallJudge::judge( const FirewallFacts& facts, quint16 tcp_port, quint16 udp_port, bool is_listening )
{
  return judgeWithReason( facts, tcp_port, udp_port, is_listening ).verdict;
}

SmartFirewallJudge::Judgement SmartFirewallJudge::judgeWithReason( const FirewallFacts& facts, quint16 tcp_port, quint16 udp_port, bool is_listening )
{
  if( !facts.isRead || facts.currentProfiles.isEmpty() )
    return {};
  if( facts.thirdPartyProducts > 0 )
    return { Verdict::ThirdParty };

  Verdict worst = Verdict::Unknown;
  Reason certain_reason = Reason::None;
  Reason uncertain_reason = Reason::None;
  for( const FirewallFacts::ProfileFacts& profile : facts.currentProfiles )
  {
    const ProfileJudgement judged = judgeProfile( facts, profile, tcp_port, udp_port, is_listening );
    if( severity( judged.verdict ) > severity( worst ) )
      worst = judged.verdict;
    if( judged.verdict != Verdict::Blocked )
      continue;
    const bool is_off_our_networks = facts.lanProfiles != 0 && !( facts.lanProfiles & static_cast<int>( profile.profile ) );
    Reason& reason = ( is_off_our_networks || judged.isLetInByACatchAll ) ? uncertain_reason : certain_reason;
    if( reason == Reason::None )
      reason = judged.reason;
  }

  // **Deliberately the person's own "Block all" is no policy**: Windows
  // says "inbound blocked" in the policy's state for that switch too, set
  // by hand in Windows Security; only a block a group policy set (or a
  // policy over the local rules) is the administrator's.
  const bool is_own_block_all = std::ranges::any_of( facts.currentProfiles, []( const FirewallFacts::ProfileFacts& profile )
                                                     { return profile.enabled && profile.blockAllInbound && !profile.blockAllByPolicy; } );
  const bool does_policy_decide = facts.localPolicy == FirewallFacts::LocalPolicy::PolicyOverridesLocal
                                  || ( facts.localPolicy == FirewallFacts::LocalPolicy::InboundBlockedByPolicy && !is_own_block_all );
  if( does_policy_decide && worst != Verdict::Open )
    return { Verdict::Policy };
  if( worst != Verdict::Blocked )
    return { worst };
  if( certain_reason != Reason::None )
    return { worst, certain_reason, true };
  return { worst, uncertain_reason, false };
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

QString SmartFirewallJudge::reasonName( Reason reason )
{
  switch( reason )
  {
  case Reason::BlockAllInbound:
    return QStringLiteral( "blockAll" );
  case Reason::BlockRule:
    return QStringLiteral( "blockRule" );
  case Reason::NoRule:
    return QStringLiteral( "noRule" );
  case Reason::RuleDisabled:
    return QStringLiteral( "ruleDisabled" );
  case Reason::RuleOtherProfile:
    return QStringLiteral( "ruleOtherProfile" );
  case Reason::OneProtocolOnly:
    return QStringLiteral( "oneProtocol" );
  case Reason::None:
  case Reason::NumReasons:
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
