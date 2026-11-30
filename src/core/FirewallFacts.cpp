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

#include "FirewallFacts.h"

#include <algorithm>

#include <QStringList>

namespace
{
  constexpr auto c_installerRuleGroup = "BeeBEEP"; // the group beebeep.iss and beebeep.wxs write

[[nodiscard]] QString profileName( FirewallFacts::Profile profile )
{
  switch( profile )
  {
  case FirewallFacts::Profile::Domain:
    return QStringLiteral( "Domain" );
  case FirewallFacts::Profile::Private:
    return QStringLiteral( "Private" );
  case FirewallFacts::Profile::Public:
    return QStringLiteral( "Public" );
  }
  return QStringLiteral( "?" );
}

[[nodiscard]] QString profileMaskNames( int mask )
{
  QStringList names;
  for( FirewallFacts::Profile profile : { FirewallFacts::Profile::Domain, FirewallFacts::Profile::Private, FirewallFacts::Profile::Public } )
  {
    if( mask & static_cast<int>( profile ) )
      names.append( profileName( profile ) );
  }
  return names.isEmpty() ? QStringLiteral( "none" ) : names.join( QLatin1Char( '+' ) );
}

[[nodiscard]] QString protocolName( FirewallFacts::Protocol protocol )
{
  switch( protocol )
  {
  case FirewallFacts::Protocol::Any:
    return QStringLiteral( "any" );
  case FirewallFacts::Protocol::Tcp:
    return QStringLiteral( "TCP" );
  case FirewallFacts::Protocol::Udp:
    return QStringLiteral( "UDP" );
  case FirewallFacts::Protocol::Other:
    return QStringLiteral( "other" );
  }
  return QStringLiteral( "?" );
}

} // namespace

QString FirewallFacts::summary() const
{
  if( !isRead )
    return QStringLiteral( "not read" );

  QStringList parts;
  for( const ProfileFacts& facts : currentProfiles )
  {
    parts.append( QStringLiteral( "%1: %2%3, default inbound %4%5" )
                    .arg( profileName( facts.profile ), facts.enabled ? QStringLiteral( "on" ) : QStringLiteral( "off" ),
                          facts.blockAllInbound ? QStringLiteral( ", block all inbound" ) : QString(),
                          facts.defaultInboundBlocks ? QStringLiteral( "block" ) : QStringLiteral( "allow" ),
                          facts.notificationsDisabled ? QStringLiteral( ", no prompts" ) : QString() ) );
  }
  if( currentProfiles.isEmpty() )
    parts.append( QStringLiteral( "no current profile" ) );

  for( const RuleFacts& rule : rules )
  {
    parts.append( QStringLiteral( "rule \"%1\" %2 %3%4 %5 ports %6%7" )
                    .arg( rule.name, rule.allow ? QStringLiteral( "allow" ) : QStringLiteral( "block" ),
                          rule.enabled ? QString() : QStringLiteral( "(disabled) " ), profileMaskNames( rule.profiles ),
                          protocolName( rule.protocol ), rule.localPorts.isEmpty() ? QStringLiteral( "*" ) : rule.localPorts,
                          rule.namesProgram ? QStringLiteral( " (this program)" ) : QStringLiteral( " (our port)" ) ) );
  }
  if( rules.isEmpty() )
    parts.append( QStringLiteral( "no rule for us" ) );

  parts.append( QStringLiteral( "third-party firewalls %1" ).arg( thirdPartyProducts ) );
  switch( localPolicy )
  {
  case LocalPolicy::LocalRulesDecide:
    break;
  case LocalPolicy::PolicyOverridesLocal:
    parts.append( QStringLiteral( "a policy overrides local rules" ) );
    break;
  case LocalPolicy::InboundBlockedByPolicy:
    parts.append( QStringLiteral( "a policy blocks inbound traffic" ) );
    break;
  }
  return parts.join( QStringLiteral( "; " ) );
}

bool FirewallFacts::hasInstallerRule() const
{
  return std::any_of( rules.cbegin(), rules.cend(), []( const RuleFacts& rule )
  {
    return rule.namesProgram && rule.grouping == QLatin1String( c_installerRuleGroup );
  } );
}

QString FirewallFacts::currentProfileNames() const
{
  QStringList names;
  for( const ProfileFacts& facts : currentProfiles )
  {
    if( !names.contains( profileName( facts.profile ) ) )
      names.append( profileName( facts.profile ) );
  }
  if( names.isEmpty() )
    return QStringLiteral( "unknown" );
  if( names.size() == 1 )
    return names.first();
  const QString last = names.takeLast();
  return names.join( QStringLiteral( ", " ) ) + QStringLiteral( " and " ) + last;
}

bool FirewallFacts::hasEnabledBlockRule() const
{
  return std::ranges::any_of( rules, []( const RuleFacts& rule ) { return rule.enabled && !rule.allow; } );
}
