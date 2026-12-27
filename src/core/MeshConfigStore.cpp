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


#include "MeshConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every scaling parameter lives in. */
constexpr auto c_settingsGroup = "Scaling";

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the range in which it still means something.
 */
struct ParameterBinding
{
  const char* name;
  int MeshConfig::* field;
  int smallestUsable;
  int largestUsable;
};

/** MeshConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  { "compactReassemblyMsecs",    &MeshConfig::compactReassemblyMsecs,    1000, 3600000 },
  { "compactReassemblyGroups",   &MeshConfig::compactReassemblyGroups,   1,    1024 },
  { "bluetoothBeaconRotateSecs", &MeshConfig::bluetoothBeaconRotateSecs, 60,   86400 },
  { "bluetoothMetRotateSecs",    &MeshConfig::bluetoothMetRotateSecs,    1,    900 },
  { "bluetoothNearbyLeaseSecs",  &MeshConfig::bluetoothNearbyLeaseSecs,  1,    3600 },
  { "bluetoothScanOnMsecs",      &MeshConfig::bluetoothScanOnMsecs,      100,  600000 },
  // 0 is a meaning: the scan never rests.
  { "bluetoothScanOffMsecs",     &MeshConfig::bluetoothScanOffMsecs,     0,    600000 },
  // 0 is a meaning for both: no link, no traffic keeps the scan without rest.
  { "bluetoothScanBusyLinks",    &MeshConfig::bluetoothScanBusyLinks,    0,    32 },
  { "bluetoothScanTrafficSecs",  &MeshConfig::bluetoothScanTrafficSecs,  0,    600 },
  { "bluetoothScanPowerSavePercent", &MeshConfig::bluetoothScanPowerSavePercent, 1, 100 },
  { "bluetoothMaxLinks",         &MeshConfig::bluetoothMaxLinks,         1,    32 },
  // 0 is a meaning: only the Message links carry the mesh.
  { "bluetoothMeshLinks",        &MeshConfig::bluetoothMeshLinks,        0,    32 },
  { "bluetoothRssiGateDbm",      &MeshConfig::bluetoothRssiGateDbm,      -127, 0 },
  { "bluetoothReadIntervalMsecs", &MeshConfig::bluetoothReadIntervalMsecs, 10, 60000 },
  { "bluetoothReadTimeoutMsecs", &MeshConfig::bluetoothReadTimeoutMsecs, 1000, 60000 },
  { "bluetoothReadVerdictHoldMsecs", &MeshConfig::bluetoothReadVerdictHoldMsecs, 0, 60000 },
  { "bluetoothSearchReadMsecs", &MeshConfig::bluetoothSearchReadMsecs, 100, 60000 },
  { "bluetoothRidesSharedLinks", &MeshConfig::bluetoothRidesSharedLinks, 0, 1 },
  { "bluetoothReadQueue",        &MeshConfig::bluetoothReadQueue,        1,    1000 },
  { "bluetoothBeaconMapEntries", &MeshConfig::bluetoothBeaconMapEntries, 16,   100000 },
  { "bluetoothIdleLinkSecs",     &MeshConfig::bluetoothIdleLinkSecs,     1,    3600 },
  { "bluetoothAcceptedMeshLinkSecs", &MeshConfig::bluetoothAcceptedMeshLinkSecs, 1, 86400 },
  { "bluetoothAcceptedMeshIdleSecs", &MeshConfig::bluetoothAcceptedMeshIdleSecs, 1, 3600 },
  // 0 or 1: a boolean, as every parameter here is a number.
  { "bluetoothWriteWithResponse", &MeshConfig::bluetoothWriteWithResponse, 0, 1 },
  { "bluetoothWriteTimeoutMsecs", &MeshConfig::bluetoothWriteTimeoutMsecs, 100, 60000 },
  { "bluetoothNotifyBurst",      &MeshConfig::bluetoothNotifyBurst,      1,    1000 },
  // 0 is a meaning: all at once.
  { "bluetoothNotifyPerSecond",  &MeshConfig::bluetoothNotifyPerSecond,  0,    10000 },
  { "bluetoothAdapterPollMsecs", &MeshConfig::bluetoothAdapterPollMsecs, 100,  60000 },
  { "bluetoothAdapterAbsentPollSecs", &MeshConfig::bluetoothAdapterAbsentPollSecs, 1, 3600 },
  // 0 is a meaning: no watchdog.
  { "bluetoothStalledFrameSecs", &MeshConfig::bluetoothStalledFrameSecs, 0,    3600 },
  { "bluetoothScanSilenceSecs",  &MeshConfig::bluetoothScanSilenceSecs,  0,    3600 },
  { "lanFromBluetoothRetrySecs", &MeshConfig::lanFromBluetoothRetrySecs, 10,  86400 },
  { "bluetoothPhotoLongestSide", &MeshConfig::bluetoothPhotoLongestSide, 320, 4096 },
  { "bluetoothPhotoSmallestSide", &MeshConfig::bluetoothPhotoSmallestSide, 320, 4096 },
  { "bluetoothPhotoTargetBytes", &MeshConfig::bluetoothPhotoTargetBytes, 10000, 1048576 },
  // The voice notes' encoder's own bounds (OpusEncoderConfig): below or above, it would clamp in silence.
  { "voiceNoteBluetoothBitrateBps", &MeshConfig::voiceNoteBluetoothBitrateBps, 8000, 64000 },
  // 0 is a meaning for both: delivered to the neighbours only.
  { "meshHopLimit",              &MeshConfig::meshHopLimit,              0,    15 },
  { "meshPresenceHopLimit",      &MeshConfig::meshPresenceHopLimit,      0,    15 },
  { "meshSeenEntries",           &MeshConfig::meshSeenEntries,           16,   100000 },
  { "meshSeenSecs",              &MeshConfig::meshSeenSecs,              1,    3600 },
  { "meshRelayJitterMinMsecs",   &MeshConfig::meshRelayJitterMinMsecs,   0,    10000 },
  { "meshRelayJitterMaxMsecs",   &MeshConfig::meshRelayJitterMaxMsecs,   0,    10000 },
  { "meshEphemeralJitterMaxMsecs", &MeshConfig::meshEphemeralJitterMaxMsecs, 0, 10000 },
  // 0 is a meaning: no store.
  { "meshStoreBytes",            &MeshConfig::meshStoreBytes,            0,    1048576 },
  { "meshStoreSecs",             &MeshConfig::meshStoreSecs,             1,    86400 },
  { "meshStoreLinkPercent",      &MeshConfig::meshStoreLinkPercent,      1,    100 },
  { "meshPublicStoreBytes",      &MeshConfig::meshPublicStoreBytes,      0,    1048576 },
  { "meshPublicPushPercent",     &MeshConfig::meshPublicPushPercent,     1,    100 },
  { "meshSquareHistoryBeeps",    &MeshConfig::meshSquareHistoryBeeps,    0,    60 },
  { "meshLinkBytesBurst",        &MeshConfig::meshLinkBytesBurst,        508,  16777216 },
  { "meshLinkBytesPerSec",       &MeshConfig::meshLinkBytesPerSec,       1,    1048576 },
  // 0 is a meaning: Public spends the whole bucket, as every kind.
  { "meshLinkSealedReservePercent", &MeshConfig::meshLinkSealedReservePercent, 0, 90 },
  // Under the reserve, the router reads it as the reserve: the history never spends more than live Public.
  { "meshLinkHistoryFloorPercent", &MeshConfig::meshLinkHistoryFloorPercent, 0, 100 },
  { "meshPendingLinkRelays",     &MeshConfig::meshPendingLinkRelays,     1,    1024 },
  // 0 is a meaning for the three: the neighbours only.
  { "meshPublicBeepHopLimit",    &MeshConfig::meshPublicBeepHopLimit,    0,    15 },
  { "meshSosHopLimit",           &MeshConfig::meshSosHopLimit,           0,    15 },
  { "meshPublicHopLimit",        &MeshConfig::meshPublicHopLimit,        0,    15 },
  { "meshPublicLinkSharePercent", &MeshConfig::meshPublicLinkSharePercent, 1, 100 },
  { "publicFreshnessSecs",       &MeshConfig::publicFreshnessSecs,       10,   86400 },
  { "publicNotifyMaxAgeSecs",    &MeshConfig::publicNotifyMaxAgeSecs,    0,    86400 },
  { "publicAnnouncementBurst",   &MeshConfig::publicAnnouncementBurst,   1,    100 },
  { "publicAnnouncementRefillSecs", &MeshConfig::publicAnnouncementRefillSecs, 1, 86400 },
  { "publicAnnouncementSenders", &MeshConfig::publicAnnouncementSenders, 1,    65536 },
  { "publicFutureSlackSecs",     &MeshConfig::publicFutureSlackSecs,     0,    86400 },
  // 0 is a meaning: nothing goes first.
  { "meshUrgentLinkRelays",      &MeshConfig::meshUrgentLinkRelays,      0,    1024 },
  { "meshPresenceSecs",          &MeshConfig::meshPresenceSecs,          10,   3600 },
  { "meshPresenceValiditySecs",  &MeshConfig::meshPresenceValiditySecs,  10,   86400 },
  { "meshPresenceValidityMaxSecs", &MeshConfig::meshPresenceValidityMaxSecs, 10, 86400 },
  // 0 is a meaning: every ack at once.
  { "meshAckDelayMsecs",         &MeshConfig::meshAckDelayMsecs,         0,    60000 },
  { "meshAckMaxIds",             &MeshConfig::meshAckMaxIds,             1,    32 },
  { "meshOutboxSecs",            &MeshConfig::meshOutboxSecs,            60,   2592000 },
  { "meshOutboxAttempts",        &MeshConfig::meshOutboxAttempts,        1,    100 },
  { "meshBeepBurst",             &MeshConfig::meshBeepBurst,             1,    100 },
  { "meshBeepRefillSecs",        &MeshConfig::meshBeepRefillSecs,        1,    3600 }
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
void setValueOf( MeshConfig& mesh_config, const ParameterBinding& binding, qint64 new_value )
{
  mesh_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field into its own usable range, warning by name when it actually had to. */
