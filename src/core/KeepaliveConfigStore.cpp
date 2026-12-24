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


#include "KeepaliveConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every scaling parameter lives in -- the same one GossipConfigStore reads. */
constexpr auto c_settingsGroup = "Scaling";

/** The user setting the effort level is persisted under `[Network]`: a preference a settings page writes, so never in `[Scaling]`, which the application never writes. */
constexpr auto c_effortLevelSettingsKey = "Network/EffortLevel";

/** The most connections one node is known to hold: a budget above it is warned about, never clamped -- a known limit, not a tunable number. */
constexpr int c_measuredConnectionsMax = 300;

/** The effort level's own parameter name: not a whole number, so outside the binding table. */
constexpr auto c_effortLevelName = "effortLevel";

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the smallest value that still means something.
 *
 * Exactly one of the two member pointers is set: a parameter belongs
 * either to the keepalive numbers or to the outbox, never to both.
 */
struct ParameterBinding
{
  const char* name;
  int KeepaliveConfig::* keepaliveField;
  int OutboxConfig::* outboxField;
  int smallestUsable;
  bool isDebugBuildOnly{ false }; /**< A released BeeBEEP ignores it in the rc and refuses it on the command line and the console. */
};

/** Declaration order of the two structs, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  { "keepalivePingIdleMsecs",      &KeepaliveConfig::pingIdleMsecs,     nullptr, 1 },
  { "keepalivePingRetryMsecs",     &KeepaliveConfig::pingRetryMsecs,    nullptr, 1 },
  { "keepaliveDeadSilenceMsecs",   &KeepaliveConfig::deadSilenceMsecs,  nullptr, 1 },
  // Zero is a meaning here, not a mistake: no probe on send at all, which
  // is how a measurement says what the probe is worth.
  { "keepaliveProbeSilenceMsecs",  &KeepaliveConfig::probeSilenceMsecs, nullptr, 0 },
  { "connectTimeoutMsecs",         &KeepaliveConfig::connectTimeoutMsecs, nullptr, 1 },
  { "keepaliveCalleePingIdleMsecs", &KeepaliveConfig::calleePingIdleMsecs, nullptr, 1 },
  { "keepaliveBudgetPacketsPerSecond", &KeepaliveConfig::budgetPacketsPerSecond, nullptr, 1 },
  { "connectionBudget",            &KeepaliveConfig::connectionBudget, nullptr, 1 },
  { "keepaliveMaxAdoptedIntervalMsecs", &KeepaliveConfig::maxAdoptedIntervalMsecs, nullptr, 1 },
  // Zero is a meaning: no heard pace, every link on the budget formula.
  { "keepaliveHeardPingIdleMsecs", &KeepaliveConfig::heardPingIdleMsecs, nullptr, 0 },
  // Zero is a meaning for the two sizes: no witnesses, or no second round.
  { "witnessCount",                &KeepaliveConfig::witnessCount, nullptr, 0 },
  { "witnessTimeoutMsecs",         &KeepaliveConfig::witnessTimeoutMsecs, nullptr, 1 },
  { "witnessSecondRoundSize",      &KeepaliveConfig::witnessSecondRoundSize, nullptr, 0 },
  { "witnessRecentReadMsecs",      &KeepaliveConfig::witnessRecentReadMsecs, nullptr, 1 },
  { "witnessLateTickMsecs",        &KeepaliveConfig::witnessLateTickMsecs, nullptr, 1 },
  // The hint: zero is a meaning for the recipients (no hint sent) and
  // for the pending bound (no hint acted on).
  { "hintConfirmMsecs",            &KeepaliveConfig::hintConfirmMsecs, nullptr, 1 },
  { "hintMaxRecipients",           &KeepaliveConfig::hintMaxRecipients, nullptr, 0 },
  { "hintJitterMsecs",             &KeepaliveConfig::hintJitterMsecs, nullptr, 1 },
  { "hintRecentReadMsecs",         &KeepaliveConfig::hintRecentReadMsecs, nullptr, 1 },
  { "hintSenderIntervalMsecs",     &KeepaliveConfig::hintSenderIntervalMsecs, nullptr, 1 },
  { "hintMaxPending",              &KeepaliveConfig::hintMaxPending, nullptr, 0 },
  // The send scheduler: zero is a meaning for all three (see KeepaliveConfig).
  { "linkWriteHighWaterBytes",     &KeepaliveConfig::linkWriteHighWaterBytes, nullptr, 0 },
  { "linkKernelUnsentLowatBytes",  &KeepaliveConfig::linkKernelUnsentLowatBytes, nullptr, 0 },
  { "linkMediaBytesPerBulkFrame",  &KeepaliveConfig::linkMediaBytesPerBulkFrame, nullptr, 0 },
  { "linkQueueMaxBytes",           &KeepaliveConfig::linkQueueMaxBytes, nullptr, 0 },
  // Hellos that do not open: zero is a meaning for the count (no warning,
  // nobody insisting) and for the delay (nothing held).
  { "helloRefusalWindowMsecs",     &KeepaliveConfig::helloRefusalWindowMsecs, nullptr, 1 },
  { "helloRefusalWarnCount",       &KeepaliveConfig::helloRefusalWarnCount, nullptr, 0 },
  { "helloRefusalDelayMsecs",      &KeepaliveConfig::helloRefusalDelayMsecs, nullptr, 0 },
  { "helloRefusalMaxHosts",        &KeepaliveConfig::helloRefusalMaxHosts, nullptr, 1 },
  // Another network password: zero is a meaning for the confirmation (the first failure counts).
  { "otherPasswordConfirmMsecs",   &KeepaliveConfig::otherPasswordConfirmMsecs, nullptr, 0 },
  { "otherPasswordWindowMsecs",    &KeepaliveConfig::otherPasswordWindowMsecs, nullptr, 1 },
  { "otherPasswordMaxHosts",       &KeepaliveConfig::otherPasswordMaxHosts, nullptr, 1 },
  // The Local Network refusal: zero is a meaning for the time (the rounds alone decide).
  { "localNetworkRefusedRounds",   &KeepaliveConfig::localNetworkRefusedRounds, nullptr, 1 },
  { "localNetworkRefusedMsecs",    &KeepaliveConfig::localNetworkRefusedMsecs, nullptr, 0 },
  { "pendingBytesBeforeIdentityMax", &KeepaliveConfig::pendingBytesBeforeIdentityMax, nullptr, 1 },
  { "inboundNotReadyMax",          &KeepaliveConfig::inboundNotReadyMax, nullptr, 1 },
  // A peer's "last seen" written: zero is a meaning (written at every message heard).
  { "lastSeenSaveIntervalMsecs",   &KeepaliveConfig::lastSeenSaveIntervalMsecs, nullptr, 0 },
  // The circles hold: no zero, a peer must be given some time and some room.
  { "circlesHoldWaitMsecs",        &KeepaliveConfig::circlesHoldWaitMsecs, nullptr, 1 },
  { "circlesHoldBytesPerPeer",     &KeepaliveConfig::circlesHoldBytesPerPeer, nullptr, 1 },
  { "circlesHoldBytesTotal",       &KeepaliveConfig::circlesHoldBytesTotal, nullptr, 1 },
  // A peer's preferences applied: no zero, at least one at once and some window.
  { "preferencesPaceCount",        &KeepaliveConfig::preferencesPaceCount, nullptr, 1 },
  { "preferencesPaceWindowMsecs",  &KeepaliveConfig::preferencesPaceWindowMsecs, nullptr, 1 },
  // A peer's presence status applied: no zero, the same reason.
  { "presencePaceCount",           &KeepaliveConfig::presencePaceCount, nullptr, 1 },
  { "presencePaceWindowMsecs",     &KeepaliveConfig::presencePaceWindowMsecs, nullptr, 1 },
  // A close after our Bye: zero is a meaning for each (no lingering: closed at once).
  { "closeLingerMsecs",            &KeepaliveConfig::closeLingerMsecs, nullptr, 0 },
  { "closeLingerMaxPerHost",       &KeepaliveConfig::closeLingerMaxPerHost, nullptr, 0 },
  { "closeLingerMax",              &KeepaliveConfig::closeLingerMax, nullptr, 0 },
  // Debug only: a released BeeBEEP never opens a clear link (LinkEncryptionRule).
  { "clearLinksAllowed",           &KeepaliveConfig::clearLinksAllowed, nullptr, 0, true },
  { "outboxMaxUsersDrainedPerTick", nullptr, &OutboxConfig::maxUsersDrainedPerTick, 1 },
  // Zero is a meaning: every relayed message rides the tick, as with no budget.
  { "outboxMaxRelayedFreshSendsPerTick", nullptr, &OutboxConfig::maxRelayedFreshSendsPerTick, 0 },
  // The relay's receiving end: zero is a meaning for the two bounds (nothing held, the old drop).
  { "relayHeldEnvelopesMax",       nullptr, &OutboxConfig::relayHeldEnvelopesMax, 0 },
  { "relayHeldEnvelopesPerOrigin", nullptr, &OutboxConfig::relayHeldEnvelopesPerOrigin, 0 },
  { "relayHeldEnvelopesPerNeighbour", nullptr, &OutboxConfig::relayHeldEnvelopesPerNeighbour, 0 },
  { "relayHeldEnvelopeBytes",      nullptr, &OutboxConfig::relayHeldEnvelopeBytes, 0 },
  { "relayHeldEnvelopeBytesPerNeighbour", nullptr, &OutboxConfig::relayHeldEnvelopeBytesPerNeighbour, 0 },
  { "relayHeldEnvelopeMsecs",      nullptr, &OutboxConfig::relayHeldEnvelopeMsecs, 1 },
  { "relayIdentityRequestMsecs",   nullptr, &OutboxConfig::relayIdentityRequestMsecs, 1 },
  { "fileTransferStallMsecs",      nullptr, &OutboxConfig::fileTransferStallMsecs, 1 },
  { "fileTransferStallMaxMsecs",   nullptr, &OutboxConfig::fileTransferStallMaxMsecs, 1 },
  { "fileTransferStallAsksMax",    nullptr, &OutboxConfig::fileTransferStallAsksMax, 1 },
  { "fileTransferFruitlessTriesMax", nullptr, &OutboxConfig::fileTransferFruitlessTriesMax, 1 }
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

/** @brief Reads binding's current value out of whichever configuration owns it. */
int valueOf( const KeepaliveConfig& keepalive_config, const OutboxConfig& outbox_config, const ParameterBinding& binding )
{
  return binding.keepaliveField != nullptr ? keepalive_config.*binding.keepaliveField : outbox_config.*binding.outboxField;
}

