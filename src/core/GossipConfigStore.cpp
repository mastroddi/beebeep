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

#include "GossipConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every parameter lives in, and the prefix every one of their names carries. */
constexpr auto c_settingsGroup = "Scaling";

/**
 * @struct ParameterBinding
 * @brief One parameter's name and the GossipConfig field it writes -- exactly one of the two pointers is set.
 *
 * The single table behind `[Scaling]`, `--param=`, `set_parameter` and
 * `network_stats`: a parameter added here is understood by all four at
 * once, and can never be spelled differently by one of them.
 */
struct ParameterBinding
{
  const char* name;
  int GossipConfig::* intField;
  qint64 GossipConfig::* longField;
  qint64 smallestUsable; /**< What clampAndWarn() raises this field to: see the table's own comment on why it is not the same for all of them. */
};

/**
 * Declaration order of GossipConfig, which is also the order network_stats
 * prints them in.
 *
 * **The smallest usable value is per parameter, not per field kind**: a
 * tick count or a per-tick cap of zero would switch its mechanism off
 * without saying so, and a negative delay would make every comparison
 * against the monotonic clock true at once -- but gossipBootstrapRequests
 * is a count whose zero *is* a meaning ("never ask at startup"), which is
 * what a measurement of what the bootstrap is worth sets it to.
 */
constexpr ParameterBinding c_bindings[] = {
  { "gossipDigestIntervalTicks",       &GossipConfig::digestIntervalTicks, nullptr, 1 },
  { "gossipDigestsPerTick",            &GossipConfig::maxDigestsPerTick,   nullptr, 1 },
  { "gossipQuietMsecs",                nullptr, &GossipConfig::quietMsecs, 0 },
  { "gossipMaxMismatchWaitMsecs",      nullptr, &GossipConfig::maxMismatchWaitMsecs, 0 },
  { "gossipMaxRequestsPerTick",        &GossipConfig::maxRequestsPerTick,  nullptr, 1 },
  { "gossipMinMsecsBetweenRequests",   nullptr, &GossipConfig::minMsecsBetweenRequests, 0 },
  { "gossipMinMsecsBetweenListAnswers", nullptr, &GossipConfig::minMsecsBetweenListAnswers, 0 },
  { "gossipBootstrapRequests",         &GossipConfig::bootstrapRequests,   nullptr, 0 },
  { "gossipUnreachedHeardGraceMsecs",  nullptr, &GossipConfig::unreachedHeardGraceMsecs, 0 },
  { "gossipIdentityCardRequestMsecs",  nullptr, &GossipConfig::identityCardRequestMsecs, 0 },
  { "gossipHintsMax",                  &GossipConfig::hintsMax,            nullptr, 1 },
  { "cardRowsPerNeighbour",            &GossipConfig::cardRowsPerNeighbour, nullptr, 1 },
  { "placeholderSweepActiveDays",      &GossipConfig::placeholderSweepActiveDays, nullptr, 0 },
  { "relayReplayWindowEnvelopes",      &GossipConfig::relayReplayWindowEnvelopes, nullptr, 1 },
  { "relayNeighbourEnvelopesPerTick",  &GossipConfig::relayNeighbourEnvelopesPerTick, nullptr, 1 },
  { "relayNeighbourEnvelopeBurst",     &GossipConfig::relayNeighbourEnvelopeBurst, nullptr, 1 },
  { "relayNeighbourBytesPerTick",      &GossipConfig::relayNeighbourBytesPerTick, nullptr, 1 },
  { "relayNeighbourByteBurst",         &GossipConfig::relayNeighbourByteBurst, nullptr, 1 },
  { "relayOriginEnvelopesPerTick",     &GossipConfig::relayOriginEnvelopesPerTick, nullptr, 1 },
  { "relayOriginEnvelopeBurst",        &GossipConfig::relayOriginEnvelopeBurst, nullptr, 1 },
  { "relayOriginBytesPerTick",         &GossipConfig::relayOriginBytesPerTick, nullptr, 1 },
  { "relayOriginByteBurst",            &GossipConfig::relayOriginByteBurst, nullptr, 1 },
  // Zero is a meaning: no early retry, every refusal waits the ack retry.
  { "relayRateLimitedRetriesInARow",   &GossipConfig::relayRateLimitedRetriesInARow, nullptr, 0 },
  { "relayTrackedEnvelopesMax",        &GossipConfig::relayTrackedEnvelopesMax, nullptr, 1 }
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

/** @brief Reads binding's current value out of config, whichever of the two field kinds it names. */
qint64 valueOf( const GossipConfig& config, const ParameterBinding& binding )
{
  return binding.intField != nullptr ? static_cast<qint64>( config.*binding.intField ) : config.*binding.longField;
}

/** @brief Writes new_value into binding's field, narrowing to int where that is the field's type. */
void setValueOf( GossipConfig& config, const ParameterBinding& binding, qint64 new_value )
{
  if( binding.intField != nullptr )
    config.*binding.intField = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
  else
    config.*binding.longField = new_value;
}

/** @brief Clamps one field up to floor_value, warning by name when it actually had to. */
void clampUpTo( GossipConfig& config, const ParameterBinding& binding, qint64 floor_value )
{
  if( valueOf( config, binding ) >= floor_value )
    return;

  qCWarning( lcCore ) << "GossipConfigStore: parameter" << binding.name << "was" << valueOf( config, binding )
                      << "-- raised to its smallest usable value" << floor_value;
  setValueOf( config, binding, floor_value );
}

} // anonymous namespace

namespace GossipConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

GossipConfig load( const QSettings& settings )
{
  GossipConfig config;

  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "GossipConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << valueOf( config, binding );
      continue;
    }

    setValueOf( config, binding, parsed );
  }

  clampAndWarn( config );
  return config;
}

bool applyNamedParameter( GossipConfig& config, const QString& name, const QString& value, QString* error )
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

  setValueOf( config, *binding, parsed );
  clampAndWarn( config );
  return true;
}

void clampAndWarn( GossipConfig& config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampUpTo( config, binding, binding.smallestUsable );

  // Both kept as given: they are coherent numbers, just ones that make
  // part of the mechanism pointless -- exactly what a measurement may want
  // on purpose, and exactly what a typo looks like too.
  if( config.minMsecsBetweenRequests < config.minMsecsBetweenListAnswers )
  {
    qCWarning( lcCore ) << "GossipConfigStore: gossipMinMsecsBetweenRequests (" << config.minMsecsBetweenRequests
                        << ") is below gossipMinMsecsBetweenListAnswers (" << config.minMsecsBetweenListAnswers
                        << ") -- a peer applying the same numbers will drop some of our requests unanswered";
  }

  if( config.quietMsecs > config.maxMismatchWaitMsecs )
  {
    qCWarning( lcCore ) << "GossipConfigStore: gossipQuietMsecs (" << config.quietMsecs
                        << ") is above gossipMaxMismatchWaitMsecs (" << config.maxMismatchWaitMsecs
                        << ") -- the longest wait will always fire before the peer list is ever found quiet";
  }
}

QJsonObject toJsonObject( const GossipConfig& config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = valueOf( config, binding );
  return object;
}

} // namespace GossipConfigStore
