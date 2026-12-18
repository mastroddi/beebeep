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

#include "AnnounceConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every scaling parameter lives in -- the same one every other scaling store reads. */
constexpr auto c_settingsGroup = "Scaling";

/**
 * The most unicast Announces a run may send at once and per second. **Deliberately a ceiling, not a
 * parameter**: each one to an address on the link costs a neighbour (ARP) entry, and much faster a
 * thousand of them fill a Linux host's neighbour table (1 024 entries by default) -- the host then loses
 * its other neighbours for a moment.
 */
constexpr int c_maxUnicastPerSecond = 50;

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the smallest value that still means something.
 */
struct ParameterBinding
{
  const char* name;
  int AnnounceConfig::* field;
  int smallestUsable;
};

/** AnnounceConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  { "announcePeriodMinMsecs",            &AnnounceConfig::periodMinMsecs,            1 },
  { "announceDomainBudgetPerSecond",     &AnnounceConfig::domainBudgetPerSecond,     1 },
  { "announceRenewalJitterMinPercent",   &AnnounceConfig::renewalJitterMinPercent,   1 },
  { "announceValidityFactor",            &AnnounceConfig::validityFactor,            1 },
  // Zero is a meaning for the next four: the burst at once, no cooldown, one Bye.
  { "announceStartSecondMsecs",          &AnnounceConfig::startSecondMsecs,          0 },
  { "announceStartThirdMsecs",           &AnnounceConfig::startThirdMsecs,           0 },
  { "announceImmediateCooldownMsecs",    &AnnounceConfig::immediateCooldownMsecs,    0 },
  { "announceByeRepeatMsecs",            &AnnounceConfig::byeRepeatMsecs,            0 },
  { "announceBootstrapPeersPerSecond",   &AnnounceConfig::bootstrapPeersPerSecond,   1 },
  // Zero is a meaning: an unreached pair is never answered.
  { "announceUnreachedAnswerSecs",       &AnnounceConfig::unreachedAnswerSecs,       0 },
  { "announceUnreachedAnswerMaxSecs",    &AnnounceConfig::unreachedAnswerMaxSecs,    1 },
  { "announceMaxNewPeerVerifiesPerTick", &AnnounceConfig::maxNewPeerVerifiesPerTick, 1 },
  { "announceAnswersPerSource",          &AnnounceConfig::answersPerSource,          1 },
  { "announceAnswerSourceWindowSecs",    &AnnounceConfig::answerSourceWindowSecs,    1 },
  { "announceAnswersPendingMax",         &AnnounceConfig::answersPendingMax,         1 },
  { "announceAnswerSourcesMax",          &AnnounceConfig::answerSourcesMax,          1 },
  { "announceValidityMinSecs",           &AnnounceConfig::validityMinSecs,           1 },
  { "announceValidityMaxSecs",           &AnnounceConfig::validityMaxSecs,           1 },
  { "announceIdPeriodSecs",              &AnnounceConfig::idPeriodSecs,              1 },
  { "announceUnicastBurst",              &AnnounceConfig::unicastBurst,              1 },
  { "announceUnicastPerSecond",          &AnnounceConfig::unicastPerSecond,          1 },
  // Zero is a meaning: the runs of a start open at once.
  { "announceUnicastStartJitterMsecs",   &AnnounceConfig::unicastStartJitterMsecs,   0 },
  // Zero is a meaning: no saved address is announced to.
  { "announceSavedAddressesMax",         &AnnounceConfig::savedAddressesMax,         0 },
  // Zero is a meaning: no subnet line is announced to.
  { "announceSubnetLinesMaxNetworks",    &AnnounceConfig::subnetLinesMaxNetworks,    0 },
  // Zero is a meaning: a search announces to no address of our own subnet.
  { "announceOwnSubnetRadius",           &AnnounceConfig::ownSubnetRadius,           0 },
  { "announceSearchMediumNetworks",      &AnnounceConfig::searchMediumNetworks,      1 },
  { "announceSearchFarNetworks",         &AnnounceConfig::searchFarNetworks,         1 },
  // Zero is a meaning: the run is said finished as its last address leaves.
  { "announceOwnSubnetRunAnswerWaitMsecs", &AnnounceConfig::ownSubnetRunAnswerWaitMsecs, 0 },
  { "announceSearchNetworkWaitMsecs", &AnnounceConfig::searchNetworkWaitMsecs, 0 },
  // Zero is a meaning: the old datagram is never repeated.
  { "legacyBeepPeriodSecs",              &AnnounceConfig::legacyBeepPeriodSecs,      0 },
  { "legacyBeepAnswerSourcesMax",        &AnnounceConfig::legacyBeepAnswerSourcesMax, 1 },
  // Zero is a meaning: no peer out of sight is remembered.
  { "outOfSightRedialsMax",              &AnnounceConfig::outOfSightRedialsMax,      0 },
  // Below 100 a claim would live less than the T it was clamped to.
  { "leaseWirelessStretchPercent",       &AnnounceConfig::leaseWirelessStretchPercent, 100 },
  { "bonjourRetryFirstMsecs",            &AnnounceConfig::bonjourRetryFirstMsecs,    1 },
  { "bonjourRetryMaxMsecs",              &AnnounceConfig::bonjourRetryMaxMsecs,      1 },
  { "bonjourDeniedRetryMsecs",           &AnnounceConfig::bonjourDeniedRetryMsecs,   1 },
  // Zero is a meaning: a known peer is asked at link-up, never waited for.
  { "announceIdentityWaitMsecs",         &AnnounceConfig::identityWaitMsecs,         0 },
  { "bluetoothSearchMsecs",              &AnnounceConfig::bluetoothSearchMsecs,      1 }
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
void setValueOf( AnnounceConfig& announce_config, const ParameterBinding& binding, qint64 new_value )
{
  announce_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field up to its own smallest usable value, warning by name when it actually had to. */