void clampInto( MeshConfig& mesh_config, const ParameterBinding& binding )
{
  const int clamped = std::clamp( mesh_config.*binding.field, binding.smallestUsable, binding.largestUsable );
  if( clamped == mesh_config.*binding.field )
    return;

  qCWarning( lcCore ) << "MeshConfigStore: parameter" << binding.name << "was" << mesh_config.*binding.field << "-- clamped to" << clamped;
  mesh_config.*binding.field = clamped;
}

} // anonymous namespace

namespace MeshConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

MeshConfig load( const QSettings& settings )
{
  MeshConfig mesh_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "MeshConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << mesh_config.*binding.field;
      continue;
    }

    setValueOf( mesh_config, binding, parsed );
  }

  clampAndWarn( mesh_config );
  return mesh_config;
}

bool applyNamedParameter( MeshConfig& mesh_config, const QString& name, const QString& value, QString* error )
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

  setValueOf( mesh_config, *binding, parsed );
  clampAndWarn( mesh_config );
  return true;
}

void clampAndWarn( MeshConfig& mesh_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampInto( mesh_config, binding );

  if( mesh_config.meshRelayJitterMaxMsecs < mesh_config.meshRelayJitterMinMsecs )
  {
    qCWarning( lcCore ) << "MeshConfigStore: meshRelayJitterMaxMsecs (" << mesh_config.meshRelayJitterMaxMsecs
                        << ") is below meshRelayJitterMinMsecs (" << mesh_config.meshRelayJitterMinMsecs << ") -- raised to it, a fixed delay";
    mesh_config.meshRelayJitterMaxMsecs = mesh_config.meshRelayJitterMinMsecs;
  }
  // Kept as given: a measurement may want it, and a typo looks the same.
  if( mesh_config.meshPresenceValiditySecs > mesh_config.meshPresenceValidityMaxSecs )
  {
    qCWarning( lcCore ) << "MeshConfigStore: meshPresenceValiditySecs (" << mesh_config.meshPresenceValiditySecs
                        << ") exceeds meshPresenceValidityMaxSecs (" << mesh_config.meshPresenceValidityMaxSecs
                        << ") -- this node's presence carries more than it believes of anybody else's";
  }
  if( mesh_config.meshEphemeralJitterMaxMsecs < mesh_config.meshRelayJitterMinMsecs )
  {
    qCWarning( lcCore ) << "MeshConfigStore: meshEphemeralJitterMaxMsecs (" << mesh_config.meshEphemeralJitterMaxMsecs
                        << ") is below meshRelayJitterMinMsecs (" << mesh_config.meshRelayJitterMinMsecs << ") -- raised to it, a fixed delay";
    mesh_config.meshEphemeralJitterMaxMsecs = mesh_config.meshRelayJitterMinMsecs;
  }

  if( mesh_config.bluetoothPhotoSmallestSide > mesh_config.bluetoothPhotoLongestSide )
  {
    qCWarning( lcCore ) << "MeshConfigStore: bluetoothPhotoSmallestSide (" << mesh_config.bluetoothPhotoSmallestSide
                        << ") is above bluetoothPhotoLongestSide (" << mesh_config.bluetoothPhotoLongestSide << ") -- lowered to it, one side only";
    mesh_config.bluetoothPhotoSmallestSide = mesh_config.bluetoothPhotoLongestSide;
  }
}

QJsonObject toJsonObject( const MeshConfig& mesh_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = mesh_config.*binding.field;
  return object;
}

} // namespace MeshConfigStore
