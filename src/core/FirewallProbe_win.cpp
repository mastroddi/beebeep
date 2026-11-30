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

#include "FirewallProbe.h"
#include "SmartFirewallJudge.h"

#include <QDir>

#include <windows.h> // before netfw.h, which needs its types

#include <netfw.h>
#include <wrl/client.h>

namespace
{

using Microsoft::WRL::ComPtr;

/** @brief Takes a BSTR the caller owns, frees it, returns its text. */
[[nodiscard]] QString takeBstr( BSTR text )
{
  if( !text )
    return QString();
  const QString result = QString::fromWCharArray( text, static_cast<qsizetype>( SysStringLen( text ) ) );
  SysFreeString( text );
  return result;
}

/** @brief A rule's program as a full path: rules may write it with environment variables (%ProgramFiles%\...). */
[[nodiscard]] QString expandedPath( const QString& path )
{
  if( !path.contains( QLatin1Char( '%' ) ) )
    return path;
  const std::wstring source = path.toStdWString();
  const DWORD needed = ExpandEnvironmentStringsW( source.c_str(), nullptr, 0 );
  if( needed == 0 )
    return path;
  std::wstring expanded( needed, L'\0' );
  if( ExpandEnvironmentStringsW( source.c_str(), expanded.data(), needed ) == 0 )
    return path;
  return QString::fromWCharArray( expanded.c_str() );
}

[[nodiscard]] FirewallFacts::Protocol protocolOf( long protocol ) noexcept
{
  switch( protocol )
  {
  case NET_FW_IP_PROTOCOL_ANY:
    return FirewallFacts::Protocol::Any;
  case NET_FW_IP_PROTOCOL_TCP:
    return FirewallFacts::Protocol::Tcp;
  case NET_FW_IP_PROTOCOL_UDP:
    return FirewallFacts::Protocol::Udp;
  default:
    return FirewallFacts::Protocol::Other;
  }
}

/** @brief The facts of one profile, read from the policy; a field that cannot be read keeps its default. */
[[nodiscard]] FirewallFacts::ProfileFacts profileFacts( INetFwPolicy2* policy, FirewallFacts::Profile profile )
{
  const auto type = static_cast<NET_FW_PROFILE_TYPE2>( static_cast<int>( profile ) );
  FirewallFacts::ProfileFacts facts;
  facts.profile = profile;

  VARIANT_BOOL flag = VARIANT_FALSE;
  if( SUCCEEDED( policy->get_FirewallEnabled( type, &flag ) ) )
    facts.enabled = flag == VARIANT_TRUE;
  if( SUCCEEDED( policy->get_BlockAllInboundTraffic( type, &flag ) ) )
    facts.blockAllInbound = flag == VARIANT_TRUE;
  if( SUCCEEDED( policy->get_NotificationsDisabled( type, &flag ) ) )
    facts.notificationsDisabled = flag == VARIANT_TRUE;
  NET_FW_ACTION action = NET_FW_ACTION_BLOCK;
  if( SUCCEEDED( policy->get_DefaultInboundAction( type, &action ) ) )
    facts.defaultInboundBlocks = action == NET_FW_ACTION_BLOCK;
  return facts;
}

/**
 * @brief The inbound rules that name this program, and the ones that name no program but list one of our ports.
 *
 * **A rule with no program and no port list is not ours**: it is a rule
 * for some service or for every program, and counting it would make
 * every machine look either open or blocked for reasons of its own.
 */
[[nodiscard]] QList<FirewallFacts::RuleFacts> rulesFor( INetFwPolicy2* policy, const QString& program_path, quint16 tcp_port, quint16 udp_port )
{
  QList<FirewallFacts::RuleFacts> found;
  ComPtr<INetFwRules> rules;
  if( FAILED( policy->get_Rules( &rules ) ) || !rules )
    return found;
  ComPtr<IUnknown> enumerator_source;
  if( FAILED( rules->get__NewEnum( &enumerator_source ) ) || !enumerator_source )
    return found;
  ComPtr<IEnumVARIANT> items;
  if( FAILED( enumerator_source.As( &items ) ) )
    return found;

  VARIANT item;
  VariantInit( &item );
  ULONG fetched = 0;
  while( items->Next( 1, &item, &fetched ) == S_OK && fetched == 1 )
  {
    ComPtr<INetFwRule> rule;
    if( item.vt == VT_DISPATCH && item.pdispVal && SUCCEEDED( item.pdispVal->QueryInterface( IID_PPV_ARGS( &rule ) ) ) )
    {
      NET_FW_RULE_DIRECTION direction = NET_FW_RULE_DIR_OUT;
      rule->get_Direction( &direction );
      if( direction == NET_FW_RULE_DIR_IN )
      {
        BSTR application = nullptr;
        rule->get_ApplicationName( &application );
        const QString rule_program = takeBstr( application );
        long protocol = NET_FW_IP_PROTOCOL_ANY;
        rule->get_Protocol( &protocol );
        BSTR ports = nullptr;
        rule->get_LocalPorts( &ports );
        const QString local_ports = takeBstr( ports );

        FirewallFacts::RuleFacts facts;
        facts.protocol = protocolOf( protocol );
        facts.localPorts = local_ports;
        facts.namesProgram = !rule_program.isEmpty()
                             && QDir::toNativeSeparators( expandedPath( rule_program ) ).compare( program_path, Qt::CaseInsensitive ) == 0;
        const bool lists_our_port = rule_program.isEmpty() && !local_ports.isEmpty() && local_ports != QLatin1String( "*" )
                                    && ( SmartFirewallJudge::ruleCovers( facts, FirewallFacts::Protocol::Tcp, tcp_port )
                                         || SmartFirewallJudge::ruleCovers( facts, FirewallFacts::Protocol::Udp, udp_port ) );
        if( facts.namesProgram || lists_our_port )
        {
          BSTR name = nullptr;
          rule->get_Name( &name );
          facts.name = takeBstr( name );
          BSTR grouping = nullptr;
          rule->get_Grouping( &grouping );
          facts.grouping = takeBstr( grouping );
          NET_FW_ACTION action = NET_FW_ACTION_BLOCK;
          rule->get_Action( &action );
          facts.allow = action == NET_FW_ACTION_ALLOW;
          VARIANT_BOOL enabled = VARIANT_FALSE;
          rule->get_Enabled( &enabled );
          facts.enabled = enabled == VARIANT_TRUE;
          long profiles = 0;
          rule->get_Profiles( &profiles );
          facts.profiles = static_cast<int>( profiles );
          found.append( facts );
        }
      }
    }
    VariantClear( &item );
  }
  return found;
}

/** @brief How many firewalls other than Windows' own are registered; 0 when that cannot be read. */
[[nodiscard]] int thirdPartyProducts()
{
  ComPtr<INetFwProducts> products;
  if( FAILED( CoCreateInstance( __uuidof( NetFwProducts ), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS( &products ) ) ) || !products )
    return 0;
  long count = 0;
  if( FAILED( products->get_Count( &count ) ) )
    return 0;
  return static_cast<int>( count );
}

} // namespace

