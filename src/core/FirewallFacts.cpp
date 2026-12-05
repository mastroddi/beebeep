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

#include <QDir>
#include <QStringList>

namespace
{
  constexpr auto c_installerRuleGroup = "BeeBEEP"; // the group beebeep.iss and beebeep.wxs write
  constexpr qsizetype c_otherCopiesLogged = 3;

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

/** @brief A path for the log with the account's own folder written as the variable Windows has for it, so a log passed on names no account. */
[[nodiscard]] QString pathForTheLog( const QString& path )
{
  const QString home = QDir::toNativeSeparators( QDir::homePath() );
  if( !home.isEmpty() && path.startsWith( home + QDir::separator(), Qt::CaseInsensitive ) )
    return QStringLiteral( "%USERPROFILE%" ) + path.mid( home.size() );
  return path;
}

[[nodiscard]] QString ruleKind( const FirewallFacts::RuleFacts& rule )
{
  if( rule.namesProgram )
    return QStringLiteral( " (this program)" );
  if( rule.isCatchAll )
    return QStringLiteral( " (every program)" );
  return QStringLiteral( " (our port)" );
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
                          facts.blockAllInbound ? ( facts.blockAllByPolicy ? QStringLiteral( ", block all inbound (a policy's)" ) : QStringLiteral( ", block all inbound" ) ) : QString(),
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
                          ruleKind( rule ) ) );
  }
  if( rules.isEmpty() )
    parts.append( QStringLiteral( "no rule for us" ) );

  // A developer's machine names dozens: the first few say what kind they are.
  for( qsizetype i = 0; i < otherCopyPaths.size() && i < c_otherCopiesLogged; ++i )
    parts.append( QStringLiteral( "a rule for another copy \"%1\"" ).arg( pathForTheLog( otherCopyPaths.at( i ) ) ) );
  if( otherCopyPaths.size() > c_otherCopiesLogged )
    parts.append( QStringLiteral( "%1 more other copies" ).arg( otherCopyPaths.size() - c_otherCopiesLogged ) );
  if( lanProfiles != 0 )
    parts.append( QStringLiteral( "our networks on %1" ).arg( profileMaskNames( lanProfiles ) ) );
  parts.append( isAdministrator ? QStringLiteral( "an administrator" ) : QStringLiteral( "not an administrator" ) );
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

int FirewallFacts::profilesOfCategory( bool is_private ) noexcept
{
  // Windows' network list folds a domain's network into the private kind:
  // its profile may be either. A network not classified yet is public, as
  // Windows treats one while it identifies it.
  return is_private ? ( static_cast<int>( Profile::Domain ) | static_cast<int>( Profile::Private ) ) : static_cast<int>( Profile::Public );
}
