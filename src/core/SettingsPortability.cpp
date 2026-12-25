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


#include "SettingsPortability.h"
#include "Log.h"
#include "LogText.h"

#include <QSettings>

#include <optional>

namespace
{

using Kind = SettingsPortability::Kind;

/**
 * @struct Row
 * @brief One key by its exact name, or one group by its prefix ending in '/'.
 */
struct Row
{
  const char* pattern;
  Kind kind;
};

/**
 * Every key the product writes into `beebeep6.ini`, by name or by group; alphabetical. A group row only where the whole
 * group is one kind, or where its keys are built at run time: a group of mixed kinds names each key, so a new key there
 * is Unknown -- and the gate fails -- until someone decides.
 * `scripts/check_settings_keys.py` reads this table: one row per line, its pattern the first string.
 */
constexpr Row c_rows[] = {
  { "Android/", Kind::Stays },                                     // a phone's own permissions and switches
  { "Apple/", Kind::Stays },                                       // a Mac's own permission asked
  { "Appearance/", Kind::Travels },
  { "Audio/", Kind::Stays },                                       // this computer's devices
  { "BeeBEEP/", Kind::Never },                                     // the master secret of a portable copy or a computer without a keyring
  { "Bluetooth/Enabled", Kind::Travels },                          // the person's "Use Bluetooth"
  { "Catalogue/", Kind::Stays },
  { "Chat/", Kind::Travels },
  { "ChatWindowPlaces/", Kind::Stays },                            // the chats' windows on this screen
  { "ChatWindows/Enabled", Kind::Travels },                        // the person's, as the close button's
  { "ChatWindows/EveryChat", Kind::Travels },
  { "ChatWindows/RestoreLayout", Kind::Travels },
  { "Circles/", Kind::Travels },
  { "Cleanup/ActiveDay", Kind::Stays },
  { "Cleanup/ActiveDayDate", Kind::Stays },
  { "Cleanup/ClockConfirmedUpTo", Kind::Stays },
  { "Cleanup/ClockToleranceHours", Kind::Stays },
  { "Cleanup/GroupMemberDays", Kind::Travels },
  { "Cleanup/InactiveUserDays", Kind::Travels },
  { "Cleanup/KeepMessagesHeldDay", Kind::Stays },
  { "Cleanup/KeepMessagesHeldDayChoices", Kind::Stays },
  { "Cleanup/KeepMessagesPolicy", Kind::Stays },
  { "Cleanup/KeepMessagesPolicyDay", Kind::Stays },
  { "Cleanup/LastClockSeen", Kind::Stays },
  { "Cleanup/MessagesDateJumped", Kind::Stays },
  { "Cleanup/MessagesDatesNeeded", Kind::Stays },
  { "Cleanup/MessagesLastDate", Kind::Stays },
  { "ConnectionTest/", Kind::Stays },                              // tunable numbers
  { "Console/", Kind::Stays },
  { "CrashReport/", Kind::Stays },
  { "Database/", Kind::Never },                                    // a secret's key: the secrets travel apart, sealed again
  { "DataFolder/", Kind::Stays },                                  // this folder
  { "Diagnostics/", Kind::Stays },                                 // tunable numbers
  { "Emoji/", Kind::Travels },
  { "FileTransfer/AutoAcceptMaxSizeMiB", Kind::Travels },
  { "FileTransfer/BytesPerTick", Kind::Stays },
  { "FileTransfer/CheckpointInterval", Kind::Stays },
  { "FileTransfer/ChunkSize", Kind::Stays },
  { "FileTransfer/ConvertUnreadablePictures", Kind::Travels },
  { "FileTransfer/DestinationFolder", Kind::Stays },
  { "FileTransfer/EndedSendsRemembered", Kind::Stays },
  { "FileTransfer/FinalAckResendDays", Kind::Stays },
  { "FileTransfer/MaxConcurrent", Kind::Stays },
  { "FileTransfer/OfferTtlDays", Kind::Stays },
  { "FileTransfer/WindowSize", Kind::Stays },
  { "Groups/", Kind::Stays },                                      // tunable numbers
  { "Gui/DownloadDirectory", Kind::Stays },
  { "Gui/ShowUsersInWorkgroups", Kind::Travels },
  { "HostsFile/", Kind::Stays },                                   // the administrator's
  { "Identity/DirectoryDisplayName", Kind::Stays },                // the domain's last answer to this computer
  { "Identity/DirectoryDisplayNameAccount", Kind::Stays },
  { "Identity/E2EPrivateKey", Kind::Never },
  { "Identity/E2EPublicKey", Kind::Never },
  { "Identity/LegacyImportToOffer", Kind::Stays },                 // a question about the 5.x on this computer
  { "Identity/LegacyUserHash", Kind::Travels },                    // who this person was on 5.x, as the identity itself
  { "Identity/LocalAcceptsFileTransfers", Kind::Travels },
  { "Identity/LocalAcceptsVoiceMessages", Kind::Travels },
  { "Identity/LocalAvatarLastModified", Kind::Travels },
  { "Identity/LocalBirthDate", Kind::Travels },
  { "Identity/LocalColor", Kind::Travels },
  { "Identity/LocalDisplayName", Kind::Travels },
  { "Identity/LocalEmail", Kind::Travels },
  { "Identity/LocalFirstName", Kind::Travels },
  { "Identity/LocalInfo", Kind::Travels },
  { "Identity/LocalLastName", Kind::Travels },
  { "Identity/LocalLocation", Kind::Travels },
  { "Identity/LocalParticipatesInDefaultChat", Kind::Travels },
  { "Identity/LocalPhoneNumber", Kind::Travels },
  { "Identity/LocalProfileConfirmed", Kind::Travels },
  { "Identity/LocalProfileLastModified", Kind::Travels },
  { "Identity/LocalRelayMode", Kind::Travels },
  { "Identity/LocalUuid", Kind::Travels },
  { "Identity/LocalUuidAccount", Kind::Travels },
  { "Identity/LocalUuidDomain", Kind::Travels },
  { "Identity/ProposedDisplayName", Kind::Travels },               // whether LocalDisplayName is the person's choice
  { "Language/Locale", Kind::Travels },
  { "Language/TranslationsFolder", Kind::Stays },
  { "LegacyRc/NoticeClosedFor", Kind::Stays },                     // this computer's 5.x beebeep.rc
  { "Log/", Kind::Stays },
  { "MainWindow/", Kind::Stays },                                  // the window's place on this screen
  { "Mesh/", Kind::Stays },                                        // tunable numbers
  { "Mesh/NextMessageId/", Kind::TravelsNeverLower },              // the compact ids' ceilings
  { "Messages/", Kind::Stays },                                    // tunable numbers
  { "MiniApps/", Kind::Stays },
  { "Network/AcceptConnectionsOnlyFromWorkgroups", Kind::Travels },
  { "Network/FirewallNoticeHiddenFor", Kind::Stays },              // this computer's firewall
  { "Network/AddedAddresses", Kind::Travels },
  { "Network/BluetoothAlwaysOn", Kind::Travels },
  { "Network/BluetoothHelloEpoch", Kind::TravelsNeverLower },
  { "Network/EffortLevel", Kind::Travels },
  { "Network/LegacyBridgeEnabled", Kind::Travels },
  { "Network/LegacyUpdateNoticeHidden", Kind::Stays },
  { "Network/ListenPort", Kind::Stays },
  { "Network/MinimumPasswordProtection", Kind::Stays },
  { "Network/Password", Kind::Never },
  { "Network/PasswordKeyV2", Kind::Never },
  { "Network/PreferIPv6", Kind::Travels },
  { "Network/RelayReplayEpoch", Kind::TravelsNeverLower },
  { "Network/SearchBeyondOwnNetwork", Kind::Travels },
  { "Network/SearchByBluetooth", Kind::Travels },
  { "Network/SearchByBluetoothChosen", Kind::Travels },
  { "Network/SearchByMulticast", Kind::Travels },
  { "Network/SearchByNetwork", Kind::Travels },
  { "Network/SearchDistance", Kind::Travels },
  { "Network/UseBonjour", Kind::Travels },
  { "Network/UseNetworkPassword", Kind::Travels },
  { "Network/Workgroups", Kind::Travels },
  { "Networks/", Kind::Stays },                                    // this computer's networks and tunable numbers
  { "Notifications/", Kind::Travels },
  { "Office/Enabled", Kind::Travels },                             // the person's choice, as the password's use and the circles' pause
  { "Plugins/", Kind::Stays },                                     // what this computer has installed and allows
  { "Presence/", Kind::Travels },                                  // Busy and its end, the minutes before Away: the person's
  { "Privacy/", Kind::Travels },
  { "Scaling/", Kind::Stays },                                     // tunable numbers
  { "Screenshot/", Kind::Travels },
  { "Security/", Kind::Travels },
  { "Shortcuts/", Kind::Travels },
  { "SystemTray/HideNoticeShown", Kind::Stays },
  { "SystemTray/CloseAction", Kind::Travels },
  { "SystemTray/MinimizeToTray", Kind::Stays },                    // retired: removed as the settings load, never carried
  { "Tips/", Kind::Travels },
  { "Updates/", Kind::Stays },
  { "Users/", Kind::Travels },
  { "Version/", Kind::Stays },                                     // the target writes its own
  { "VoiceMessage/", Kind::Travels },
  { "Window/", Kind::Stays },                                      // start at login, the last build started
  { "Window/Start", Kind::Travels },                               // "At start": the person's, as the close button's
};

/** @return The row of key's exact name, or of its longest prefix; null when none names it. */
const Row* rowOf( const QString& key )
{
  const Row* best = nullptr;
  qsizetype best_length = -1;
  for( const Row& row : c_rows )
  {
    const QLatin1StringView pattern( row.pattern );
    const bool names_it = pattern.endsWith( QLatin1Char( '/' ) ) ? key.startsWith( pattern ) : key == pattern;
    if( names_it && pattern.size() > best_length )
    {
      best = &row;
      best_length = pattern.size();
    }
  }
  return best;
}

/** @return value as a whole number, if it is one. */
std::optional<qulonglong> wholeNumber( const QVariant& value )
{
  bool ok = false;
  const qulonglong number = value.toULongLong( &ok );
  return ok ? std::optional<qulonglong>( number ) : std::nullopt;
}

/** The most key names one log line gives from a backup: a file from outside may carry any number of them. */
constexpr int c_maxLoggedKeys = 10;

/** @return The first keys of a backup, each quoted and cut as a stranger's text, and how many more there are. */
QString loggedKeys( const QStringList& keys )
{
  QStringList shown;
  for( const QString& key : keys.mid( 0, c_maxLoggedKeys ) )
    shown.append( LogText::quoted( key ) );
  QString text = shown.join( QStringLiteral( ", " ) );
  if( keys.size() > c_maxLoggedKeys )
    text += QStringLiteral( " and %1 more" ).arg( keys.size() - c_maxLoggedKeys );
  return text;
}

} // namespace