void clampUpTo( AnnounceConfig& announce_config, const ParameterBinding& binding )
{
  if( announce_config.*binding.field >= binding.smallestUsable )
    return;

  qCWarning( lcCore ) << "AnnounceConfigStore: parameter" << binding.name << "was" << announce_config.*binding.field
                      << "-- raised to its smallest usable value" << binding.smallestUsable;
  announce_config.*binding.field = binding.smallestUsable;
}

} // anonymous namespace

namespace AnnounceConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

AnnounceConfig load( const QSettings& settings )
{
  AnnounceConfig announce_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "AnnounceConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << announce_config.*binding.field;
      continue;
    }

    setValueOf( announce_config, binding, parsed );
  }

  clampAndWarn( announce_config );
  return announce_config;
}

bool applyNamedParameter( AnnounceConfig& announce_config, const QString& name, const QString& value, QString* error )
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

  setValueOf( announce_config, *binding, parsed );
  clampAndWarn( announce_config );
  return true;
}

void clampAndWarn( AnnounceConfig& announce_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampUpTo( announce_config, binding );

  for( const auto& [ name, field ] : { std::pair{ "announceUnicastBurst", &AnnounceConfig::unicastBurst },
                                         std::pair{ "announceUnicastPerSecond", &AnnounceConfig::unicastPerSecond } } )
  {
    if( announce_config.*field > c_maxUnicastPerSecond )
    {
      qCWarning( lcCore ) << "AnnounceConfigStore: parameter" << name << "was" << announce_config.*field << "-- lowered to" << c_maxUnicastPerSecond
                          << ", the most a link's neighbour table takes";
      announce_config.*field = c_maxUnicastPerSecond;
    }
  }

  // An unreached pair's answer never more often than the renewals it answers.
  const int period_secs = static_cast<int>( ( static_cast<qint64>( announce_config.periodMinMsecs ) + 999 ) / 1000 );
  if( announce_config.unreachedAnswerSecs > 0 && announce_config.unreachedAnswerSecs < period_secs )
  {
    qCWarning( lcCore ) << "AnnounceConfigStore: parameter announceUnreachedAnswerSecs was" << announce_config.unreachedAnswerSecs
                        << "-- raised to" << period_secs << ", the renewal period";
    announce_config.unreachedAnswerSecs = period_secs;
  }
  if( announce_config.unreachedAnswerMaxSecs < announce_config.unreachedAnswerSecs )
  {
    qCWarning( lcCore ) << "AnnounceConfigStore: parameter announceUnreachedAnswerMaxSecs was" << announce_config.unreachedAnswerMaxSecs
                        << "-- raised to announceUnreachedAnswerSecs," << announce_config.unreachedAnswerSecs;
    announce_config.unreachedAnswerMaxSecs = announce_config.unreachedAnswerSecs;
  }

  // An id outlives every claim made under the one before it.
  if( announce_config.idPeriodSecs < announce_config.validityMaxSecs )
  {
    qCWarning( lcCore ) << "AnnounceConfigStore: parameter announceIdPeriodSecs was" << announce_config.idPeriodSecs
                        << "-- raised to announceValidityMaxSecs," << announce_config.validityMaxSecs;
    announce_config.idPeriodSecs = announce_config.validityMaxSecs;
  }

  // A 5.x answers each one with a dial: never more often than every 10 s, never rarer than hourly.
  if( announce_config.legacyBeepPeriodSecs > 0 )
  {
    const int bounded = std::clamp( announce_config.legacyBeepPeriodSecs, 10, 3600 );
    if( bounded != announce_config.legacyBeepPeriodSecs )
    {
      qCWarning( lcCore ) << "AnnounceConfigStore: parameter legacyBeepPeriodSecs was" << announce_config.legacyBeepPeriodSecs << "-- set to" << bounded
                          << ", inside 10 to 3600";
      announce_config.legacyBeepPeriodSecs = bounded;
    }
  }

  if( announce_config.renewalJitterMinPercent > 100 )
  {
    qCWarning( lcCore ) << "AnnounceConfigStore: parameter announceRenewalJitterMinPercent was" << announce_config.renewalJitterMinPercent
                        << "-- lowered to 100, no jitter";
    announce_config.renewalJitterMinPercent = 100;
  }

  // Kept as given, each of them: a measurement may want them on purpose,
  // and exactly what a typo looks like too.
  if( announce_config.validityFactor < 3 )
  {
    qCWarning( lcCore ) << "AnnounceConfigStore: announceValidityFactor (" << announce_config.validityFactor
                        << ") is below 3 -- the sender no longer renews twice inside the validity it declares";
  }
  if( announce_config.validityMinSecs > announce_config.validityMaxSecs )
  {
    qCWarning( lcCore ) << "AnnounceConfigStore: announceValidityMinSecs (" << announce_config.validityMinSecs
                        << ") exceeds announceValidityMaxSecs (" << announce_config.validityMaxSecs
                        << ") -- every declared validity is clamped to the maximum";
  }
  if( announce_config.startThirdMsecs < announce_config.startSecondMsecs )
  {
    qCWarning( lcCore ) << "AnnounceConfigStore: announceStartThirdMsecs (" << announce_config.startThirdMsecs
                        << ") is before announceStartSecondMsecs (" << announce_config.startSecondMsecs << ")";
  }
  if( announce_config.bonjourRetryMaxMsecs < announce_config.bonjourRetryFirstMsecs )
  {
    qCWarning( lcCore ) << "AnnounceConfigStore: bonjourRetryMaxMsecs (" << announce_config.bonjourRetryMaxMsecs
                        << ") is below bonjourRetryFirstMsecs (" << announce_config.bonjourRetryFirstMsecs
                        << ") -- every pause is the first";
  }
}

QJsonObject toJsonObject( const AnnounceConfig& announce_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = announce_config.*binding.field;
  return object;
}

} // namespace AnnounceConfigStore
