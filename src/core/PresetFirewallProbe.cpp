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

#include "PresetFirewallProbe.h"

namespace
{

/** @brief What the prompt writes for a program: one rule per protocol on the current profile, allow once answered Allow, block until then. */
[[nodiscard]] QList<FirewallFacts::RuleFacts> promptPairOnPublic( bool allow )
{
  QList<FirewallFacts::RuleFacts> rules;
  for( FirewallFacts::Protocol protocol : { FirewallFacts::Protocol::Tcp, FirewallFacts::Protocol::Udp } )
  {
    FirewallFacts::RuleFacts rule;
    rule.name = QStringLiteral( "beebeep.exe" );
    rule.allow = allow;
    rule.profiles = static_cast<int>( FirewallFacts::Profile::Public );
    rule.protocol = protocol;
    rule.localPorts = QStringLiteral( "*" );
    rule.namesProgram = true;
    rules.append( rule );
  }
  return rules;
}

} // namespace

const QStringList& PresetFirewallProbe::presetNames()
{
  static const QStringList names = { QStringLiteral( "blocked" ), QStringLiteral( "thirdParty" ), QStringLiteral( "policy" ), QStringLiteral( "promptComes" ), QStringLiteral( "allowed" ) };
  return names;
}

FirewallFacts PresetFirewallProbe::factsFor( const QString& preset_name )
{
  FirewallFacts facts;
  if( !presetNames().contains( preset_name ) )
    return facts;

  facts.isRead = true;
  facts.currentProfiles = { FirewallFacts::ProfileFacts() }; // a Public network, the firewall on: a new office's first computer
  if( preset_name == QLatin1String( "blocked" ) )
  {
    facts.rules = promptPairOnPublic( false ); // the prompt open, or refused
  }
  else if( preset_name == QLatin1String( "thirdParty" ) )
  {
    facts.rules = promptPairOnPublic( true );
    facts.thirdPartyProducts = 1;
  }
  else if( preset_name == QLatin1String( "policy" ) )
  {
    facts.rules = promptPairOnPublic( true );
    facts.localPolicy = FirewallFacts::LocalPolicy::PolicyOverridesLocal;
  }
  else if( preset_name == QLatin1String( "promptComes" ) )
  {
    // No rule at all: a program that has never listened here. Once it does, the same facts are Blocked.
  }
  else
  {
    facts.rules = promptPairOnPublic( true );
  }
  return facts;
}

void PresetFirewallProbe::setPreset( const QString& preset_name )
{
  m_presetName = preset_name;
}

bool PresetFirewallProbe::hasPreset() const noexcept
{
  return !m_presetName.isEmpty();
}

FirewallFacts PresetFirewallProbe::read( const QString& program_path, quint16 tcp_port, quint16 udp_port )
{
  Q_UNUSED( program_path )
  Q_UNUSED( tcp_port )
  Q_UNUSED( udp_port )
  return factsFor( m_presetName );
}