SettingsPortability::Kind SettingsPortability::kindOf( const QString& key )
{
  const Row* row = rowOf( key );
  return row ? row->kind : Kind::Unknown;
}

QVariantMap SettingsPortability::travelling( const QSettings& settings )
{
  QVariantMap keys;
  for( const QString& key : settings.allKeys() )
  {
    const Kind kind = kindOf( key );
    if( kind == Kind::Travels || kind == Kind::TravelsNeverLower )
      keys.insert( key, settings.value( key ) );
  }
  return keys;
}

QStringList SettingsPortability::apply( const QVariantMap& keys, QSettings& target )
{
  // The backup's person had the default where the backup carries nothing: the target's own value goes.
  for( const QString& key : target.allKeys() )
  {
    if( kindOf( key ) == Kind::Travels && !keys.contains( key ) )
      target.remove( key );
  }

  QStringList dropped;
  QStringList never;
  QStringList unknown;
  for( auto it = keys.cbegin(); it != keys.cend(); ++it )
  {
    switch( kindOf( it.key() ) )
    {
    case Kind::Travels:
      target.setValue( it.key(), it.value() );
      break;
    case Kind::TravelsNeverLower:
    {
      // A ceiling the target already passed stays where it is: lowering it would hand out the same ids again. A
      // value nobody can read there is no ceiling at all: the backup's takes its place.
      const std::optional<qulonglong> backup = wholeNumber( it.value() );
      const std::optional<qulonglong> here = target.contains( it.key() ) ? wholeNumber( target.value( it.key() ) ) : std::nullopt;
      if( backup && ( !here || *backup > *here ) )
        target.setValue( it.key(), it.value() );
      break;
    }
    case Kind::Stays:
      dropped.append( it.key() );
      break;
    case Kind::Never:
      dropped.append( it.key() );
      never.append( it.key() );
      break;
    case Kind::Unknown:
      dropped.append( it.key() );
      unknown.append( it.key() );
      break;
    }
  }
  if( !never.isEmpty() )
    qCWarning( lcApp ) << "SettingsPortability: the backup carries" << never.size() << "key(s) that never travel -- not written:"
                       << qPrintable( loggedKeys( never ) );
  if( !unknown.isEmpty() )
    qCInfo( lcApp ) << "SettingsPortability: the backup carries" << unknown.size() << "key(s) this build does not know -- not written:"
                    << qPrintable( loggedKeys( unknown ) );
  return dropped;
}
