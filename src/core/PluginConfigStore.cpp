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


#include "PluginConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{
/** The settings group the plugin host's numbers live in: [Plugins] of beebeep6.ini (the rc's [Plugins] holds only the administrator's policy keys). */
constexpr auto c_settingsGroup = "Plugins";

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the smallest value that still means something.
 */
struct ParameterBinding
{
  const char* name;
  int PluginConfig::* field;
  int smallestUsable;
  int largestUsable{ std::numeric_limits<int>::max() };
};

/** PluginConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  { "boundedRetryMsecs",   &PluginConfig::boundedRetryMsecs,   1 },
  { "durableResendMsecs", &PluginConfig::durableResendMsecs, 1 },
  { "correspondenceInviteExpirySecs", &PluginConfig::correspondenceInviteExpirySecs, 1 },
  { "liveInviteExpirySecs", &PluginConfig::liveInviteExpirySecs, 1 },
  { "ringingInviteExpirySecs", &PluginConfig::ringingInviteExpirySecs, 10, 120 },
  { "maxPendingInvitesPerPlugin", &PluginConfig::maxPendingInvitesPerPlugin, 1 },
  { "nonContactAttemptLineSecs", &PluginConfig::nonContactAttemptLineSecs, 0, 86400 },
  { "maxPendingInvitesFromContact", &PluginConfig::maxPendingInvitesFromContact, 1 },
  { "endedSessionKeepDays", &PluginConfig::endedSessionKeepDays, 0 },
  { "liveChannelPort", &PluginConfig::liveChannelPort, 0, 65535 },
  { "liveChannelProbeSecs", &PluginConfig::liveChannelProbeSecs, 1 },
  { "liveChannelProbeIntervalMsecs", &PluginConfig::liveChannelProbeIntervalMsecs, 10 },
  { "liveChannelKeepaliveMsecs", &PluginConfig::liveChannelKeepaliveMsecs, 10 },
  { "liveChannelReprobeSecs", &PluginConfig::liveChannelReprobeSecs, 1 },
  { "liveChannelReplayWindow", &PluginConfig::liveChannelReplayWindow, 32, 4096 },
  { "liveChannelLongGapMsecs", &PluginConfig::liveChannelLongGapMsecs, 100, 30000 },
  { "liveChannelForceTcp", &PluginConfig::liveChannelForceTcp, 0, 1 },
  { "bridgeTokenSecs", &PluginConfig::bridgeTokenSecs, 1, 3600 },
  { "bridgeTcpPort", &PluginConfig::bridgeTcpPort, 0, 65535 },
  { "bridgeMaxLineBytes", &PluginConfig::bridgeMaxLineBytes, 1024, 16777216 },
  { "bridgeMaxBufferedBytes", &PluginConfig::bridgeMaxBufferedBytes, 1024, 268435456 },
  { "bridgeAuthTimeoutSecs", &PluginConfig::bridgeAuthTimeoutSecs, 1, 3600 },
  { "bridgeMaxPendingConnections", &PluginConfig::bridgeMaxPendingConnections, 1, 1024 },
  { "bridgeBacklogMax", &PluginConfig::bridgeBacklogMax, 1, 65536 },
  { "ackDelayMsecs", &PluginConfig::ackDelayMsecs, 0, 500 },
  { "liveHostGoneSecs", &PluginConfig::liveHostGoneSecs, 0, 300 },
  { "miniAppPort", &PluginConfig::miniAppPort, 0, 65535 },
  { "miniAppResumeSecs", &PluginConfig::miniAppResumeSecs, 0, 3600 },
  { "miniAppReconnectSecs", &PluginConfig::miniAppReconnectSecs, 0, 300 },
  { "miniAppOpenInBrowser", &PluginConfig::miniAppOpenInBrowser, 0, 1 },
  { "miniAppLaunchFileSecs", &PluginConfig::miniAppLaunchFileSecs, 5, 3600 },
  { "bundleMaxBytes", &PluginConfig::bundleMaxBytes, 65536, 268435456 }
};

/** @brief text as a whole number; for a 0..1 switch also true/false, yes/no, on/off. */
qint64 parseValue( const ParameterBinding& binding, const QString& text, bool* ok )
{
  const QString trimmed = text.trimmed();
  if( binding.smallestUsable == 0 && binding.largestUsable == 1 )
  {
    const QString word = trimmed.toLower();
    if( word == QLatin1String( "true" ) || word == QLatin1String( "yes" ) || word == QLatin1String( "on" ) )
    {
      *ok = true;
      return 1;
    }
    if( word == QLatin1String( "false" ) || word == QLatin1String( "no" ) || word == QLatin1String( "off" ) )
    {
      *ok = true;
      return 0;
    }
  }
  return trimmed.toLongLong( ok );
}

/** @brief The binding named name, or nullptr. */
const ParameterBinding* findBinding( const QString& name )
{
  for( const ParameterBinding& binding : c_bindings )
  {
    if( name == QLatin1String( binding.name ) )
      return &binding;
  }
  return nullptr;
}

/** @brief Writes new_value into binding's field, narrowing from the parsed qint64. */
void setValueOf( PluginConfig& plugin_config, const ParameterBinding& binding, qint64 new_value )
{
  plugin_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}
} // anonymous namespace

namespace PluginConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

PluginConfig load( const QSettings& settings )
{
  PluginConfig plugin_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = parseValue( binding, stored.toString(), &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcPlugins ) << "PluginConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                             << qPrintable( stored.toString() ) << ") -- keeping the default" << plugin_config.*binding.field;
      continue;
    }
    setValueOf( plugin_config, binding, parsed );
  }
  clampAndWarn( plugin_config );
  return plugin_config;
}

bool applyNamedParameter( PluginConfig& plugin_config, const QString& name, const QString& value, QString* error )
{
  const ParameterBinding* binding = findBinding( name );
  if( binding == nullptr )
  {
    if( error != nullptr )
      *error = QStringLiteral( "unknown parameter \"%1\"" ).arg( name );
    return false;
  }

  bool parsed_ok = false;
  const qint64 parsed = parseValue( *binding, value, &parsed_ok );
  if( !parsed_ok )
  {
    if( error != nullptr )
      *error = QStringLiteral( "parameter \"%1\" needs a whole number, not \"%2\"" ).arg( name, value );
    return false;
  }

  setValueOf( plugin_config, *binding, parsed );
  clampAndWarn( plugin_config );
  return true;
}

void clampAndWarn( PluginConfig& plugin_config )
{
  for( const ParameterBinding& binding : c_bindings )
  {
    if( plugin_config.*binding.field < binding.smallestUsable )
    {
      qCWarning( lcPlugins ) << "PluginConfigStore: parameter" << binding.name << "was" << plugin_config.*binding.field
                             << "-- raised to its smallest usable value" << binding.smallestUsable;
      plugin_config.*binding.field = binding.smallestUsable;
    }
    else if( plugin_config.*binding.field > binding.largestUsable )
    {
      qCWarning( lcPlugins ) << "PluginConfigStore: parameter" << binding.name << "was" << plugin_config.*binding.field
                             << "-- lowered to its largest usable value" << binding.largestUsable;
      plugin_config.*binding.field = binding.largestUsable;
    }
  }
}

QJsonObject toJsonObject( const PluginConfig& plugin_config )
{
  QJsonObject json;
  for( const ParameterBinding& binding : c_bindings )
    json.insert( QLatin1String( binding.name ), plugin_config.*binding.field );
  return json;
}

} // namespace PluginConfigStore
