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

#include "DialConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every scaling parameter lives in -- the same one GossipConfigStore and KeepaliveConfigStore read. */
constexpr auto c_settingsGroup = "Scaling";

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the smallest value that still means something.
 */
struct ParameterBinding
{
  const char* name;
  int DialConfig::* field;
  int smallestUsable;
};

/** DialConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  { "dialBurst",                          &DialConfig::burst,                       1 },
  { "newcomerDialBurst",                  &DialConfig::newcomerDialBurst,           1 },
  { "newcomerDialsPerSecond",             &DialConfig::newcomerDialsPerSecond,      0 },
  { "newcomerDialsInFlightMax",           &DialConfig::newcomerDialsInFlightMax,    1 },
  { "copyHeardDialsMax",                  &DialConfig::copyHeardDialsMax,           0 },
  { "networkKeysRetryMsecs",              &DialConfig::networkKeysRetryMsecs,       1000 },
  { "dialRefillPerSecond",                &DialConfig::refillPerSecond,             1 },
  { "dialMaxInFlight",                    &DialConfig::maxInFlight,                 1 },
  { "dialQueueMaxEntries",                &DialConfig::queueMaxEntries,             1 },
  { "dialQueueEntryMaxAgeMsecs",          &DialConfig::queueEntryMaxAgeMsecs,       1 },
  { "dialBusyRetryMinMsecs",              &DialConfig::busyRetryMinMsecs,           1 },
  { "dialBusyRetryMaxMsecs",              &DialConfig::busyRetryMaxMsecs,           1 },
  { "dialBackoffFirstMsecs",              &DialConfig::backoffFirstMsecs,           1 },
  { "dialBackoffCapMsecs",                &DialConfig::backoffCapMsecs,             1 },
  { "dialOnDemandMinIntervalMsecs",       &DialConfig::onDemandMinIntervalMsecs,    1 },
  { "dialAddressStateMaxEntries",         &DialConfig::addressStateMaxEntries,      1 },
  { "dialAddressStateMaxAgeMsecs",        &DialConfig::addressStateMaxAgeMsecs,     1 },
  { "prefixFilteredAfterTimeouts",        &DialConfig::prefixFilteredAfterTimeouts, 1 },
  { "prefixFilteredProbeMsecs",           &DialConfig::prefixFilteredProbeMsecs,    1 },
  { "prefixMemoryMaxEntries",             &DialConfig::prefixMemoryMaxEntries,      1 },
  { "prefixMemoryMaxAgeMsecs",            &DialConfig::prefixMemoryMaxAgeMsecs,     1 },
  // Zero is a meaning here, not a mistake: jitter from the very first
  // online peer, which is how a measurement tries the jitter at small N.
  { "discoveryJitterAbovePeers",          &DialConfig::discoveryJitterAbovePeers,   0 },
  { "discoveryJitterHandshakesPerSecond", &DialConfig::discoveryJitterHandshakesPerSecond, 1 },
  { "discoveryJitterPeakWindowMsecs",     &DialConfig::discoveryJitterPeakWindowMsecs,     1 },
  { "knownAddressNetworksPerUserMax",     &DialConfig::knownAddressNetworksPerUserMax,     1 },
  { "knownAddressMaxAgeDays",             &DialConfig::knownAddressMaxAgeDays,             1 },
  // Zero is a meaning: the saved addresses dialed at once, as before the unicast Announce.
  { "knownAddressDialWaitMsecs",          &DialConfig::knownAddressDialWaitMsecs,          0 },
  { "legacyDiscoveryDialsInFlightMax",    &DialConfig::legacyDiscoveryDialsInFlightMax,    1 },
  // Zero is a meaning: a 5.x refused for the password is dialed again at each of its datagrams.
  { "legacyPasswordRefusedRedialMsecs",   &DialConfig::legacyPasswordRefusedRedialMsecs,   0 }
};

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
void setValueOf( DialConfig& dial_config, const ParameterBinding& binding, qint64 new_value )
{
  dial_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field up to its own smallest usable value, warning by name when it actually had to. */
void clampUpTo( DialConfig& dial_config, const ParameterBinding& binding )
{
  if( dial_config.*binding.field >= binding.smallestUsable )
    return;

  qCWarning( lcCore ) << "DialConfigStore: parameter" << binding.name << "was" << dial_config.*binding.field
                      << "-- raised to its smallest usable value" << binding.smallestUsable;
  dial_config.*binding.field = binding.smallestUsable;
}

} // anonymous namespace

namespace DialConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

DialConfig load( const QSettings& settings )
{
  DialConfig dial_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "DialConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << dial_config.*binding.field;
      continue;
    }

    setValueOf( dial_config, binding, parsed );
  }

  clampAndWarn( dial_config );
  return dial_config;
}

bool applyNamedParameter( DialConfig& dial_config, const QString& name, const QString& value, QString* error )
{
  const ParameterBinding* binding = findBinding( name );
  if( binding == nullptr )
  {
    if( error != nullptr )
      *error = QStringLiteral( "unknown parameter \"%1\"" ).arg( name );
    return false;
  }

  bool parsed_ok = false;
  const qint64 parsed = value.trimmed().toLongLong( &parsed_ok );
  if( !parsed_ok )
  {
    if( error != nullptr )
      *error = QStringLiteral( "parameter \"%1\" needs a whole number, not \"%2\"" ).arg( name, value );
    return false;
  }

  setValueOf( dial_config, *binding, parsed );
  clampAndWarn( dial_config );
  return true;
}

void clampAndWarn( DialConfig& dial_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampUpTo( dial_config, binding );

  // Kept as given, each of them: a coherent pair of numbers a measurement
  // may set on purpose, and exactly what a typo looks like too.
  if( dial_config.busyRetryMinMsecs > dial_config.busyRetryMaxMsecs )
  {
    qCWarning( lcCore ) << "DialConfigStore: dialBusyRetryMinMsecs (" << dial_config.busyRetryMinMsecs
                        << ") exceeds dialBusyRetryMaxMsecs (" << dial_config.busyRetryMaxMsecs
                        << ") -- the busy retry has no window to jitter in";
  }
  if( dial_config.backoffCapMsecs < dial_config.backoffFirstMsecs )
  {
    qCWarning( lcCore ) << "DialConfigStore: dialBackoffCapMsecs (" << dial_config.backoffCapMsecs
                        << ") is below dialBackoffFirstMsecs (" << dial_config.backoffFirstMsecs
                        << ") -- every failed dial reaches the cap, and on-demand only, at once";
  }
  if( dial_config.maxInFlight < dial_config.burst )
  {
    qCWarning( lcCore ) << "DialConfigStore: dialMaxInFlight (" << dial_config.maxInFlight
                        << ") is below dialBurst (" << dial_config.burst
                        << ") -- the in-flight cap throttles the burst itself";
  }
}

QJsonObject toJsonObject( const DialConfig& dial_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = dial_config.*binding.field;
  return object;
}

} // namespace DialConfigStore
