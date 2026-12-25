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

#include "CommandLineOptions.h"
#include "CommitStamp.h"
#include "Message.h"

#include <algorithm>
#include <cstring>
#include <iostream>

namespace
{

constexpr auto c_listenPortArgPrefix = "--listen-port=";
constexpr auto c_identitySeedArgPrefix = "--identity-seed=";
constexpr auto c_catalogueSourceArgPrefix = "--catalogue-source=";
constexpr auto c_displayNameArgPrefix = "--display-name=";
constexpr auto c_languageArgPrefix = "--language=";
constexpr auto c_consoleNameArgPrefix = "--console-name=";
constexpr auto c_consolePasswordFileArgPrefix = "--console-password-file=";
constexpr auto c_consoleMaxScopeArgPrefix = "--console-max-scope=";
constexpr auto c_consoleFileRootArgPrefix = "--console-file-root=";
constexpr auto c_dataFolderArgPrefix = "--data-folder=";
constexpr auto c_blockAddressArgPrefix = "--block-address=";
constexpr auto c_secretFileArgPrefix = "--secret-file=";
constexpr auto c_networkPasswordFileArgPrefix = "--network-password-file=";
constexpr auto c_appVersionArgPrefix = "--app-version=";
constexpr auto c_parameterArgPrefix = "--param=";
constexpr auto c_rcFileArgPrefix = "--rc-file=";
constexpr auto c_formFactorArgPrefix = "--form-factor=";
constexpr auto c_firewallFactsArgPrefix = "--firewall-facts=";
constexpr auto c_bluetoothArgPrefix = "--bluetooth=";
constexpr auto c_restoreBackupArgPrefix = "--restore-backup=";
constexpr auto c_restoreBackupPasswordFileArgPrefix = "--restore-backup-password-file=";
// The restore's two flags: never carried into the start after it (withoutOneStartAnswers()).
constexpr const char* c_restoreArgPrefixes[] = { c_restoreBackupArgPrefix, c_restoreBackupPasswordFileArgPrefix };
// Every flag that takes one value: given twice, refused (repeatedFlags()). --param= and --block-address= repeat by design.
constexpr const char* c_singleValuedArgPrefixes[] = {
  c_listenPortArgPrefix, c_identitySeedArgPrefix, c_catalogueSourceArgPrefix, c_displayNameArgPrefix, c_languageArgPrefix, c_consoleNameArgPrefix,
  c_consolePasswordFileArgPrefix, c_consoleMaxScopeArgPrefix, c_consoleFileRootArgPrefix, c_dataFolderArgPrefix,
  c_secretFileArgPrefix, c_networkPasswordFileArgPrefix, c_appVersionArgPrefix, c_rcFileArgPrefix, c_formFactorArgPrefix,
  c_firewallFactsArgPrefix, c_bluetoothArgPrefix, c_restoreBackupArgPrefix, c_restoreBackupPasswordFileArgPrefix
};
// Every flag that takes a value: written "--name value" too, read as "--name=value" (normalized()).
constexpr const char* c_valueArgPrefixes[] = {
  c_listenPortArgPrefix, c_identitySeedArgPrefix, c_catalogueSourceArgPrefix, c_displayNameArgPrefix, c_languageArgPrefix, c_consoleNameArgPrefix,
  c_consolePasswordFileArgPrefix, c_consoleMaxScopeArgPrefix, c_consoleFileRootArgPrefix, c_dataFolderArgPrefix,
  c_secretFileArgPrefix, c_networkPasswordFileArgPrefix, c_appVersionArgPrefix, c_rcFileArgPrefix, c_formFactorArgPrefix,
  c_firewallFactsArgPrefix, c_bluetoothArgPrefix, c_restoreBackupArgPrefix, c_restoreBackupPasswordFileArgPrefix, c_parameterArgPrefix, c_blockAddressArgPrefix
};
// Every flag that takes none, ours.
constexpr const char* c_bareFlags[] = { "--console-debug", "--started-at-login", "--hide-menu-bar", "--synthetic-microphone", "--no-microphone", "--panic-mode", "--no-gui",
                                        "--no-discovery", "--test-plugin", "--version", "--help", "--take-over-data-folder", "--reset-windows" };
// Qt's own options, which QGuiApplication also takes with two dashes ("--platform xcb", "--qmljsdebugger=port:3768").
constexpr const char* c_qtOptions[] = { "platform", "platformpluginpath", "platformtheme", "plugin", "qwindowgeometry", "qwindowicon", "qwindowtitle",
                                        "reverse", "session", "style", "stylesheet", "widgetcount", "qmljsdebugger", "testability", "display",
                                        "geometry", "name", "title", "visual", "ncols", "cmap", "im", "inputstyle", "nograb", "dograb", "sync",
                                        "dialogs", "fontengine" };
// git's own short form: enough to name a commit in a support mail.

/** @brief The first "--name=value" value for prefix, or a null QString if the flag wasn't given. */
QString argumentValue( const QStringList& arguments, const QString& prefix )
{
  for( const QString& argument : arguments )
  {
    if( argument.startsWith( prefix ) )
      return argument.mid( prefix.size() );
  }
  return QString();
}

} // anonymous namespace