/** @brief Writes new_value into binding's field, narrowing from the parsed qint64. */
void setValueOf( KeepaliveConfig& keepalive_config, OutboxConfig& outbox_config, const ParameterBinding& binding, qint64 new_value )
{
  const int narrowed = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
  if( binding.keepaliveField != nullptr )
    keepalive_config.*binding.keepaliveField = narrowed;
  else
    outbox_config.*binding.outboxField = narrowed;
}

/** @brief Clamps one field up to its own smallest usable value, warning by name when it actually had to. */
void clampUpTo( KeepaliveConfig& keepalive_config, OutboxConfig& outbox_config, const ParameterBinding& binding )
{
  if( valueOf( keepalive_config, outbox_config, binding ) >= binding.smallestUsable )
    return;

  qCWarning( lcCore ) << "KeepaliveConfigStore: parameter" << binding.name << "was"
                      << valueOf( keepalive_config, outbox_config, binding )
                      << "-- raised to its smallest usable value" << binding.smallestUsable;
  setValueOf( keepalive_config, outbox_config, binding, binding.smallestUsable );
}

} // anonymous namespace

namespace KeepaliveConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) + 1 );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  names.append( QString::fromLatin1( c_effortLevelName ) );
  return names;
}

void setEffortLevel( KeepaliveConfig& keepalive_config, EffortLevel level )
{
  keepalive_config.effortLevel = level;
  keepalive_config.budgetPacketsPerSecond = EffortLevels::keepaliveBudgetFor( level );
  keepalive_config.connectionBudget = EffortLevels::connectionBudgetFor( level );
}