FirewallFacts FirewallProbe::read( const QString& program_path, quint16 tcp_port, quint16 udp_port )
{
  FirewallFacts facts;

  // S_FALSE (this thread already has a multithreaded apartment) still
  // needs its CoUninitialize(); RPC_E_CHANGED_MODE (a single-threaded one
  // already) does not, and COM is usable either way.
  const HRESULT init_result = CoInitializeEx( nullptr, COINIT_MULTITHREADED );
  const bool must_uninitialize = SUCCEEDED( init_result );
  if( FAILED( init_result ) && init_result != RPC_E_CHANGED_MODE )
    return facts;

  {
    ComPtr<INetFwPolicy2> policy;
    if( SUCCEEDED( CoCreateInstance( __uuidof( NetFwPolicy2 ), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS( &policy ) ) ) && policy )
    {
      long current = 0;
      if( SUCCEEDED( policy->get_CurrentProfileTypes( &current ) ) )
      {
        facts.isRead = true;
        for( FirewallFacts::Profile profile : { FirewallFacts::Profile::Domain, FirewallFacts::Profile::Private, FirewallFacts::Profile::Public } )
        {
          if( current & static_cast<long>( profile ) )
            facts.currentProfiles.append( profileFacts( policy.Get(), profile ) );
        }
        NET_FW_MODIFY_STATE modify_state = NET_FW_MODIFY_STATE_OK;
        if( SUCCEEDED( policy->get_LocalPolicyModifyState( &modify_state ) ) )
        {
          if( modify_state == NET_FW_MODIFY_STATE_GP_OVERRIDE )
            facts.localPolicy = FirewallFacts::LocalPolicy::PolicyOverridesLocal;
          else if( modify_state == NET_FW_MODIFY_STATE_INBOUND_BLOCKED )
            facts.localPolicy = FirewallFacts::LocalPolicy::InboundBlockedByPolicy;
        }
        facts.rules = rulesFor( policy.Get(), QDir::toNativeSeparators( program_path ), tcp_port, udp_port );
        facts.thirdPartyProducts = thirdPartyProducts();
      }
    }
  } // every COM object released before the apartment goes

  if( must_uninitialize )
    CoUninitialize();
  return facts;
}