namespace CommandLineOptions
{

const QList<Option>& all()
{
  static const QList<Option> options = {
    { QStringLiteral( "--listen-port=<port>" ),
      QStringLiteral( "TCP listener port to bind (default 6475) -- for running more than one independent identity on one machine." ) },
    { QStringLiteral( "--catalogue-source=<url>" ),
      QStringLiteral( "Reads the catalogue of Mini Apps from <url>, http on 127.0.0.1 too -- a Debug build's only; a Release refuses it." ) },
    { QStringLiteral( "--identity-seed=<seed>" ),
      QStringLiteral( "Derives a deterministic local identity uuid from seed, instead of the persisted random one -- for running/testing multiple identities on one machine." ) },
    { QStringLiteral( "--display-name=<name>" ),
      QStringLiteral( "Overrides the local user's display name for this run." ) },
    { QStringLiteral( "--language=<locale>" ),
      QStringLiteral( "Overrides the UI language for this run (e.g. \"en\", \"it\") ahead of the Language setting and the system locale -- for deterministic screenshots and scripted test instances." ) },
    { QStringLiteral( "--data-folder=<path>" ),
      QStringLiteral( "Uses <path> instead of the platform default for settings/database/log files -- for running multiple independent instances on one machine with fully separate storage. <path> may contain \"{account}\", replaced with a sanitized OS account name -- e.g. a network share so each account gets its own subfolder." ) },
    { QStringLiteral( "--console-name=<name>" ),
      QStringLiteral( "Enables the ConsoleServer JSON control channel, which only this OS user may open. A plain name goes in the private runtime folder (Linux: $XDG_RUNTIME_DIR/beebeep/<name>); an absolute path must be in a folder others cannot write. A second start on the same name is refused." ) },
    { QStringLiteral( "--console-password-file=<path>" ),
      QStringLiteral( "Requires --console-name. One line per role, read:<password>, user:<password>, admin:<password>: a connection gets the scope of the role whose password it presents with \"auth\". Without it the console gives user at most, never admin." ) },
    { QStringLiteral( "--console-max-scope=<read|user|admin>" ),
      QStringLiteral( "Requires --console-name. Caps every console connection's scope, whatever password it presents -- the knob for a bot deployment." ) },
    { QStringLiteral( "--console-file-root=<folder>" ),
      QStringLiteral( "Excludes --console-debug. Given alone, it holds for the console switched on in Settings (with no window it requires --console-name). An absolute, existing folder: a console connection below admin may name a file only inside it (a relative path is resolved from it). Without it a command that takes a file path needs admin. A folder only the operator writes, never the data folder or one above it, nor one holding the console password, master secret or network password file." ) },
    { QStringLiteral( "--console-debug" ),
      QStringLiteral( "Requires --console-name; excludes --console-password-file, --console-max-scope and --console-file-root. Every console connection holds debug with no password, and the harness's own commands exist -- for the scenarios and development only." ) },
    { QStringLiteral( "--block-address=<host[:port]>" ),
      QStringLiteral( "Refuses both dialing out to and accepting from host[:port] from this instance's very first announcement onward -- repeatable. For deterministic test topologies; the console's own block_address command is async and can lose a startup race against this instance's first broadcast." ) },
    { QStringLiteral( "--secret-file=<path>" ),
      QStringLiteral( "Keeps this installation's secrets (database password, E2E identity key, network password) in an encrypted \"beebeep.secrets\" next to the settings, unlocked by the master secret this file holds, instead of the OS keyring -- for a machine with no usable keyring, e.g. a server." ) },
    { QStringLiteral( "--network-password-file=<path>" ),
      QStringLiteral( "Uses the file's own content (trimmed) as the network password for this run, from the very first announcement, instead of the saved one -- never stored. Two runs under two different passwords never see each other on the LAN; the scenario harness gives every run its own. A later explicit change (Settings, the console's set_network_password) replaces it and is saved as usual." ) },
    { QStringLiteral( "--restore-backup=<file>" ),
      QStringLiteral( "Restores a .beebackup file into the data folder at this start, before anything opens it: the data there is set aside, not deleted, and BeeBEEP starts again on the restored data. A file with a password asks for it in the window, or takes --restore-backup-password-file; with --no-gui it needs that file." ) },
    { QStringLiteral( "--restore-backup-password-file=<path>" ),
      QStringLiteral( "Requires --restore-backup. The backup file's password: the file's own content, read once and never stored; the file itself is left where it is." ) },
    { QStringLiteral( "--app-version=<x.y.z>" ),
      QStringLiteral( "Announces x.y.z as this instance's version for this run instead of the build's own -- never stored. For testing how versions meet: one instance posing as a newer 6.x beside another." ) },
    { QStringLiteral( "--rc-file=<path>" ),
      QStringLiteral( "Development builds only: reads this run's policy (DataFolder, [Plugins]) from <path>, an absolute path, in place of the system's beebeep.rc. Refused by a release build: the policy of an installation is the system's beebeep.rc." ) },
    { QStringLiteral( "--form-factor=<phone|tablet|desktop>" ),
      QStringLiteral( "Development builds only: the window lays out as on that device, whatever this one is -- a phone always one column. For the screenshots of a phone taken on a computer. Refused by a release build." ) },
    { QStringLiteral( "--firewall-facts=<blocked|thirdParty|policy|promptComes|allowed>" ),
      QStringLiteral( "Development builds only: every reading of the system's firewall answers with that case's facts instead of the machine's -- a Public network and the prompt's rules refused, another firewall registered, an administrator's policy, or allowed. For the screenshots of what BeeBEEP says about a firewall. Refused by a release build." ) },
    { QStringLiteral( "--bluetooth=<on|off>" ),
      QStringLiteral( "Development builds only: uses Bluetooth, or leaves it alone, whatever this system's BeeBEEP does (on Windows it is turned off for now) -- to work on it there, and to see elsewhere what a person on Windows sees. Refused by a release build." ) },
    { QStringLiteral( "--started-at-login" ),
      QStringLiteral( "Passed by the system's login entry: the window starts hidden in the tray, minimized where there is none." ) },
    { QStringLiteral( "--reset-windows" ),
      QStringLiteral( "Resets BeeBEEP's window, back to its original size and position, and every other window of BeeBEEP with it. For a window that ended where it cannot be reached. With BeeBEEP already running, it is done there at once." ) },
    { QStringLiteral( "--hide-menu-bar" ),
      QStringLiteral( "Development builds only: the window shows no menu bar, as a phone or a tablet never does. For the screenshots of the guides and the site, taken on a computer. Refused by a release build." ) },
    { QStringLiteral( "--synthetic-microphone" ),
      QStringLiteral( "Development builds only, for tests: a synthetic microphone is listed and a voice note is recorded from its synthetic voice, so a scripted window can call, and records, previews and sends a note, with no sound card. Refused by a release build." ) },
    { QStringLiteral( "--no-microphone" ),
      QStringLiteral( "Development builds only: the window lists no microphone, whatever is connected, so the call and the voice note say why they cannot start and a call to this side is answered by itself. For the screenshots of a computer with no microphone. Refused by a release build." ) },
    { QStringLiteral( "--param=<name>=<value>" ),
      QStringLiteral( "Sets one runtime scaling parameter for this run, before anything connects -- repeatable, and the same names the console's own set_parameter takes. Overrides beebeep6.ini; never a number the administrator's beebeep.rc sets, except in a development build." ) },
    { QStringLiteral( "--panic-mode" ),
      QStringLiteral( "Enables verbose debug/info logging for BeeBEEP and for the parts of Qt that never hold what a person writes; the choice also persists across restarts." ) },
    { QStringLiteral( "--no-gui" ),
      QStringLiteral( "Desktop-only headless launch: no window, no QML -- drive the instance via --console-name instead." ) },
    { QStringLiteral( "--accept-new-keys" ),
      QStringLiteral( "When the secrets file does not open with this computer's key (a data folder copied from another computer, a keyring that lost BeeBEEP's entry): set it and the database aside, not deleted, and start with new keys -- a new identity every peer sees as a key change. Without it BeeBEEP changes nothing and, with --no-gui, exits." ) },
    { QStringLiteral( "--take-over-data-folder" ),
      QStringLiteral( "When the data folder's lock names another computer (a copy on a stick or a network share) and BeeBEEP is not open there any more: remove that lock and open the folder. Never use it while BeeBEEP runs on that computer -- two copies would write one database." ) },
    { QStringLiteral( "--no-discovery" ),
      QStringLiteral( "Never announce this instance and never listen for announcements (no broadcast, multicast, IPv6 announce or Bonjour): it stays reachable only at an address a peer already has, and still dials whatever address it is given. For building a deliberate test topology, e.g. a star." ) },
    { QStringLiteral( "--test-plugin" ),
      QStringLiteral( "Registers the in-process echo test plugin (id net.beebeep.test.echo, a persistent correspondence mode and a live one) so that the scenario harness can drive plugin sessions through the console. Debug builds of beebeep only; ignored elsewhere." ) },
    { QStringLiteral( "--version" ),
      QStringLiteral( "Prints the version and the network format version, then exits immediately." ) },
    { QStringLiteral( "--help, -h" ),
      QStringLiteral( "Prints this usage text and exits immediately." ) }
  };
  return options;
}

bool helpRequested( int argc, char* argv[] )
{
  return rawFlagPresent( argc, argv, "--help" ) || rawFlagPresent( argc, argv, "-h" );
}

bool versionRequested( int argc, char* argv[] )
{
  return rawFlagPresent( argc, argv, "--version" );
}

bool rawFlagPresent( int argc, char* argv[], const char* flag )
{
  for( int i = 1; i < argc; ++i )
  {
    if( std::strcmp( argv[i], flag ) == 0 )
      return true;
  }
  return false;
}

QString rawArgumentValue( int argc, char* argv[], const char* prefix )
{
  QStringList raw_arguments;
  for( int i = 0; i < argc; ++i )
    raw_arguments.append( QString::fromLocal8Bit( argv[i] ) );
  return argumentValue( normalized( raw_arguments ), QLatin1String( prefix ) );
}

QStringList normalized( const QStringList& arguments )
{
  QStringList joined;
  for( qsizetype i = 0; i < arguments.size(); ++i )
  {
    const QString& argument = arguments.at( i );
    const bool takes_a_value = i > 0 && std::ranges::any_of( c_valueArgPrefixes, [ &argument ]( const char* prefix ) { return argument == QLatin1String( prefix ).chopped( 1 ); } );
    if( takes_a_value && i + 1 < arguments.size() && !arguments.at( i + 1 ).startsWith( QLatin1String( "--" ) ) )
    {
      joined.append( argument + QLatin1Char( '=' ) + arguments.at( i + 1 ) );
      ++i;
      continue;
    }
    joined.append( argument );
  }
  return joined;
}

QStringList withoutOneStartAnswers( const QStringList& arguments )
{
  QStringList kept;
  for( const QString& argument : normalized( arguments ) )
  {
    const bool restore_option = std::ranges::any_of( c_restoreArgPrefixes, [ &argument ]( const char* prefix )
    {
      return argument.startsWith( QLatin1String( prefix ) ) || argument == QLatin1String( prefix ).chopped( 1 );
    } );
    if( !restore_option && argument != QLatin1String( "--accept-new-keys" ) && argument != QLatin1String( "--started-at-login" )
        && argument != QLatin1String( "--take-over-data-folder" ) && argument != QLatin1String( "--reset-windows" ) )
      kept.append( argument );
  }
  return kept;
}

QStringList restoreAnswers( const QString& backup_file, bool accept_new_keys )
{
  QStringList answers { QLatin1String( c_restoreBackupArgPrefix ) + backup_file };
  if( accept_new_keys )
    answers.append( QStringLiteral( "--accept-new-keys" ) );
  return answers;
}

QStringList unknownOptions( const QStringList& arguments )
{
  QStringList unknown;
  const QStringList joined = normalized( arguments );
  for( qsizetype i = 1; i < joined.size(); ++i )
  {
    const QString& argument = joined.at( i );
    if( !argument.startsWith( QLatin1String( "--" ) ) )
      continue; // a value, a path the system opens with BeeBEEP, or one of the system's own single-dash options (-psn_, -NS..., -Embedding)
    const QString name = argument.section( QLatin1Char( '=' ), 0, 0 );
    const bool ours_with_value = std::ranges::any_of( c_valueArgPrefixes, [ &argument ]( const char* prefix ) { return argument.startsWith( QLatin1String( prefix ) ); } );
    const bool ours_without = std::ranges::any_of( c_bareFlags, [ &argument ]( const char* flag ) { return argument == QLatin1String( flag ); } );
    // A value flag written bare, with no value after it: its own refusal says what it needs, never "unknown".
    const bool ours_missing_its_value = std::ranges::any_of( c_valueArgPrefixes, [ &argument ]( const char* prefix ) { return argument == QLatin1String( prefix ).chopped( 1 ); } );
    const bool qts = std::ranges::any_of( c_qtOptions, [ &name ]( const char* option ) { return name.mid( 2 ) == QLatin1String( option ); } );
    if( !ours_with_value && !ours_without && !ours_missing_its_value && !qts )
      unknown.append( argument );
  }
  return unknown;
}

const char* dataFolderPrefix() noexcept
{
  return c_dataFolderArgPrefix;
}

const char* rcFilePrefix() noexcept
{
  return c_rcFileArgPrefix;
}

const QStringList& formFactorWords()
{
  static const QStringList words = { QStringLiteral( "phone" ), QStringLiteral( "tablet" ), QStringLiteral( "desktop" ) };
  return words;
}

QStringList repeatedFlags( const QStringList& given_arguments )
{
  const QStringList arguments = normalized( given_arguments );
  QStringList repeated;
  for( const char* prefix : c_singleValuedArgPrefixes )
  {
    const QLatin1String prefix_string( prefix );
    const auto occurrences = std::count_if( arguments.cbegin(), arguments.cend(), [ prefix_string ]( const QString& argument ) { return argument.startsWith( prefix_string ); } );
    if( occurrences > 1 )
      repeated.append( QString( prefix_string.chopped( 1 ) ) );
  }
  return repeated;
}

CommandLineArguments parse( const QStringList& given_arguments )
{
  const QStringList arguments = normalized( given_arguments );
  CommandLineArguments parsed;

  const QString listen_port_argument = argumentValue( arguments, QLatin1String( c_listenPortArgPrefix ) );
  if( !listen_port_argument.isEmpty() )
    parsed.listenPort = listen_port_argument.toUShort();

  parsed.identitySeed = argumentValue( arguments, QLatin1String( c_identitySeedArgPrefix ) );
  parsed.catalogueSource = argumentValue( arguments, QLatin1String( c_catalogueSourceArgPrefix ) );
  parsed.displayName = argumentValue( arguments, QLatin1String( c_displayNameArgPrefix ) );
  parsed.language = argumentValue( arguments, QLatin1String( c_languageArgPrefix ) );
  parsed.consoleName = argumentValue( arguments, QLatin1String( c_consoleNameArgPrefix ) );
  parsed.consolePasswordFile = argumentValue( arguments, QLatin1String( c_consolePasswordFileArgPrefix ) );
  parsed.consoleMaxScope = argumentValue( arguments, QLatin1String( c_consoleMaxScopeArgPrefix ) );
  parsed.consoleFileRoot = argumentValue( arguments, QLatin1String( c_consoleFileRootArgPrefix ) );
  // A console flag with no value (a value written apart is joined above) would
  // otherwise read as not given at all: a cap or a role file silently absent is
  // the insecure answer.
  for( const char* prefix : { c_consoleNameArgPrefix, c_consolePasswordFileArgPrefix, c_consoleMaxScopeArgPrefix, c_consoleFileRootArgPrefix } )
  {
    const QString bare_flag = QLatin1String( prefix ).chopped( 1 );
    if( arguments.contains( bare_flag ) )
      parsed.consoleFlagsWithoutValue.append( bare_flag );
  }
  parsed.secretFile = argumentValue( arguments, QLatin1String( c_secretFileArgPrefix ) );
  parsed.networkPasswordFile = argumentValue( arguments, QLatin1String( c_networkPasswordFileArgPrefix ) );
  parsed.appVersion = argumentValue( arguments, QLatin1String( c_appVersionArgPrefix ) );
  parsed.rcFile = argumentValue( arguments, QLatin1String( c_rcFileArgPrefix ) );
  parsed.rcFileWithoutValue = arguments.contains( QLatin1String( c_rcFileArgPrefix ).chopped( 1 ) );
  parsed.formFactor = argumentValue( arguments, QLatin1String( c_formFactorArgPrefix ) );
  parsed.formFactorWithoutValue = arguments.contains( QLatin1String( c_formFactorArgPrefix ).chopped( 1 ) );
  parsed.firewallFacts = argumentValue( arguments, QLatin1String( c_firewallFactsArgPrefix ) );
  parsed.firewallFactsWithoutValue = arguments.contains( QLatin1String( c_firewallFactsArgPrefix ).chopped( 1 ) );
  parsed.bluetooth = argumentValue( arguments, QLatin1String( c_bluetoothArgPrefix ) );
  parsed.bluetoothWithoutValue = arguments.contains( QLatin1String( c_bluetoothArgPrefix ).chopped( 1 ) );
  parsed.restoreBackup = argumentValue( arguments, QLatin1String( c_restoreBackupArgPrefix ) );
  parsed.restoreBackupPasswordFile = argumentValue( arguments, QLatin1String( c_restoreBackupPasswordFileArgPrefix ) );
  parsed.restoreBackupWithoutValue = arguments.contains( QLatin1String( c_restoreBackupArgPrefix ).chopped( 1 ) )
                                     || arguments.contains( QLatin1String( c_restoreBackupPasswordFileArgPrefix ).chopped( 1 ) );

  const QLatin1String parameter_prefix( c_parameterArgPrefix );
  for( const QString& argument : arguments )
  {
    if( argument.startsWith( parameter_prefix ) )
      parsed.parameters.append( argument.mid( parameter_prefix.size() ) );
  }

  const QLatin1String block_address_prefix( c_blockAddressArgPrefix );
  for( const QString& argument : arguments )
  {
    if( !argument.startsWith( block_address_prefix ) )
      continue;

    const QString value = argument.mid( block_address_prefix.size() );
    NetworkAddress address;
    if( address.fromString( value ) )
      parsed.blockedAddresses.append( address );
    else
      parsed.unparsableBlockedAddresses.append( value );
  }

  parsed.panicMode = arguments.contains( QStringLiteral( "--panic-mode" ) );
  parsed.noGui = arguments.contains( QStringLiteral( "--no-gui" ) );
  parsed.noDiscovery = arguments.contains( QStringLiteral( "--no-discovery" ) );
  parsed.acceptNewKeys = arguments.contains( QStringLiteral( "--accept-new-keys" ) );
  parsed.takeOverDataFolder = arguments.contains( QStringLiteral( "--take-over-data-folder" ) );
  parsed.consoleDebug = arguments.contains( QStringLiteral( "--console-debug" ) );
  parsed.testPlugin = arguments.contains( QStringLiteral( "--test-plugin" ) );
  parsed.hideMenuBar = arguments.contains( QStringLiteral( "--hide-menu-bar" ) );
  parsed.syntheticMicrophone = arguments.contains( QStringLiteral( "--synthetic-microphone" ) );
  parsed.noMicrophone = arguments.contains( QStringLiteral( "--no-microphone" ) );
  parsed.resetWindows = arguments.contains( QStringLiteral( "--reset-windows" ) );
  parsed.startedAtLogin = arguments.contains( QStringLiteral( "--started-at-login" ) );
  return parsed;
}

void printUsage( const QString& executable_name )
{
  std::cout << "Usage: " << executable_name.toStdString() << " [options]\n\n";
  for( const Option& option : all() )
    std::cout << "  " << option.flag.toStdString() << "\n      " << option.description.toStdString() << "\n";
}

QString versionText( const QString& executable_name, const QString& application_version, const QString& commit_hash )
{
  return QStringLiteral( "%1 %2 (network format %3, commit %4)" )
    .arg( executable_name, application_version )
    .arg( Message::networkFormatVersion() )
    .arg( CommitStamp::shortened( commit_hash ) );
}

} // namespace CommandLineOptions