void load( const QSettings& settings, KeepaliveConfig& keepalive_config, OutboxConfig& outbox_config, bool is_debug_build )
{
  // The level first, as the preset the explicit `[Scaling]` budgets below
  // may still override -- default, level, `[Scaling]`, then --param= and
  // set_parameter on top.
  const QVariant stored_level = settings.value( QLatin1String( c_effortLevelSettingsKey ) );
  if( stored_level.isValid() )
  {
    bool level_ok = false;
    const EffortLevel level = EffortLevels::fromString( stored_level.toString(), &level_ok );
    if( !level_ok )
      qCWarning( lcCore ) << "KeepaliveConfigStore:" << c_effortLevelSettingsKey << "is not an effort level (" << qPrintable( stored_level.toString() )
                          << ") -- using Normal";
    setEffortLevel( keepalive_config, level );
  }

  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;
    if( binding.isDebugBuildOnly && !is_debug_build )
    {
      qCWarning( lcCore ) << "KeepaliveConfigStore:" << c_settingsGroup << "/" << binding.name << "is a Debug build's only -- ignored";
      continue;
    }

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "KeepaliveConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default"
                          << valueOf( keepalive_config, outbox_config, binding );
      continue;
    }

    setValueOf( keepalive_config, outbox_config, binding, parsed );
  }

  clampAndWarn( keepalive_config, outbox_config );
}

bool applyNamedParameter( KeepaliveConfig& keepalive_config, OutboxConfig& outbox_config,
                           const QString& name, const QString& value, QString* error, bool is_debug_build )
{
  if( name == QLatin1String( c_effortLevelName ) )
  {
    bool level_ok = false;
    const EffortLevel level = EffortLevels::fromString( value, &level_ok );
    if( !level_ok )
    {
      if( error != nullptr )
        *error = QStringLiteral( "parameter \"%1\" needs Normal, High or Max (or 0, 1, 2), not \"%2\"" ).arg( name, value );
      return false;
    }
    setEffortLevel( keepalive_config, level ); // re-fills both budgets, whatever was set before
    return true;
  }

  const ParameterBinding* binding = findBinding( name );
  if( binding == nullptr )
  {
    if( error != nullptr )
      *error = QStringLiteral( "unknown parameter \"%1\"" ).arg( name );
    return false;
  }
  if( binding->isDebugBuildOnly && !is_debug_build )
  {
    // **Deliberately refused, not absent**: the program asking learns why.
    if( error != nullptr )
      *error = QStringLiteral( "parameter \"%1\" is a Debug build's only: a released BeeBEEP never opens a clear link" ).arg( name );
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

  setValueOf( keepalive_config, outbox_config, *binding, parsed );
  clampAndWarn( keepalive_config, outbox_config );
  return true;
}

void clampAndWarn( KeepaliveConfig& keepalive_config, OutboxConfig& outbox_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampUpTo( keepalive_config, outbox_config, binding );

  // Kept as given: a coherent pair of numbers that simply makes the probe
  // pointless, which is exactly what a measurement of "what does the
  // probe buy" sets on purpose, and exactly what a typo looks like too.
  if( keepalive_config.probeSilenceMsecs > 0
      && 2 * keepalive_config.probeSilenceMsecs >= keepalive_config.deadSilenceMsecs )
  {
    qCWarning( lcCore ) << "KeepaliveConfigStore: twice keepaliveProbeSilenceMsecs (" << keepalive_config.probeSilenceMsecs
                        << ") reaches keepaliveDeadSilenceMsecs (" << keepalive_config.deadSilenceMsecs
                        << ") -- the link will be closed as soon as, or before, the peer is reported as not responding";
  }

  // Kept as given too: equal thresholds put the roles back to "whoever
  // ticks first pings".
  if( keepalive_config.calleePingIdleMsecs <= keepalive_config.pingIdleMsecs )
  {
    qCWarning( lcCore ) << "KeepaliveConfigStore: keepaliveCalleePingIdleMsecs (" << keepalive_config.calleePingIdleMsecs
                        << ") is not above keepalivePingIdleMsecs (" << keepalive_config.pingIdleMsecs
                        << ") -- the two sides of a link may both ping";
  }

  // Beyond the most one node is known to hold: no clamp, a trace in the log.
  if( keepalive_config.connectionBudget > c_measuredConnectionsMax )
  {
    qCWarning( lcCore ) << "KeepaliveConfigStore: connectionBudget" << keepalive_config.connectionBudget
                        << "is beyond what was measured (" << c_measuredConnectionsMax << "connections)";
  }
}

QJsonObject toJsonObject( const KeepaliveConfig& keepalive_config, const OutboxConfig& outbox_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = valueOf( keepalive_config, outbox_config, binding );
  object[ QLatin1String( c_effortLevelName ) ] = EffortLevels::toString( keepalive_config.effortLevel );
  return object;
}

} // namespace KeepaliveConfigStore
