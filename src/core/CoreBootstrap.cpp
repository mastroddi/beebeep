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

#include "CoreBootstrap.h"
#include "BackupCopies.h"
#include "BackupRestore.h"
#include "BackupRestoreAtStart.h"
#include "CatalogueInstaller.h"
#include "EchoTestPlugin.h"
#include "InstallationPackage.h"
#include "MainThreadBacktrace.h"
#include "MainThreadStage.h"
#include "OpenFileLimit.h"
#include "PasswordFile.h"
#include "UpdateCheckFacts.h"
#if defined( BEEBEEP_USE_MINI_APPS )
#include "EchoTestMiniApp.h"
#include "LocalSocketPath.h"
#include "MiniAppBrowserRoute.h"
#include "MiniAppInstaller.h"
#include "MiniAppPlugin.h"
#include "MiniAppServer.h"
#endif
#include "PluginBridgeServer.h"
#include "PluginHost.h"
#include "PluginLoader.h"
#include "ProcessExternalAppLauncher.h"
#include "BeeHostsFile.h"
#include "MessageChangeConfigStore.h"
#include "CommandLineOptions.h"
#include "CrashPlatformFacts.h"
#include "CrashReportStore.h"
#include "CrashSnapshot.h"
#include "ConsoleFileRootRules.h"
#include "ConsoleScopeWords.h"
#include "ConsoleServerConfig.h"
#include "CoreThread.h"
#include "CoreThreadWait.h"
#include "DiagnosticsConfigStore.h"
#include "ThreadHandOff.h"
#include "DataFolderPath.h"
#include "LanguageStore.h"
#include "ListedHostsPolicy.h"
#include "ListenPortStore.h"
#include "LocalUserStore.h"
#include "LocalIdentity.h"
#include "LocalIdentityStore.h"
#include "Log.h"
#include "LogText.h"
#include "MasterSecretFile.h"
#include "KeychainMasterSecret.h"
#include "MasterSecretStore.h"
#include "PresetFirewallProbe.h"
#include "NetworkDefaults.h"
#include "NoKeyringSecretStore.h"
#include "PortableMode.h"
#include "PrivateFolder.h"
#include "RcFile.h"
#include "RcParameterLayer.h"
#include "RcPolicy.h"
#include "SettingsFilePath.h"
#include "SmartGamesSwitch.h"
#include "BluetoothTurnedOff.h"
#if defined( Q_OS_WIN )
#include "QtDispatcherWindowGuard.h"
#endif
#include "QSettingsSecretStore.h"
#if defined( Q_OS_APPLE )
#include "AppleKeychainSecretStore.h"
#else
#include "QtKeychainSecretStore.h"
#endif
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
#include "LegacyImportReport.h"
#include "LegacyInstallationImporter.h"
#endif

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QNetworkInformation>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSysInfo>
#include <QTimer>
#include <QTranslator>
#include <QVersionNumber>

#include <algorithm>
#include <cstdlib>
#include <utility>

#include <iostream>

namespace
{

constexpr auto c_hostsFileName = "beehosts.ini";
/** The person's choice for all the games: beside each Mini App's own group, so never one's id. */
constexpr auto c_gamesEnabledKey = "MiniApps/GamesEnabled";

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
/**
 * How long the console's import of a 5.x installation waits for beebeep.db
 * to open and load: a bound, not a tuning number -- the open takes about
 * 100 ms (the key derivation), a slow disk a few seconds.
 */
constexpr int c_legacyImportDatabaseWaitMsecs = 30000;
#endif

// --rc-file is a development build's (CoreBootstrap::rcFilePath()).
#if defined( QT_NO_DEBUG )
constexpr bool c_developmentBuild = false;
#else
constexpr bool c_developmentBuild = true;
#endif
constexpr auto c_rcFileNeedsAPath = "--rc-file needs a path: --rc-file=<path>";

/**
 * @brief The network's password from path (`--network-password-file`), as PasswordFile::read() gives it; the console's role file is ConsolePasswordFile's.
 *
 * *ok is false for a file that cannot be read; an empty (post-trim) result is
 * left for the caller to reject explicitly -- never silently run with less
 * protection than explicitly asked for.
 */
QString readPasswordFile( const QString& path, bool* ok )
{
  QString password;
  *ok = PasswordFile::read( path, &password );
  return password;
}

/**
 * @brief The Contents folder of the macOS bundle the executable runs from; empty elsewhere, and for a bare executable on
 * macOS (the relay, a build folder's tests).
 *
 * **Why the plugins care**: in a bundle Contents/MacOS and Contents/PlugIns hold code only -- a manifest, a `.sig` or a `.qm`
 * there would keep codesign from sealing it -- so the application's plugins are Contents/Resources/plugins/<name>/ with their
 * libraries under Contents/PlugIns/<name>/, never plugins/ beside the executable.
 */
QString bundleContentsFolder()
{
#if defined( Q_OS_MACOS )
  QDir contents( QCoreApplication::applicationDirPath() );
  if( contents.dirName() == QLatin1String( "MacOS" ) && contents.cdUp() && contents.dirName() == QLatin1String( "Contents" ) )
    return contents.absolutePath();
#endif
  return QString();
}

/** @brief The secret files of this start and what to call each: a file root may hold none of them. */
QList<std::pair<QString, QString>> consoleSecretFiles( const CommandLineArguments& arguments )
{
  return { { arguments.consolePasswordFile, QStringLiteral( "the console password file" ) },
           { arguments.secretFile, QStringLiteral( "the master secret file" ) },
           { arguments.networkPasswordFile, QStringLiteral( "the network password file" ) } };
}

/**
 * @brief Keeps the games on where somebody plays already: no choice made yet, and a game of their own installed.
 *
 * **Deliberately only a game installed from a file**: one that came with BeeBEEP is nobody's choice. The choice is stored by the
 * signal, so removing that game later turns nothing off.
 */
void keepGamesOnWherePlayed( PluginHost& host, const QSettings& settings )
{
  if( !host.areGamesTurnedOff() || settings.contains( QLatin1String( c_gamesEnabledKey ) ) )
    return;
  const QList<PluginInterface*> registered = host.registeredPlugins();
  const bool plays = std::ranges::any_of( registered, [ &host ]( const PluginInterface* plugin )
  {
    const PluginManifest manifest = plugin->manifest();
    return manifest.category == PluginManifest::Category::Game && host.isInstalledFromFile( manifest.id );
  } );
  if( plays )
    host.setGamesTurnedOff( false );
}
} // anonymous namespace

std::optional<int> CoreBootstrap::handleImmediateOptions( int argc, char* argv[], const QString& executable_name, const QString& application_version,
                                                          const QString& commit_hash )
{
  if( CommandLineOptions::helpRequested( argc, argv ) )
  {
    CommandLineOptions::printUsage( executable_name );
    return 0;
  }

  if( CommandLineOptions::versionRequested( argc, argv ) )
  {
    std::cout << CommandLineOptions::versionText( executable_name, application_version, commit_hash ).toStdString() << "\n";
    return 0;
  }

  // Before resolveDataFolder() creates anything: a repeated --data-folder is refused here too.
  QStringList arguments; // the program first, as QCoreApplication::arguments() gives it
  for( int i = 0; i < argc; ++i )
    arguments.append( QString::fromLocal8Bit( argv[i] ) );
  if( const QStringList repeated = CommandLineOptions::repeatedFlags( arguments ); !repeated.isEmpty() )
  {
    std::cerr << executable_name.toStdString() << ": " << repeated.first().toStdString() << " is given more than once -- give it once\n";
    return 1;
  }
  // A typo must never start on the default profile with the option it meant left out.
  if( const QStringList unknown = CommandLineOptions::unknownOptions( arguments ); !unknown.isEmpty() )
  {
    std::cerr << executable_name.toStdString() << ": " << unknown.first().toStdString() << " is not an option of " << executable_name.toStdString()
              << " -- see --help\n";
    return 1;
  }

  return std::nullopt;
}

DiagnosticsConfig CoreBootstrap::earlyDiagnosticsConfig( const QSettings& settings, const QString& rc_file_path, const QStringList& parameters )
{
  DiagnosticsConfig diagnostics_config = DiagnosticsConfigStore::load( settings );
  // The same plan Core applies (RcParameterLayer): its warnings are Core's to say.
  const RcParameterLayer layer = RcParameterLayer::plan( RcPolicy::namedParameters( rc_file_path ), parameters, c_developmentBuild );
  for( const auto& [name, value] : layer.toApply )
    (void)DiagnosticsConfigStore::applyNamedParameter( diagnostics_config, name, value, nullptr ); // another family's: Core judges it
  return diagnostics_config;
}

void CoreBootstrap::logRcFile() const
{
  // One line per key, in the file's order: a person who sends the log
  // shows what the administrator's file does here, without the file.
  const RcFile rc = RcFile::read( m_rcFilePath );
  qCInfo( lcApp ).noquote() << QStringLiteral( "%1: rc %2:" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ) ) << rc.formWords();
  for( const QString& warning : rc.warnings() )
    qCWarning( lcApp ).noquote() << QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning );
  for( const QString& notice : { RcPolicy::relativeDataFolderNotice( m_rcFilePath ), RcPolicy::misreadDataFolderNotice( m_rcFilePath, dataFolder() ) } )
  {
    if( !notice.isEmpty() )
      qCWarning( lcApp ).noquote() << QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), notice );
  }
  for( const QString& line : rc.describedLines() )
    qCInfo( lcApp ).noquote() << QStringLiteral( "%1: %2" ).arg( m_executableName, line );
}

void CoreBootstrap::logUnreadLegacyRcFiles() const
{
  // A 5.x rc where 5.x looked and this version does not, or this version's
  // rc beside the program: the administrator's policy, silently gone,
  // unless the log says where it belongs.
  QStringList folders;
  for( const QString& own : RcPolicy::ownRcFiles() )
    folders.append( QFileInfo( own ).absolutePath() );
  for( const QString& candidate : RcPolicy::legacyInstallRcFiles() )
    folders.append( QFileInfo( candidate ).absolutePath() );
  folders.append( RcPolicy::unreadLegacyRcFolders() );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  folders.append( LegacyInstallationImporter::candidateDataFolders( LegacyInstallationImporter::defaultLocations() ) );
#endif
  for( const QString& unread : RcPolicy::unreadLegacyRcFiles( folders, m_rcFilePath ) )
    qCWarning( lcApp ) << qPrintable( m_executableName ) << ": a 5.x beebeep.rc in" << LogText::ownPath( unread )
                       << "is not read -- this version reads" << LogText::ownPath( RcPolicy::defaultRcFilePath() ) << "alone: move it there";
  for( const QString& misplaced : RcPolicy::misplacedRcFiles( RcPolicy::legacyInstallRcFiles(), m_rcFilePath ) )
    qCWarning( lcApp ) << qPrintable( m_executableName ) << ": the beebeep.rc in" << LogText::ownPath( misplaced )
                       << "is not read: there only a 5.x one is -- this version's belongs in" << LogText::ownPath( RcPolicy::ownRcFiles().value( 0 ) );
}

QString CoreBootstrap::rcFilePath( const QString& rc_file_argument, bool development_build, QString* error )
{
  error->clear();
  if( rc_file_argument.isNull() )
    return RcPolicy::defaultRcFilePath();
  if( !development_build )
  {
    *error = QStringLiteral( "--rc-file is for development builds: the policy of an installation is the system's beebeep.rc" );
    return QString();
  }
  if( rc_file_argument.isEmpty() )
  {
    *error = QLatin1String( c_rcFileNeedsAPath );
    return QString();
  }
  if( !QDir::isAbsolutePath( rc_file_argument ) )
  {
    *error = QStringLiteral( "--rc-file needs an absolute path, not \"%1\"" ).arg( rc_file_argument );
    return QString();
  }
  const QFileInfo info( rc_file_argument );
  if( !info.isFile() )
  {
    *error = QStringLiteral( "--rc-file names no file: \"%1\"" ).arg( rc_file_argument );
    return QString();
  }
  if( QFile file( rc_file_argument ); !file.open( QIODevice::ReadOnly ) )
  {
    *error = QStringLiteral( "--rc-file cannot be read: \"%1\" -- %2" ).arg( rc_file_argument, file.errorString() );
    return QString();
  }
  return rc_file_argument;
}

QString CoreBootstrap::administratorHostsFilePath( const QString& rc_file_path )
{
  if( rc_file_path.isEmpty() )
    return QString();
  return QDir::cleanPath( QFileInfo( rc_file_path ).absolutePath() + QLatin1Char( '/' ) + QLatin1String( c_hostsFileName ) );
}

QStringList CoreBootstrap::hostsFilePaths( const QString& rc_file_path, const QString& data_folder, bool ignore_user_file )
{
  QStringList file_paths;
  const QString administrator_file_path = administratorHostsFilePath( rc_file_path );
  if( !administrator_file_path.isEmpty() )
    file_paths.append( administrator_file_path );
  if( ignore_user_file )
    return file_paths;

  const QString user_file_path = QDir::cleanPath( QFileInfo( data_folder + QLatin1Char( '/' ) + QLatin1String( c_hostsFileName ) ).absoluteFilePath() );
  if( user_file_path != administrator_file_path )
    file_paths.append( user_file_path );
  return file_paths;
}

QString CoreBootstrap::resourceFolderPath( const QString& rc_file_path, const QString& application_dir_path )
{
  if( !rc_file_path.isEmpty() )
  {
    const QFileInfo administrator_folder( QFileInfo( rc_file_path ).absolutePath() );
    if( administrator_folder.isDir() )
      return QDir::cleanPath( administrator_folder.absoluteFilePath() );
  }
  const QString installation_folder = QDir::cleanPath( application_dir_path );
  // A bundle's executable lives in Name.app/Contents/MacOS: the folder that holds Name.app.
  const QString bundle_inside = QStringLiteral( "/Contents/MacOS" );
  if( installation_folder.endsWith( QStringLiteral( ".app" ) + bundle_inside ) )
    return QFileInfo( installation_folder.chopped( bundle_inside.size() ) ).absolutePath(); // Name.app's own folder
  return installation_folder;
}

bool CoreBootstrap::grantsBluetoothAtStart( bool headless, NodeClass node_class ) noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  Q_UNUSED( headless )
  Q_UNUSED( node_class )
  return false;
#else
  return headless && node_class != NodeClass::Relay;
#endif
}

QString CoreBootstrap::formFactorError( const CommandLineArguments& arguments, bool development_build, bool headless )
{
  if( arguments.formFactor.isNull() && !arguments.formFactorWithoutValue )
    return QString();
  if( !development_build )
    return QStringLiteral( "--form-factor is for development builds: an installation lays out as the device it runs on" );
  if( headless )
    return QStringLiteral( "--form-factor lays out a window: this start has none" );
  if( arguments.formFactorWithoutValue || !CommandLineOptions::formFactorWords().contains( arguments.formFactor ) )
    return QStringLiteral( "--form-factor needs phone, tablet or desktop: --form-factor=phone" );
  return QString();
}

QString CoreBootstrap::hideMenuBarError( const CommandLineArguments& arguments, bool development_build, bool headless )
{
  if( !arguments.hideMenuBar )
    return QString();
  if( !development_build )
    return QStringLiteral( "--hide-menu-bar is for development builds: an installation keeps the menu bar of its desktop window" );
  if( headless )
    return QStringLiteral( "--hide-menu-bar hides a window's menu bar: this start has no window" );
  return QString();
}

QString CoreBootstrap::syntheticMicrophoneError( const CommandLineArguments& arguments, bool development_build, bool headless )
{
  if( !arguments.syntheticMicrophone )
    return QString();
  if( !development_build )
    return QStringLiteral( "--synthetic-microphone is for development builds: an installation records from the person's microphone" );
  if( headless )
    return QStringLiteral( "--synthetic-microphone records voice notes in a window: this start has none" );
  return QString();
}

QString CoreBootstrap::noMicrophoneError( const CommandLineArguments& arguments, bool development_build, bool headless )
{
  if( !arguments.noMicrophone )
    return QString();
  if( !development_build )
    return QStringLiteral( "--no-microphone is for development builds: an installation lists the person's microphones" );
  if( headless )
    return QStringLiteral( "--no-microphone hides the microphones of a window: this start has none" );
  if( arguments.syntheticMicrophone )
    return QStringLiteral( "--no-microphone and --synthetic-microphone contradict each other: give one" );
  return QString();
}

QString CoreBootstrap::firewallFactsError( const CommandLineArguments& arguments, bool development_build )
{
  if( arguments.firewallFacts.isNull() && !arguments.firewallFactsWithoutValue )
    return QString();
  if( !development_build )
    return QStringLiteral( "--firewall-facts is for development builds: an installation reads the system's firewall" );
  if( arguments.firewallFactsWithoutValue || !PresetFirewallProbe::presetNames().contains( arguments.firewallFacts ) )
    return QStringLiteral( "--firewall-facts needs %1: --firewall-facts=blocked" ).arg( PresetFirewallProbe::presetNames().join( QStringLiteral( ", " ) ) );
  return QString();
}

QString CoreBootstrap::bluetoothError( const CommandLineArguments& arguments, bool development_build )
{
  if( arguments.bluetooth.isNull() && !arguments.bluetoothWithoutValue )
    return QString();
  if( !development_build )
    return QStringLiteral( "--bluetooth is for development builds: an installation uses Bluetooth where BeeBEEP supports it" );
  if( arguments.bluetoothWithoutValue || ( arguments.bluetooth != QLatin1String( "on" ) && arguments.bluetooth != QLatin1String( "off" ) ) )
    return QStringLiteral( "--bluetooth needs on or off: --bluetooth=off" );
  return QString();
}

std::optional<QString> CoreBootstrap::resolveDataFolder( int argc, char* argv[], const QString& executable_name )
{
  const std::string prefix = executable_name.toStdString() + ": ";

  // Refused here, before anything is created, for every executable: a flag written without its "=" would read as not given.
  const QByteArray bare_rc_file_flag = QByteArray( CommandLineOptions::rcFilePrefix() ).chopped( 1 );
  if( CommandLineOptions::rawFlagPresent( argc, argv, bare_rc_file_flag.constData() ) )
  {
    std::cerr << prefix << c_rcFileNeedsAPath << "\n";
    return std::nullopt;
  }
  QString rc_path_error;
  const QString rc_file_path = rcFilePath( CommandLineOptions::rawArgumentValue( argc, argv, CommandLineOptions::rcFilePrefix() ), c_developmentBuild, &rc_path_error );
  if( !rc_path_error.isEmpty() )
  {
    std::cerr << prefix << rc_path_error.toStdString() << "\n";
    return std::nullopt;
  }

  // A beebeep.rc admin policy (see RcPolicy.h) at its one fixed,
  // admin-only-writable location wins over everything, including an
  // explicit --data-folder: it's a locked policy, not a default.
  QString rc_error;
  const QString rc_data_folder = RcPolicy::dataFolderOverride( rc_file_path, &rc_error );
  if( !rc_error.isEmpty() )
  {
    std::cerr << prefix << rc_file_path.toStdString() << ": DataFolder/Path is invalid: " << rc_error.toStdString() << "\n";
    return std::nullopt;
  }

  const QString data_folder_argument = CommandLineOptions::rawArgumentValue( argc, argv, CommandLineOptions::dataFolderPrefix() );

  QString data_folder;
  if( !rc_data_folder.isEmpty() )
  {
    data_folder = rc_data_folder;
    if( !data_folder_argument.isEmpty() )
    {
      std::cerr << prefix << rc_file_path.toStdString() << " locks the data folder to \"" << data_folder.toStdString()
                << "\" -- ignoring --data-folder given on the command line\n";
    }
  }
  else
  {
    // Expands a "{account}" token (see DataFolderPath.h) -- a no-op,
    // including for the never-given case, unless the token is present.
    QString data_folder_error;
    data_folder = DataFolderPath::resolve( data_folder_argument, &data_folder_error );
    if( !data_folder_error.isEmpty() )
    {
      std::cerr << prefix << "--data-folder is invalid: " << data_folder_error.toStdString() << "\n";
      return std::nullopt;
    }
  }

  if( !data_folder.isEmpty() && !QDir().mkpath( data_folder ) )
  {
    std::cerr << prefix << "data folder could not be created: " << data_folder.toStdString() << "\n";
    return std::nullopt;
  }

  return data_folder;
}

CoreBootstrap::CoreBootstrap( const QString& application_name, const QString& application_version, const QString& data_folder, bool headless,
                              qint64 build_epoch_secs )
 : m_headless( headless ),
   m_buildEpochSecs( build_epoch_secs )
{
  Q_ASSERT_X( QCoreApplication::instance(), "CoreBootstrap", "construct the application object first" );

  QCoreApplication::setApplicationName( application_name );
  QCoreApplication::setOrganizationName( QStringLiteral( "MarcoMastroddiSW" ) );
  QCoreApplication::setOrganizationDomain( QStringLiteral( "beebeep.net" ) );
  QCoreApplication::setApplicationVersion( application_version );
  m_executableName = QFileInfo( QCoreApplication::applicationFilePath() ).fileName();
  qCDebug( lcApp ) << "Starting" << qPrintable( application_name ) << "version" << qPrintable( application_version )
                   << "at" << qPrintable( QDateTime::currentDateTime().toString( Qt::ISODate ) );

  m_arguments = CommandLineOptions::parse( QCoreApplication::arguments() );
  // The folder in force is the portable one when nothing names another (SettingsFilePath::filePath()'s order).
  m_isPortable = data_folder.isEmpty() && !PortableMode::detect().isEmpty();

  // After the application name is set: the platform default location
  // depends on it. An empty path (the config folder could not be created)
  // falls back to QSettings' native default. Core's instance and the GUI
  // thread's are two objects on the one file.
  QString settings_folder = data_folder;
#if defined( Q_OS_APPLE )
  // The default folder moved out of Library/Preferences (SettingsFilePath::defaultFolder()): an
  // earlier build's data moves along, once, before anything in it is opened. A folder chosen
  // (--data-folder, beebeep.rc) or a portable one stays where it is.
  if( settings_folder.isEmpty() && PortableMode::detect().isEmpty() )
  {
#if defined( Q_OS_IOS )
    const DataFolderMove::InUseProbe in_use = []( const QString& ) { return false; }; // iOS runs one process of an app
#else
    const DataFolderMove::InUseProbe in_use = &SingleInstanceGuard::isOwned;
#endif
    mp_dataFolderMove = std::make_unique<DataFolderMove>( SettingsFilePath::previousDefaultFolder(), SettingsFilePath::defaultFolder(), in_use );
    mp_dataFolderMove->run();
    settings_folder = mp_dataFolderMove->folder();
  }
#endif
  const QString settings_file_path = SettingsFilePath::resolve( settings_folder, SettingsFilePath::fileName() );
  mp_settings = SettingsFilePath::open( settings_file_path );
  mp_guiSettings = SettingsFilePath::open( settings_file_path );

  // [Language]: the folder first, then the chosen language or the
  // system's whole preferred-language list; --language= still overrides
  // both in start().
  m_translationLoader.setSearchFolder( LanguageStore::effectiveTranslationsFolder( *mp_settings ) );
  const QString chosen_locale = LanguageStore::locale( *mp_settings );
  if( chosen_locale.isEmpty() )
    m_translationLoader.setLanguage( QLocale::system() );
  else
    m_translationLoader.setLanguage( chosen_locale );
}

CoreBootstrap::~CoreBootstrap()
{
  const MainThreadStage stage( "ending Core's services" );
  // What the build made on Core's thread ends there, within its budget.
  bool core_ended = true;
  if( mp_coreThread )
    core_ended = mp_coreThread->stop( [ this ]() { tearDownCore(); }, m_diagnosticsConfig.coreShutdownBudgetMsecs );
  else
    tearDownCore(); // start() refused before Core's thread: what was made ends here
  if( mp_guiSettings )
    mp_guiSettings->sync();
  if( !core_ended )
  {
    // **Deliberately the process ends here**: the members still in use on
    // Core's thread cannot be destroyed under it, nor waited for longer.
    qCCritical( lcApp ) << qPrintable( m_executableName ) << ": Core's services did not stop within" << m_diagnosticsConfig.coreShutdownBudgetMsecs
                        << "ms -- ending the process without them";
    if( mp_runMarker )
      mp_runMarker->noteTeardownOverran();
    std::_Exit( EXIT_FAILURE );
  }
  m_pluginTranslators.clear(); // on this thread, the application's, once the plugins are unloaded
  if( mp_settings )
    mp_settings->sync();
  // Last: a run that dies in its own teardown did not end. Every return of start() and every quit passes here.
  if( mp_runMarker )
    mp_runMarker->end();
}

void CoreBootstrap::waitPatientlyForCore( const char* what )
{
  ShutdownSignalHandler* handler = mp_shutdownSignalHandler.get();
  const auto asked_to_quit = [ handler ]() { return handler && handler->signalArrived(); };
  if( mp_coreThread->waitPatiently( m_diagnosticsConfig.coreStartupBudgetMsecs, what, asked_to_quit ) || !asked_to_quit() )
    return;

  qCWarning( lcApp ) << qPrintable( m_executableName ) << ": start given up -- asked to quit (SIGINT/SIGTERM) while waiting for" << what << "-- ending the process without it";
  std::_Exit( EXIT_SUCCESS ); // as a signal's quit ends: the log's lines are already flushed, line by line
}

void CoreBootstrap::tearDownCore()
{
  // A quit: the plugins going announce nothing (their capabilities would reach every peer just before the Bye).
  if( mp_coreServices && mp_coreServices->core() != nullptr )
    mp_coreServices->core()->pluginHost().beginQuit();
  // The loaded libraries' sessions are their code: unregistered and unloaded while Core still exists.
  mp_pluginLoader.reset();
#if defined( BEEBEEP_USE_MINI_APPS )
  // The test bundle's sessions are served by the mini-app server and attached to the bridge: unregistered (its sessions ended)
  // before either goes, and while Core still exists.
  if( mp_testMiniApp && mp_coreServices && mp_coreServices->core() != nullptr )
    mp_coreServices->core()->pluginHost().unregisterPlugin( mp_testMiniApp->manifest().id );
  mp_testMiniApp.reset();
  mp_catalogueInstaller.reset();
  mp_miniAppInstaller.reset();
  mp_miniAppBrowserRoute.reset(); // after the plugins whose sessions point at it, before the server that holds the pointer
  // The bridge before the web server: the pages' connections it owns hold sockets their bundle ports accepted.
  mp_pluginBridgeServer.reset();
  mp_miniAppServer.reset();
#else
  mp_pluginBridgeServer.reset();
#endif
  mp_externalAppLauncher.reset();
  // The test plugin's sessions are its code: unregistered while Core still exists.
  if( mp_testPlugin && mp_coreServices && mp_coreServices->core() != nullptr )
    mp_coreServices->core()->pluginHost().unregisterPlugin( mp_testPlugin->manifest().id );
  // Then the services, whose threads stop while the settings they use still exist, and the test plugin after Core.
  mp_coreServices.reset();
  mp_testPlugin.reset();
}

void CoreBootstrap::onQuitAskedBySystem()
{
  noteQuitAskedBySystem();
  QCoreApplication::quit();
}

void CoreBootstrap::noteQuitAskedBySystem()
{
  postToCore( [ this ]()
  {
    if( mp_coreServices )
      mp_coreServices->noteQuitAskedBySystem();
  } );
}

void CoreBootstrap::postToCore( std::function<void()> work )
{
  if( !mp_coreThread || !mp_coreThread->context() )
    return; // nothing running there yet, or no longer
  QMetaObject::invokeMethod( mp_coreThread->context(), ThreadHandOff::wrap( std::move( work ) ), Qt::QueuedConnection );
}

void CoreBootstrap::setIdentityDerivation( const std::function<QUuid( const QString&, const QString& )>& derive )
{
  m_identityDerivation = derive;
}

void CoreBootstrap::setDefaultDisplayName( const QString& display_name )
{
  m_defaultDisplayName = display_name;
}

void CoreBootstrap::setTestPluginAllowed( bool allowed )
{
  m_testPluginAllowed = allowed;
}

void CoreBootstrap::setPluginLoadingAllowed( bool allowed )
{
  m_pluginLoadingAllowed = allowed;
}

void CoreBootstrap::setMiniAppBrowserOpener( std::function<bool( const QUrl& )> opener )
{
  m_miniAppBrowserOpener = std::move( opener );
}

void CoreBootstrap::setMiniAppColorScheme( bool dark )
{
  m_miniAppDark = dark; // read by the build, if it has not run yet
#if defined( BEEBEEP_USE_MINI_APPS )
  postToCore( [ this, dark ]()
  {
    if( mp_miniAppServer )
      mp_miniAppServer->appearance().setColorScheme( dark );
  } );
#endif
}

void CoreBootstrap::setNodeClass( NodeClass node_class )
{
  m_nodeClass = node_class;
}

void CoreBootstrap::setReadableImageTypes( const QStringList& mime_types )
{
  m_readableImageTypes = mime_types;
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void CoreBootstrap::setLegacyVoiceConverter( std::shared_ptr<const LegacyVoiceConverterInterface> converter )
{
  mp_legacyVoiceConverter = std::move( converter );
}
#endif

std::optional<int> CoreBootstrap::start()
{
  m_startOutcome = StartOutcome::Refused; // **Deliberately the default**: an exit that names no outcome is a refusal
  const QString resolved_data_folder = dataFolder();

  // **Another account's folder is never used, nor written**: its owner can open it again at any time and change what
  // is in it -- the settings, the logs, a theme or a plugin this run would load. Before the instance guard's lock
  // file, the first thing written into it.
  if( !PrivateFolder::isOurs( resolved_data_folder ) )
  {
    std::cerr << m_executableName.toStdString() << ": the data folder \"" << resolved_data_folder.toStdString()
              << "\" belongs to another account of this computer -- BeeBEEP does not start in a folder someone else can change;"
                 " remove it or choose another (--data-folder, or the administrator's beebeep.rc)\n";
    return 1;
  }

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // Mobile OSes already enforce one instance per app. Keyed off the
  // *resolved* data folder (the platform default and portable mode too, not
  // just an explicit flag), never the OS account -- see SingleInstanceGuard
  // for why account-keying would break several instances on one machine.
  // As early as possible: before the log file, network or database do work
  // a duplicate launch would just have to tear down again.
  const SingleInstanceGuard::Acquisition acquisition = m_singleInstanceGuard.tryAcquire( resolved_data_folder, m_arguments.takeOverDataFolder,
                                                                                         asksTheRunningInstanceToRaise( m_arguments ), m_arguments.resetWindows );
  if( acquisition == SingleInstanceGuard::Acquisition::OwnedElsewhere )
  {
    // **Closed, never open**: another computer's lock is taken only on the person's word; nothing of the folder is
    // written meanwhile -- no log file, no marker, no settings.
    m_dataFolderHolderHost = m_singleInstanceGuard.holderHost();
    m_startOutcome = StartOutcome::HeldElsewhere;
    std::cerr << m_executableName.toStdString() << ": the data folder \"" << resolved_data_folder.toStdString() << "\" is open on another computer, \""
              << m_dataFolderHolderHost.toStdString() << "\" -- exiting; if BeeBEEP is not open there any more, start with --take-over-data-folder\n";
    return 1;
  }
  if( acquisition == SingleInstanceGuard::Acquisition::OwnedHere )
  {
    if( m_headless )
    {
      std::cerr << m_executableName.toStdString() << ": another instance is already running for data folder \""
                << resolved_data_folder.toStdString() << "\" -- exiting\n";
      return 1;
    }

    // The failed tryAcquire() already asked the owning instance's guard to
    // raise its window, and on Windows handed it the foreground first --
    // unless this start is the login entry's (asksTheRunningInstanceToRaise()).
    qCDebug( lcApp ) << "BeeBEEP: another instance is already running for this data folder --"
                     << ( asksTheRunningInstanceToRaise( m_arguments ) ? "asked it to raise its window, exiting" : "left as it is (a start at login), exiting" );
    m_startOutcome = StartOutcome::AlreadyRunningHere;
    return 0;
  }
#endif

  // **A restore that did not finish is put back first** -- after the guard (never while the restoring process holds
  // the folder), before the store, the keyring and every database read it. It may put `beebeep6.ini` back too, which
  // both settings instances already read: **deliberately sync(), safe only because nothing writes either of them
  // before this line** (the constructor opens them and reads the language; main() sets no value before start()), so
  // each holds no pending change and sync() reads the file put back. A write moved above this line would be written
  // over the ini put back.
  switch( BackupRestore::putBack( resolved_data_folder ) )
  {
  case BackupRestore::Recovery::NothingToDo:
    break;
  case BackupRestore::Recovery::PutBack:
    mp_settings->sync();
    mp_guiSettings->sync();
    m_restoreUndone = true;
    break;
  case BackupRestore::Recovery::Failed:
    // Half of one state and half of another: the databases stay closed, the folder as it is, for the next start.
    m_dataRefused = DatabaseOpenFailure::CannotOpen;
    break;
  }

  // What the steps before the log say reaches its file too, after the run header: the reason a folder stays open.
  Log::holdUntilInstalled();
  if( !m_startNote.isEmpty() )
    qCInfo( lcApp ) << qPrintable( m_startNote );
  // Before the log, the database or a secret is written into it: nobody else of the computer reads what follows.
  m_dataFolderPrivate = PrivateFolder::make( resolved_data_folder );

  // The constructor's "Starting" line comes before any file: this one is the first a support file's log holds.
  Log::setRunHeader( QStringLiteral( "%1: %2 %3, commit %4, Qt %5, on %6 (%7), package %8" )
                       .arg( m_executableName, QCoreApplication::applicationName(), QCoreApplication::applicationVersion(),
                             m_commitHash.isEmpty() ? QStringLiteral( "unknown" ) : m_commitHash, QLatin1String( qVersion() ),
                             QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture(),
                             UpdateCheckFacts::packageFrom( InstallationPackage::detect() ) ) );
  Log::install( resolved_data_folder );
  MainThreadBacktrace::install(); // the watchdogs below can then name the function a blocked main thread stands in
  if( mp_dataFolderMove )
  {
    if( mp_dataFolderMove->isWarning() )
      qCWarning( lcApp ) << "DataFolderMove:" << qPrintable( mp_dataFolderMove->report() );
    else
      qCDebug( lcApp ) << "DataFolderMove:" << qPrintable( mp_dataFolderMove->report() );
  }
  if( !m_dataFolderPrivate )
    qCWarning( lcApp ) << "BeeBEEP: the data folder" << qPrintable( LogText::ownPath( resolved_data_folder ) ) << "cannot be made private -- other users of this computer may be able to read it";
  noteLastRun( resolved_data_folder ); // after the instance guard: a second launch never reads a live run's marker
  loadNetworkInformation(); // before Core exists: its NetworkMonitor connects to it
  // Every link is a file: raised before the first socket, so the links this
  // node takes (NetworkLimitsConfig::maxIdentifiedLinks) leave room for the
  // databases and attachments.
  (void)OpenFileLimit::raiseSoftLimit();

  SystemEventWindow* system_event_window = nullptr;
#if defined( Q_OS_WIN )
  // Before any worker thread starts: see QtDispatcherWindowGuard; a plain
  // taskkill needs it and the system event window both.
  QtDispatcherWindowGuard::install();
  mp_systemEventWindow = std::make_unique<SystemEventWindow>();
  system_event_window = mp_systemEventWindow.get();
#endif

  mp_shutdownSignalHandler = std::make_unique<ShutdownSignalHandler>( system_event_window );
  QObject::connect( mp_shutdownSignalHandler.get(), &ShutdownSignalHandler::quitRequested, mp_shutdownSignalHandler.get(), [ this ]() { onQuitAskedBySystem(); } );
#if defined( Q_OS_MACOS )
  mp_quitAppleEventHandler = std::make_unique<QuitAppleEventHandler>();
  QObject::connect( mp_quitAppleEventHandler.get(), &QuitAppleEventHandler::systemQuitAsked, mp_quitAppleEventHandler.get(), [ this ]() { onQuitAskedBySystem(); } );
#endif
#if defined( Q_OS_WIN )
  QObject::connect( mp_shutdownSignalHandler.get(), &ShutdownSignalHandler::sessionEnding, mp_shutdownSignalHandler.get(), [ this ]() { onSessionEnding(); } );
#endif
  // On this thread, where the OS delivers the sleep; its hold is set once the services exist.
  mp_systemPowerWatcher = std::make_unique<SystemPowerWatcher>( system_event_window );

  // Panic mode: --panic-mode on this launch (handed to a user for one
  // reproduction run) also persists the choice, so it keeps working on every
  // later normal launch until explicitly turned off.
  bool panic_mode = Log::isPanicModeEnabled( *mp_settings );
  if( m_arguments.panicMode )
  {
    panic_mode = true;
    Log::setPanicModeEnabled( *mp_settings, true );
  }
  if( panic_mode )
    Log::enablePanicMode();

  if( !m_arguments.language.isEmpty() )
    m_translationLoader.setLanguage( m_arguments.language );

  // The rc this run reads, the answer resolveDataFolder() had: before anything starts, so a refusal never lets the node go live.
  if( m_arguments.rcFileWithoutValue )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, QLatin1String( c_rcFileNeedsAPath ) ) ) << "-- exiting";
    return 1;
  }
  QString rc_path_error;
  m_rcFilePath = rcFilePath( m_arguments.rcFile, c_developmentBuild, &rc_path_error );
  if( !rc_path_error.isEmpty() )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, rc_path_error ) ) << "-- exiting";
    return 1;
  }
  if( !m_arguments.rcFile.isNull() )
    qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: --rc-file -- this run's policy is" ).arg( m_executableName ) ) << LogText::ownPath( m_rcFilePath ) << "in place of the system's"
                       << LogText::ownPath( RcPolicy::defaultRcFilePath() ) << ( QFileInfo::exists( RcPolicy::defaultRcFilePath() ) ? "(which exists)" : "(absent)" );
  logRcFile();
  logUnreadLegacyRcFiles();

  if( const QString form_factor_error = formFactorError( m_arguments, c_developmentBuild, m_headless ); !form_factor_error.isEmpty() )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, form_factor_error ) ) << "-- exiting";
    return 1;
  }
  if( const QString hide_menu_bar_error = hideMenuBarError( m_arguments, c_developmentBuild, m_headless ); !hide_menu_bar_error.isEmpty() )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, hide_menu_bar_error ) ) << "-- exiting";
    return 1;
  }
  if( const QString synthetic_microphone_error = syntheticMicrophoneError( m_arguments, c_developmentBuild, m_headless ); !synthetic_microphone_error.isEmpty() )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, synthetic_microphone_error ) ) << "-- exiting";
    return 1;
  }
  if( const QString no_microphone_error = noMicrophoneError( m_arguments, c_developmentBuild, m_headless ); !no_microphone_error.isEmpty() )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, no_microphone_error ) ) << "-- exiting";
    return 1;
  }
  if( const QString firewall_facts_error = firewallFactsError( m_arguments, c_developmentBuild ); !firewall_facts_error.isEmpty() )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, firewall_facts_error ) ) << "-- exiting";
    return 1;
  }
  if( const QString bluetooth_error = bluetoothError( m_arguments, c_developmentBuild ); !bluetooth_error.isEmpty() )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, bluetooth_error ) ) << "-- exiting";
    return 1;
  }

  if( const QString console_error = consoleArgumentsError( m_arguments, m_headless ); !console_error.isEmpty() )
  {
    qCCritical( lcApp ) << qPrintable( console_error ) << "-- exiting";
    return 1;
  }
  if( m_arguments.restoreBackupWithoutValue || ( m_arguments.restoreBackup.isEmpty() && !m_arguments.restoreBackupPasswordFile.isEmpty() ) )
  {
    qCCritical( lcApp ) << "BeeBEEP: --restore-backup needs a file, and --restore-backup-password-file needs --restore-backup -- exiting";
    return 1;
  }
  if( !m_arguments.restoreBackup.isEmpty() && m_nodeClass == NodeClass::Relay )
  {
    qCCritical( lcApp ) << qPrintable( m_executableName ) << ": a relay has no backup to restore -- exiting";
    return 1;
  }
  // Read now, before anything starts: a refused role file must never let the node go live first.
  if( !m_arguments.consolePasswordFile.isEmpty() )
  {
    QString error;
    m_consolePasswords = ConsolePasswordFile::fromFile( m_arguments.consolePasswordFile, &error );
    if( m_consolePasswords.isEmpty() )
    {
      qCCritical( lcApp ) << "BeeBEEP failed to read a usable" << qPrintable( error ) << "-- exiting";
      return 1;
    }
  }
  if( !m_arguments.consoleFileRoot.isNull() )
  {
    QString error;
    m_consoleFileRoot = ConsoleFileRoot::fromFolder( m_arguments.consoleFileRoot, &error );
    if( m_consoleFileRoot.isEmpty() )
    {
      qCCritical( lcApp ) << "BeeBEEP cannot use the" << qPrintable( error ) << "-- exiting";
      return 1;
    }
    if( const QString root_error = consoleFileRootError( m_consoleFileRoot, resolved_data_folder, m_arguments ); !root_error.isEmpty() )
    {
      qCCritical( lcApp ) << "BeeBEEP cannot use the" << qPrintable( root_error ) << "-- exiting";
      return 1;
    }
  }

  // Last run's actually-bound port, or the well-known default if none was ever saved.
  const quint16 listen_port = m_arguments.listenPort.value_or( ListenPortStore::loadPreferred( *mp_settings ) );

  QUuid identity_override;
  if( !m_arguments.identitySeed.isEmpty() )
    identity_override = LocalIdentity::deriveFromString( m_arguments.identitySeed );
  // Who this installation is to every peer, unreadable (hand-edited, damaged, a later build's form): never a new
  // identity over it. A headless start stops; the window shows the database's NewerBuild screen, the database left
  // closed and the value as it is. --identity-seed names another one for the run and leaves the value alone.
  if( identity_override.isNull() && LocalIdentityStore::storedUuidUnreadable( *mp_settings ) && !m_headless )
  {
    qCWarning( lcApp ) << "BeeBEEP: Identity/LocalUuid in" << qPrintable( LogText::ownPath( mp_settings->fileName() ) ) << "is not a uuid -- left as it is, the database not opened";
    m_dataRefused = DatabaseOpenFailure::NewerBuild;
  }
  else if( identity_override.isNull() && LocalIdentityStore::storedUuidUnreadable( *mp_settings ) )
  {
    qCCritical( lcApp ) << "BeeBEEP: Identity/LocalUuid in" << qPrintable( LogText::ownPath( mp_settings->fileName() ) ) << "is not a uuid -- exiting without touching it";
    std::cerr << m_executableName.toStdString() << ": Identity/LocalUuid in " << mp_settings->fileName().toStdString()
              << " is not a uuid -- exiting without touching it\n";
    return 1;
  }

  // A value NetworkAddress can't parse is skipped with a loud warning rather
  // than aborting an otherwise-valid launch.
  for( const QString& unparsable : m_arguments.unparsableBlockedAddresses )
    qCWarning( lcApp ) << qPrintable( m_executableName ) << ": --block-address value" << unparsable << "could not be parsed as host[:port] -- ignoring";

  // The beehosts.ini files (see BeeHostsFile): the administrator's beside
  // the rc, then the user's next to the settings unless the rc says to
  // ignore it. Their "!host" blocks merge into the same list
  // --block-address populates, all reaching NetworkManager::blockAddress()
  // before it listens or broadcasts; their other lines are the hosts to
  // contact directly. The administrator's lines alone are the list the
  // rc's [HostsFile] switches keep links and Announces to.
  QStringList hosts_policy_warnings;
  const HostsPolicy hosts_policy = RcPolicy::hostsPolicy( m_rcFilePath, &hosts_policy_warnings );
  for( const QString& warning : std::as_const( hosts_policy_warnings ) )
    qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
  if( hosts_policy.ignoreUserFile )
    qCDebug( lcApp ) << qPrintable( m_executableName ) << ": the rc ignores the user's beehosts.ini -- only" << LogText::ownPath( administratorHostsFilePath( m_rcFilePath ) ) << "applies";
  const QStringList hosts_file_paths = hostsFilePaths( m_rcFilePath, resolved_data_folder, hosts_policy.ignoreUserFile );
  QList<NetworkAddress> initial_blocked_addresses = m_arguments.blockedAddresses;
  initial_blocked_addresses += BeeHostsFile::parseBlockedAddresses( hosts_file_paths );

  // What can refuse the launch is read here, before Core's thread starts.
  QByteArray network_password_override;
  if( !m_arguments.networkPasswordFile.isEmpty() )
  {
    // Never on the command line itself: `ps` would show it.
    bool password_read_ok = false;
    const QString network_password = readPasswordFile( m_arguments.networkPasswordFile, &password_read_ok );
    if( !password_read_ok || network_password.isEmpty() )
    {
      qCCritical( lcApp ) << "BeeBEEP failed to read a usable network password from" << LogText::ownPath( m_arguments.networkPasswordFile ) << "-- exiting";
      return 1;
    }
    network_password_override = network_password.toUtf8();
  }
  if( !m_arguments.appVersion.isEmpty() && QVersionNumber::fromString( m_arguments.appVersion ).isNull() )
  {
    qCCritical( lcApp ) << "BeeBEEP: --app-version needs a version number such as 6.1.0, not" << m_arguments.appVersion << "-- exiting";
    return 1;
  }
  // The budgets of this thread's waits, before Core exists to say them: the
  // settings', --param's and the administrator's rc, read as Core will read
  // them; Core's own changes follow once it runs.
  m_diagnosticsConfig = earlyDiagnosticsConfig( *mp_settings, m_rcFilePath, m_arguments.parameters );

  // **Every object of the services built on Core's thread**, in one call
  // there: CoreServices and what it starts (Core, the publisher, the
  // network and the database behind them), the plugins' objects and the
  // console. Core's settings instance is moved there first; this thread
  // keeps the GUI's. What the build captures is copied, or this object,
  // which outlives the thread (the destructor stops it).
  struct Built
  {
    bool secretStoreStarted{ false };
    std::optional<int> restoreExitCode;                       /**< The restore's road ended this start: 0 to start again, 1 a headless refusal. */
    bool consoleStarted{ false };
    DiagnosticsConfig diagnosticsConfig;
    QList<PluginTranslationSource> pluginTranslations;        /**< What the loader would install, for this thread to install. */
    QList<PluginTranslationSource> loadedPluginTranslations;  /**< Of those, the loaded plugins'. */
  };
  auto built = std::make_shared<Built>();
  // plugins/ beside the executable (in a macOS bundle, bundleContentsFolder()'s), and where its libraries are there.
  const QString bundle_contents = bundleContentsFolder();
  const QString application_plugins = bundle_contents.isEmpty() ? QCoreApplication::applicationDirPath() + QStringLiteral( "/plugins" )
                                                                : bundle_contents + QStringLiteral( "/Resources/plugins" );
  const QString application_libraries = bundle_contents.isEmpty() ? QString() : bundle_contents + QStringLiteral( "/PlugIns" );
  const QString data_plugins = resolved_data_folder + QStringLiteral( "/plugins" );
  mp_coreThread = std::make_unique<CoreThread>();
  const bool built_in_time = mp_coreThread->start( [ =, this ]()
  {
    // **Deliberately the keyring's first use on Core's thread**: QtKeychain
    // queues every job through one object, born on the thread of the first,
    // whose event loop must then run each one.
    if( !startFileSecretStore( resolved_data_folder ) )
      return;
    // Before any service: a restore replaces what every one of them reads.
    if( !m_arguments.restoreBackup.isEmpty() )
    {
      if( !isDataFolderReadOnly() && !BackupCopies::sweep( resolved_data_folder ) )
        qCWarning( lcApp ) << "BeeBEEP: an earlier backup's copies are still in the data folder";
      built->restoreExitCode = restoreAtStart( resolved_data_folder );
      if( built->restoreExitCode.has_value() )
        return;
    }
    built->secretStoreStarted = true;
    Q_ASSERT( mp_secretStore ); // startFileSecretStore() said true: always a store
    mp_coreServices = std::make_unique<CoreServices>( *mp_settings, *mp_secretStore );
    mp_coreServices->setDefaultFolderIdentityKeeper( mp_identityKeeper.get() );
    mp_coreServices->setBuildEpochSecs( m_buildEpochSecs ); // before startServices(): ClockGuard's floors go in first
    mp_coreServices->setDefaultDisplayName( m_defaultDisplayName );
    mp_coreServices->setInterfaceLanguage( m_translationLoader.language() );
    mp_coreServices->consoleFolderSetting().setStart( m_consoleFileRoot, consoleSecretFiles( m_arguments ) );
    mp_coreServices->setInjectedSecretStoreIsFile( m_secretStoreIsFile );
    mp_coreServices->setInjectedDataRefused( m_dataRefused );
    mp_coreServices->setInjectedDataFolderReadOnly( m_masterUnreadable );
    // A crashed export's copies go before the databases open; a folder this run does not write keeps them.
    if( !isDataFolderReadOnly() && !BackupCopies::sweep( resolved_data_folder ) )
      qCWarning( lcApp ) << "BeeBEEP: an earlier backup's copies are still in the data folder -- the next start tries again";
    if( m_arguments.noDiscovery )
    {
      qCDebug( lcApp ) << "BeeBEEP: --no-discovery -- this instance announces nothing and listens for no announcements";
      mp_coreServices->setDiscoveryEnabled( false );
    }
    QList<HostToContact> administrator_hosts;
    QList<HostToContact> user_hosts;
    for( const QString& hosts_file_path : hosts_file_paths )
      ( hosts_file_path == administratorHostsFilePath( m_rcFilePath ) ? administrator_hosts : user_hosts ) = BeeHostsFile::parseHostsToContact( hosts_file_path );
    mp_coreServices->setHostsFileLines( user_hosts, administrator_hosts );
    {
      QStringList minimum_warnings;
      mp_coreServices->setMinimumPasswordProtection( RcPolicy::minimumPasswordProtection( m_rcFilePath, &minimum_warnings ) );
      for( const QString& warning : std::as_const( minimum_warnings ) )
        qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
    }
    mp_coreServices->setPolicyFilePaths( m_rcFilePath, hosts_file_paths );
    if( hosts_policy.acceptOnlyFromListed || hosts_policy.announceOnlyToListed || !hosts_policy.searchBeyondOwnNetwork )
    {
      const QString administrator_file_path = administratorHostsFilePath( m_rcFilePath );
      qCDebug( lcApp ) << qPrintable( m_executableName ) << ": the rc's [HostsFile] AcceptOnlyFromListed" << hosts_policy.acceptOnlyFromListed
                       << "AnnounceOnlyToListed" << hosts_policy.announceOnlyToListed << "-- the list is the" << administrator_hosts.size() << "line(s) of" << LogText::ownPath( administrator_file_path )
                       << "-- [Network] SearchBeyondOwnNetwork" << hosts_policy.searchBeyondOwnNetwork;
      mp_coreServices->setListedHostsPolicy( ListedHostsPolicy( hosts_policy, administrator_hosts ) );
    }
    if( !m_arguments.parameters.isEmpty() )
      mp_coreServices->setNamedParameters( m_arguments.parameters );
    if( !network_password_override.isEmpty() )
      mp_coreServices->setNetworkPasswordOverride( network_password_override );
    if( !m_arguments.appVersion.isEmpty() )
    {
      qCDebug( lcApp ) << "BeeBEEP: --app-version -- this run announces" << m_arguments.appVersion << "instead of" << QCoreApplication::applicationVersion();
      mp_coreServices->setAppVersionOverride( m_arguments.appVersion );
    }
    if( !m_arguments.firewallFacts.isEmpty() )
    {
      qCWarning( lcApp ) << "BeeBEEP: --firewall-facts -- every reading of the firewall answers with the facts of" << m_arguments.firewallFacts << "instead of this machine's";
      mp_coreServices->setFirewallFactsPreset( m_arguments.firewallFacts );
    }
    {
      QStringList bluetooth_warnings;
      const bool by_administrator = RcPolicy::turnsBluetoothOff( m_rcFilePath, &bluetooth_warnings );
      for( const QString& warning : std::as_const( bluetooth_warnings ) )
        qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
      mp_coreServices->setBluetoothTurnedOff( BluetoothTurnedOff::forThisStart( by_administrator, m_arguments.bluetooth, BluetoothTurnedOff::byPerson( *mp_settings ) ) );
    }
    if( m_identityDerivation )
      mp_coreServices->setIdentityDerivation( m_identityDerivation );

    // The circles: the administrator's `[Circles]`, each key locking on its
    // own; the relay product has none, from either file.
    mp_coreServices->setNodeClass( m_nodeClass );
    mp_coreServices->setReadableImageTypes( m_readableImageTypes );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    mp_coreServices->setLegacyVoiceConverter( mp_legacyVoiceConverter );
#endif
    if( m_nodeClass == NodeClass::Relay )
    {
      qCDebug( lcApp ) << qPrintable( m_executableName ) << ": a relay has no circles -- [Circles] is not read, and it is in sight of everyone";
      mp_coreServices->setCirclesPolicy( CirclesPolicy::none() );
    }
    else
    {
      QStringList circles_policy_warnings;
      mp_coreServices->setCirclesPolicy( RcPolicy::circlesPolicy( m_rcFilePath, &circles_policy_warnings ) );
      for( const QString& warning : std::as_const( circles_policy_warnings ) )
        qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
    }
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS ) // a phone's first start always asks
    {
      QStringList welcome_warnings;
      mp_coreServices->setWelcomeShown( RcPolicy::showsWelcome( m_rcFilePath, &welcome_warnings ) );
      for( const QString& warning : std::as_const( welcome_warnings ) )
        qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
    }
#endif
    mp_coreServices->startServices( listen_port, identity_override, m_arguments.displayName, initial_blocked_addresses, m_headless );
    m_firstRunConfirmedAlone = mp_coreServices->isFirstRunConfirmedAlone();
    if( grantsBluetoothAtStart( m_headless, m_nodeClass ) )
    {
      qCDebug( lcApp ) << qPrintable( m_executableName ) << ": headless on a desktop system -- Bluetooth is granted at start; always-on and the adapter decide";
      mp_coreServices->core()->setBluetoothPermissionGranted( true );
    }
    if( m_restorePending )
    {
      // The restore screen's password, on this thread: WrongPassword asks again; any other end starts BeeBEEP again.
      mp_coreServices->core()->setBackupRestorer( [ this ]( QString&& password, qint64* needed_bytes )
      {
        const BackupRestoreAtStart::Outcome outcome = mp_restoreRoad->tryPassword( std::move( password ) );
        if( needed_bytes != nullptr )
          *needed_bytes = mp_restoreRoad->neededBytes();
        return outcome == BackupRestoreAtStart::Outcome::AskPassword ? BackupRestoreResult::WrongPassword : mp_restoreRoad->result();
      } );
    }
    // **A headless node whose database does not open exits non-zero**: a
    // relay or a bot left running without its data and its network would
    // sit there mute, and its supervisor (systemd, a script) never learn it.
    // The keyring's two cases (the password not kept, not readable) stay up
    // as they did: they are said by the status reply and the log.
    if( m_headless )
    {
      QObject::connect( mp_coreServices->serviceHost(), &ServiceHost::databaseReady, mp_systemPowerWatcher.get(),
                        [ this ]( bool opened_successfully, DatabaseOpenFailure open_failure )
      {
        if( opened_successfully || open_failure == DatabaseOpenFailure::None )
          return;
        const char* const why = open_failure == DatabaseOpenFailure::WrongPassword ? "its password is not the one that protects it"
                                : open_failure == DatabaseOpenFailure::NewerBuild ? "a newer version of BeeBEEP wrote it"
                                : open_failure == DatabaseOpenFailure::KeyMissing
                                  ? "the secrets file does not open with this computer's key -- nothing was changed; --accept-new-keys sets it and the database aside and starts with new keys"
                                  : "it cannot be opened in this folder";
        qCWarning( lcApp ) << qPrintable( m_executableName ) << ": the database does not open:" << why << "-- exiting";
        std::cerr << m_executableName.toStdString() << ": the database does not open: " << why << " -- exiting\n";
        QCoreApplication::exit( 1 );
      } );
    }
    mp_coreServices->core()->setLastRunReport( m_lastRunReportFile, m_lastRunReportKind );
    mp_coreServices->core()->reportDataFolderPrivate( m_dataFolderPrivate );
    mp_coreServices->core()->reportMasterKeptWithData( m_masterKeptWithData );
    mp_coreServices->core()->reportMasterWithoutKeyring( m_masterWithoutKeyring );
    // The budgets of the main thread's waits follow Core's numbers: told to the power watcher, which lives there.
    built->diagnosticsConfig = mp_coreServices->core()->diagnosticsConfig();
    QObject::connect( mp_coreServices->core(), &Core::diagnosticsConfigChanged, mp_systemPowerWatcher.get(), [ this ]( const DiagnosticsConfig& diagnostics_config )
    {
      m_diagnosticsConfig = diagnostics_config;
    } );
    QObject::connect( mp_systemPowerWatcher.get(), &SystemPowerWatcher::systemResumed, mp_coreServices.get(), &CoreServices::onSystemResumed );
    QObject::connect( mp_systemPowerWatcher.get(), &SystemPowerWatcher::wakeObserved, mp_coreServices.get(), &CoreServices::onWakeObserved );
    // Every front end: the main thread is the window's, watched from a thread of the watchdog's own.
    mp_coreServices->startGuiStallWatchdog( *QCoreApplication::instance() );

    // The administrator's switch on plugins, from the rc file alone: read before
    // any plugin is registered or any library opened, and held by the host as the
    // last line.
    QStringList policy_warnings;
    const PluginPolicy plugin_policy = SmartGamesSwitch::withDomainRule( RcPolicy::pluginPolicy( m_rcFilePath, &policy_warnings ), SmartGamesSwitch::isComputer(),
                                                                         LocalIdentity::detectOsAccount().domainVerified );
    for( const QString& warning : std::as_const( policy_warnings ) )
      qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
    mp_coreServices->core()->pluginHost().setPolicy( plugin_policy );
    mp_coreServices->core()->pluginHost().setSettingsFiles( m_rcFilePath, mp_settings ? mp_settings->fileName() : QString() );

    // The check for a newer BeeBEEP, under the administrator's [Updates]: the
    // window's and --no-gui's, never the relay's, which has its own releases.
    // **Never while a restore waits**: the check is a request out of this machine, and the identity is about to change.
    if( m_nodeClass != NodeClass::Relay && !m_restorePending )
    {
      QStringList update_warnings;
      const UpdatePolicy update_policy = RcPolicy::updatePolicy( m_rcFilePath, &update_warnings );
      for( const QString& warning : std::as_const( update_warnings ) )
        qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
      mp_coreServices->core()->startUpdateChecks( update_policy );

      // The catalogue of Mini Apps, under the administrator's [Catalogue]: none without its Source; read when opened, never here.
      QStringList catalogue_warnings;
      const CataloguePolicy catalogue_policy = RcPolicy::cataloguePolicy( m_rcFilePath, &catalogue_warnings );
      for( const QString& warning : std::as_const( catalogue_warnings ) )
        qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
      mp_coreServices->core()->startCatalogue( catalogue_policy, resolved_data_folder + QStringLiteral( "/catalogue" ), m_arguments.catalogueSource );
    }

    if( m_arguments.testPlugin )
    {
  #if defined( QT_NO_DEBUG )
      qCWarning( lcApp ) << "BeeBEEP: --test-plugin is for Debug builds only -- ignored";
  #else
      if( m_testPluginAllowed )
      {
        // The in-process echo plugin the scenario harness drives; owned here, unregistered before Core goes (the destructor).
        mp_testPlugin = std::make_unique<EchoTestPlugin>();
        if( mp_coreServices->core()->pluginHost().registerPlugin( mp_testPlugin.get() ) )
          qCDebug( lcApp ) << "BeeBEEP: --test-plugin -- the echo test plugin is registered";
        else
        {
          qCWarning( lcApp ) << "BeeBEEP: --test-plugin -- the echo test plugin was refused (the rc policy?) -- not registered";
          mp_testPlugin.reset();
        }
      }
      else
        qCWarning( lcApp ) << "BeeBEEP: --test-plugin is not for this executable -- ignored";
  #endif
    }

    if( m_pluginLoadingAllowed && !m_restorePending ) // a plugin may reach the network: none while a restore waits
    {
      // The bridge an external plugin's app connects to: named per data folder, listening only from the first launch on.
      Core* core = mp_coreServices->core();
      mp_pluginBridgeServer = std::make_unique<PluginBridgeServer>( core->networkStats(), [ core ]() { return core->pluginHost().config(); } );
      mp_pluginBridgeServer->setLocalServerName( PluginBridgeServer::localServerNameFor( resolved_data_folder ) );
      mp_externalAppLauncher = std::make_unique<ProcessExternalAppLauncher>();
  #if defined( BEEBEEP_USE_MINI_APPS )
      // The mini-app pages' web server, beside the bridge whose command set
      // their WebSockets speak; a bundle's port is remembered in the user's
      // settings, so its page keeps one origin -- its localStorage --
      // across runs.
      mp_miniAppServer = std::make_unique<MiniAppServer>( core->networkStats(), *mp_pluginBridgeServer );
      QSettings* settings = mp_settings.get();
      mp_miniAppServer->appearance().setLocale( m_translationLoader.language() );
      mp_miniAppServer->appearance().setColorScheme( m_miniAppDark );
      // The system-browser route: its one-time launch files go in the user's private runtime folder, the data folder where Qt gives none.
      {
        const QString launch_folder = LocalSocketPath::runtimeFolder().isEmpty() ? resolved_data_folder : LocalSocketPath::runtimeFolder();
        mp_miniAppBrowserRoute = std::make_unique<MiniAppBrowserRoute>( launch_folder, core->pluginHost().config().miniAppLaunchFileSecs, m_miniAppBrowserOpener );
        mp_miniAppServer->setBrowserRoute( mp_miniAppBrowserRoute.get() );
      }
      mp_miniAppServer->setPortMemory(
        [ settings ]( const QString& bundle_id ) { return static_cast<quint16>( settings->value( QStringLiteral( "MiniApps/%1/Port" ).arg( bundle_id ), 0 ).toUInt() ); },
        [ settings ]( const QString& bundle_id, quint16 port ) { settings->setValue( QStringLiteral( "MiniApps/%1/Port" ).arg( bundle_id ), port ); } );
  #endif
  #if defined( BEEBEEP_USE_MINI_APPS )
      // **The Mini Apps a person turned off**, kept beside each one's port: registered turned off -- as if not installed -- from the
      // first scan, so nothing is announced and then taken back.
      {
        QSet<QString> turned_off;
        settings->beginGroup( QStringLiteral( "MiniApps" ) );
        for( const QString& bundle_id : settings->childGroups() )
        {
          if( !settings->value( bundle_id + QStringLiteral( "/Enabled" ), true ).toBool() )
            turned_off.insert( bundle_id );
        }
        settings->endGroup();
        core->pluginHost().setTurnedOffIds( turned_off );
        QObject::connect( &core->pluginHost(), &PluginHost::pluginTurnedOffChanged, &core->pluginHost(), [ settings ]( const QString& plugin_id, bool off )
        {
          const QString key = QStringLiteral( "MiniApps/%1/Enabled" ).arg( plugin_id );
          if( off )
            settings->setValue( key, false );
          else
            settings->remove( key ); // on is the default: nothing kept
        } );
      }
  #endif
      // **The games all together**, before the scan too: the person's choice, or off on a computer where nobody made one yet.
      {
        QSettings* kept = mp_settings.get();
        const QVariant chosen = kept->value( QLatin1String( c_gamesEnabledKey ) );
        core->pluginHost().setGamesTurnedOff( SmartGamesSwitch::startsTurnedOff( plugin_policy, SmartGamesSwitch::isComputer(),
                                                                                 chosen.isValid() ? std::optional<bool>( chosen.toBool() ) : std::nullopt ) );
        QObject::connect( &core->pluginHost(), &PluginHost::gamesTurnedOffChanged, &core->pluginHost(), [ kept ]( bool off )
        {
          kept->setValue( QLatin1String( c_gamesEnabledKey ), !off ); // kept both ways: the default is not the same everywhere
        } );
      }
      mp_pluginLoader = std::make_unique<PluginLoader>( core->pluginHost() );
      mp_pluginLoader->setPolicy( plugin_policy );
      mp_pluginLoader->setBridge( mp_pluginBridgeServer.get(), mp_externalAppLauncher.get() );
  #if defined( BEEBEEP_USE_MINI_APPS )
      mp_pluginLoader->setMiniAppServer( mp_miniAppServer.get() );
  #endif
      mp_pluginLoader->setLanguage( m_translationLoader.language() );
      mp_pluginLoader->setTranslationsByCaller( true ); // this thread is not the application's: see the translators' step below
  #if defined( BEEBEEP_USE_MINI_APPS )
      // Before the scan: the installer tidies what an interrupted install left, and puts back a game it had set aside -- which the scan
      // below then loads like any other.
      mp_miniAppInstaller = std::make_unique<MiniAppInstaller>( *mp_pluginLoader, core->pluginHost(), data_plugins, m_translationLoader.language() );
      mp_catalogueInstaller = std::make_unique<CatalogueInstaller>( core->catalogueReader(), *mp_miniAppInstaller, m_translationLoader.language() );
  #endif
      built->pluginTranslations = mp_pluginLoader->translationSources( application_plugins, data_plugins, application_libraries );
  #if defined( BEEBEEP_USE_MINI_APPS )
      // The console, whenever it is started (at launch, or switched on later in Settings), installs games through it.
      QObject::connect( mp_coreServices.get(), &CoreServices::consoleServerChanged, mp_coreServices.get(), [ this ]()
      {
        if( ConsoleServer* console = mp_coreServices->consoleServer() )
          console->setBundleInstaller( mp_miniAppInstaller.get(), mp_catalogueInstaller.get() );
      } );
  #endif
    }
  }, m_diagnosticsConfig.coreStartupBudgetMsecs, { mp_settings.get() } );
  if( !built_in_time )
  {
    // **Deliberately a warning, not an end**: the build may be waiting on
    // the person (a keyring's unlock prompt) or on a long job of its own (a
    // 5.x import, a migration on a slow disk); the window keeps its splash.
    qCWarning( lcApp ) << qPrintable( m_executableName ) << ": Core's services did not start within" << m_diagnosticsConfig.coreStartupBudgetMsecs
                       << "ms -- still waiting for them";
    waitPatientlyForCore( "Core's build, still under way" );
  }
  if( built->restoreExitCode.has_value() )
    return built->restoreExitCode;
  if( !built->secretStoreStarted )
    return 1;

  // **The plugins' translators on this thread, between Core's two steps**:
  // installTranslator() sends the application an event, which only this
  // thread may do, and a plugin's constructor may already call tr(), so
  // each is installed after the loader checked its library and before
  // the instance. This thread waits on Core's during both steps, so
  // nothing here can be asked of it from there.
  for( const PluginTranslationSource& source : std::as_const( built->pluginTranslations ) )
  {
    if( std::unique_ptr<QTranslator> translator = PluginLoader::installTranslation( m_translationLoader.language(), source ) )
      m_pluginTranslators.emplace_back( source, std::move( translator ) );
  }

  // The plugins themselves, the test ones after them, then the console.
  const bool loaded_in_time = mp_coreThread->runOn( [ =, this ]()
  {
    if( mp_pluginLoader )
    {
      // plugins/ beside the executable first (the package's), then the data folder's (the user's own downloads); the games the app
      // itself carries (the phones' form), signed with the app: a root of resources, empty or missing on most builds.
      const int loaded = mp_pluginLoader->loadAll( application_plugins, data_plugins, application_libraries, QStringLiteral( ":/miniapps" ) );
      qCDebug( lcApp ) << qPrintable( m_executableName ) << ":" << loaded << "plugin(s) loaded";
      built->loadedPluginTranslations = mp_pluginLoader->loadedTranslationSources();
      keepGamesOnWherePlayed( mp_coreServices->core()->pluginHost(), *mp_settings );
    }

  #if defined( BEEBEEP_USE_MINI_APPS ) && !defined( QT_NO_DEBUG )
    if( m_arguments.testPlugin && m_testPluginAllowed && mp_miniAppServer )
    {
  #if defined( BEEBEEP_TEST_BUNDLES_DIR )
      // The echo test bundle beside the in-process echo plugin: the scenario harness's page.
      mp_testMiniApp = EchoTestMiniApp::create( QStringLiteral( BEEBEEP_TEST_BUNDLES_DIR "/echo" ), *mp_pluginBridgeServer, *mp_miniAppServer );
      if( mp_testMiniApp && mp_coreServices->core()->pluginHost().registerPlugin( mp_testMiniApp.get() ) )
        qCDebug( lcApp ) << "BeeBEEP: --test-plugin -- the echo test bundle is registered";
      else
      {
        qCWarning( lcApp ) << "BeeBEEP: --test-plugin -- the echo test bundle was not found or refused -- not registered";
        mp_testMiniApp.reset();
      }
  #else
      // **Deliberately optional**: the bundles' folder is a path of the source tree, which only a build that
      // runs the scenario harness compiles in; any other Debug build registers the in-process echo plugin alone.
      qCDebug( lcApp ) << "BeeBEEP: --test-plugin -- this build has no echo test bundle folder, only the echo test plugin is registered";
  #endif
    }
  #endif

    built->consoleStarted = startConsoleServer();
  }, m_diagnosticsConfig.coreStartupBudgetMsecs, "the plugins and the console" );
  if( !loaded_in_time )
  {
    // As the build's: a slow disk or a library's first scan by the system's antivirus is no reason to end.
    qCWarning( lcApp ) << qPrintable( m_executableName ) << ": the plugins and the console did not start within" << m_diagnosticsConfig.coreStartupBudgetMsecs
                       << "ms -- still waiting for them";
    waitPatientlyForCore( "the plugins and the console, still under way" );
  }
  if( !built->consoleStarted )
    return 1;
  // A translator whose plugin was not loaded (refused at its instance, or shadowed by another form of its id) goes.
  std::erase_if( m_pluginTranslators, [ &built ]( const auto& entry ) { return !built->loadedPluginTranslations.contains( entry.first ); } );
  m_diagnosticsConfig = built->diagnosticsConfig;
  mp_systemPowerWatcher->setSuspendHold( [ this ]() { holdSleepForTheBye(); } );

  m_startOutcome = StartOutcome::Started;
  return std::nullopt;
}

QString CoreBootstrap::consoleArgumentsError( const CommandLineArguments& arguments, bool headless )
{
#if defined( QT_NO_DEBUG )
  // Kept and refused, never absent: a released BeeBEEP reads only what its administrator named.
  if( !arguments.catalogueSource.isEmpty() )
    return QStringLiteral( "--catalogue-source is a Debug build's only" );
#endif
  if( !arguments.consoleFlagsWithoutValue.isEmpty() )
    return QStringLiteral( "%1 needs its value after \"=\": %1=<value>" ).arg( arguments.consoleFlagsWithoutValue.first() );

  if( arguments.consoleName.isEmpty() )
  {
    if( !arguments.consolePasswordFile.isEmpty() )
      return QStringLiteral( "--console-password-file requires --console-name" );
    if( !arguments.consoleMaxScope.isNull() )
      return QStringLiteral( "--console-max-scope requires --console-name" );
    if( !arguments.consoleFileRoot.isNull() && headless )
      return QStringLiteral( "--console-file-root requires --console-name where there is no window to switch a console on" );
    if( arguments.consoleDebug )
      return QStringLiteral( "--console-debug requires --console-name" );
    return QString();
  }

  if( arguments.consoleDebug && !arguments.consolePasswordFile.isEmpty() )
    return QStringLiteral( "--console-debug excludes --console-password-file (debug needs no password)" );
  if( arguments.consoleDebug && !arguments.consoleMaxScope.isNull() )
    return QStringLiteral( "--console-debug excludes --console-max-scope (debug is never capped)" );
  if( arguments.consoleDebug && !arguments.consoleFileRoot.isNull() )
    return QStringLiteral( "--console-debug excludes --console-file-root (debug names any file)" );
  if( !arguments.consoleMaxScope.isNull() )
  {
    ConsoleScope cap = ConsoleScope::None;
    if( !ConsoleScopeWords::scopeFromWord( arguments.consoleMaxScope, &cap ) || cap == ConsoleScope::None || cap == ConsoleScope::Debug )
      return QStringLiteral( "--console-max-scope must be read, user or admin, not \"%1\"" ).arg( arguments.consoleMaxScope );
  }
  return QString();
}

QString CoreBootstrap::consoleFileRootError( const ConsoleFileRoot& file_root, const QString& data_folder, const CommandLineArguments& arguments )
{
  QString error;
  (void)ConsoleFileRootRules( data_folder, consoleSecretFiles( arguments ) ).refusalOf( file_root, &error );
  return error;
}

bool CoreBootstrap::startFileSecretStore( const QString& data_folder )
{
  if( m_dataRefused != DatabaseOpenFailure::None )
  {
    // Decided before any store (an Identity/LocalUuid that does not parse): neither the keyring nor beebeep.secrets is
    // read, made or written this run -- a store never loaded refuses every operation.
    mp_fileSecretStore = std::make_unique<EncryptedFileSecretStore>( data_folder + QStringLiteral( "/beebeep.secrets" ), QByteArray(), m_securityManager );
    mp_secretStore = mp_fileSecretStore.get();
    return true;
  }
  if( m_arguments.secretFile.isEmpty() )
    return startMasterSecretStore( data_folder );

  QString secret_error;
  const QByteArray master_secret = MasterSecretFile::read( m_arguments.secretFile, &secret_error );
  if( master_secret.isEmpty() )
  {
    qCCritical( lcApp ) << "--secret-file:" << qPrintable( secret_error ) << "-- exiting";
    return false;
  }

  // **The explicit option wins**: with --secret-file the OS keyring is never
  // touched. An admin who
  // passes it wants to know exactly where the keys are, not a heuristic.
  mp_fileSecretStore = std::make_unique<EncryptedFileSecretStore>( data_folder + QStringLiteral( "/beebeep.secrets" ), master_secret, m_securityManager );

  // Eagerly, before anything can read a secret: a store that exists but does
  // not decrypt must never look empty, or a fresh database password would be
  // minted over the existing database.
  switch( mp_fileSecretStore->load() )
  {
  case EncryptedFileSecretStore::LoadResult::Loaded:
    qCDebug( lcApp ) << "BeeBEEP: secrets come from beebeep.secrets, unlocked by" << qPrintable( LogText::ownPath( m_arguments.secretFile ) );
    mp_secretStore = mp_fileSecretStore.get();
    m_secretStoreIsFile = true;
    return true;
  case EncryptedFileSecretStore::LoadResult::Created:
    qCDebug( lcApp ) << "BeeBEEP: no beebeep.secrets yet -- creating one, unlocked by" << qPrintable( LogText::ownPath( m_arguments.secretFile ) );
    mp_secretStore = mp_fileSecretStore.get();
    m_secretStoreIsFile = true;
    return true;
  case EncryptedFileSecretStore::LoadResult::WrongSecret:
    qCCritical( lcApp ) << "BeeBEEP: beebeep.secrets does not decrypt with the master secret in" << qPrintable( LogText::ownPath( m_arguments.secretFile ) ) << "-- exiting without touching the database";
    return false;
  case EncryptedFileSecretStore::LoadResult::IoError:
    qCCritical( lcApp ) << "BeeBEEP: beebeep.secrets could not be read -- exiting without touching the database";
    return false;
  case EncryptedFileSecretStore::LoadResult::NewerBuild:
    // Told as the database's NewerBuild, by its screen or the headless exit: a store never loaded refuses every operation.
    mp_fileSecretStore = std::make_unique<EncryptedFileSecretStore>( data_folder + QStringLiteral( "/beebeep.secrets" ), QByteArray(), m_securityManager );
    mp_secretStore = mp_fileSecretStore.get();
    m_dataRefused = DatabaseOpenFailure::NewerBuild;
    return true;
  case EncryptedFileSecretStore::LoadResult::Damaged:
    // Told as the database's CannotOpen: never set aside, never the wrong secret -- the rest of it may be good.
    mp_fileSecretStore = std::make_unique<EncryptedFileSecretStore>( data_folder + QStringLiteral( "/beebeep.secrets" ), QByteArray(), m_securityManager );
    mp_secretStore = mp_fileSecretStore.get();
    m_dataRefused = DatabaseOpenFailure::CannotOpen;
    return true;
  }

  return false;
}

bool CoreBootstrap::startMasterSecretStore( const QString& data_folder )
{
  // A portable copy never asks the OS keyring: not even its store is made, so nothing can reach the account's entry.
  if( m_isPortable )
    mp_keyringSecretStore = std::make_unique<NoKeyringSecretStore>();
  else
  {
#if defined( Q_OS_APPLE )
    mp_keyringSecretStore = std::make_unique<AppleKeychainSecretStore>();
#else
    mp_keyringSecretStore = std::make_unique<QtKeychainSecretStore>();
#endif
  }
  mp_settingsSecretStore = std::make_unique<QSettingsSecretStore>( *mp_settings );
  mp_masterSecretStore = std::make_unique<MasterSecretStore>( *mp_keyringSecretStore, *mp_settingsSecretStore, m_securityManager );
  const bool default_folder = QDir( data_folder ).canonicalPath() == QDir( SettingsFilePath::defaultFolder() ).canonicalPath();
  const MasterSecretStore::Folder folder = m_isPortable ? MasterSecretStore::Folder::Portable
                                                        : ( default_folder ? MasterSecretStore::Folder::Default : MasterSecretStore::Folder::Chosen );
  if( !mp_masterSecretStore->open( data_folder, folder, m_arguments.acceptNewKeys ) )
    return false;
  mp_identityKeeper = mp_masterSecretStore->takeIdentityKeeper();
  mp_secretStore = mp_masterSecretStore->store();
  if( m_dataRefused == DatabaseOpenFailure::None && mp_masterSecretStore->secretsNewer() )
    m_dataRefused = DatabaseOpenFailure::NewerBuild;
  else if( m_dataRefused == DatabaseOpenFailure::None && mp_masterSecretStore->secretsDamaged() )
    m_dataRefused = DatabaseOpenFailure::CannotOpen;
  else if( m_dataRefused == DatabaseOpenFailure::None && mp_masterSecretStore->keyMissing() )
    m_dataRefused = DatabaseOpenFailure::KeyMissing; // the person answers on its screen; headless: --accept-new-keys
  m_masterUnreadable = mp_masterSecretStore->masterUnreadable();
  m_secretStoreIsFile = mp_masterSecretStore->isFile();
  m_masterKeptWithData = m_isPortable && mp_masterSecretStore->isMasterInSettingsFile();
  m_masterWithoutKeyring = !m_isPortable && mp_masterSecretStore->isMasterInSettingsFile();
  return true;
}

std::optional<int> CoreBootstrap::restoreAtStart( const QString& data_folder )
{
  const QString file = m_arguments.restoreBackup;
  qCInfo( lcApp ) << "BeeBEEP: --restore-backup" << LogText::ownPath( file );
  // A folder this run does not write, or a store that is not a loaded beebeep.secrets, is never restored into.
  auto* const store = dynamic_cast<EncryptedFileSecretStore*>( mp_secretStore );
  if( isDataFolderReadOnly() || store == nullptr || !store->isLoaded() )
  {
    qCWarning( lcApp ) << "BeeBEEP: the data folder cannot take a restore this run -- nothing restored";
    m_restoreResult = BackupRestoreResult::FailedNothingMoved;
  }
  else
  {
    std::optional<QString> password;
    if( !m_arguments.restoreBackupPasswordFile.isEmpty() )
    {
      QString read;
      if( !PasswordFile::read( m_arguments.restoreBackupPasswordFile, &read ) )
      {
        qCCritical( lcApp ) << "BeeBEEP failed to read the backup's password from" << LogText::ownPath( m_arguments.restoreBackupPasswordFile ) << "-- exiting";
        return 1;
      }
      password = std::move( read );
    }
    mp_restoreRoad = std::make_unique<BackupRestoreAtStart>( data_folder, file, *mp_settings, *store );
    BackupRestoreAtStart& road = *mp_restoreRoad;
    switch( road.begin( std::move( password ) ) )
    {
    case BackupRestoreAtStart::Outcome::Relaunch:
      // Made, or failed and put back (the marker tells the next start): either way the data is read afresh.
      m_relaunchArguments = CommandLineOptions::withoutOneStartAnswers( QCoreApplication::arguments() );
      m_relaunchArguments->first() = QCoreApplication::applicationFilePath();
      m_startOutcome = StartOutcome::Restored;
      qCInfo( lcApp ) << "BeeBEEP: the restore ended (" << int( road.result() ) << ") -- starting again";
      return 0;
    case BackupRestoreAtStart::Outcome::Continue:
      m_restoreResult = road.result();
      m_restoreNeededBytes = road.neededBytes();
      break;
    case BackupRestoreAtStart::Outcome::AskPassword:
      if( m_headless )
      {
        qCCritical( lcApp ) << "BeeBEEP: the backup has a password -- --no-gui needs --restore-backup-password-file; nothing restored, exiting";
        std::cerr << m_executableName.toStdString() << ": the backup has a password: --restore-backup-password-file is needed -- exiting\n";
        return 1;
      }
      // The window asks for the password: the database stays closed, so no network starts, and the services get a
      // store that refuses every secret -- nothing minted, nothing written, no keyring entry kept before the restore.
      qCInfo( lcApp ) << "BeeBEEP: the backup has a password -- the window asks for it; nothing of the data folder is opened meanwhile";
      m_restorePending = true;
      m_dataRefused = DatabaseOpenFailure::RestorePending;
      mp_refusingSecretStore = std::make_unique<EncryptedFileSecretStore>( data_folder + QStringLiteral( "/beebeep.secrets" ), QByteArray(), m_securityManager );
      mp_secretStore = mp_refusingSecretStore.get();
      m_secretStoreIsFile = false; // a store that refuses is no file that failed to save
      return std::nullopt;
    }
    mp_restoreRoad.reset();
  }
  if( m_headless )
  {
    qCCritical( lcApp ) << "BeeBEEP: the backup was not restored (" << int( m_restoreResult ) << ") -- exiting";
    std::cerr << m_executableName.toStdString() << ": the backup was not restored -- see the log; nothing in the data folder was changed\n";
    return 1;
  }
  qCWarning( lcApp ) << "BeeBEEP: the backup was not restored (" << int( m_restoreResult ) << ") -- the start goes on with the data as it was";
  return std::nullopt;
}

bool CoreBootstrap::startConsoleServer()
{
  if( m_arguments.consoleName.isEmpty() )
    return true;

  ConsoleServerConfig console_config;
  console_config.debug = m_arguments.consoleDebug;
  if( !m_arguments.consoleMaxScope.isNull() )
    (void)ConsoleScopeWords::scopeFromWord( m_arguments.consoleMaxScope, &console_config.maxScope ); // validated at start
  console_config.passwords = m_consolePasswords; // read and checked at start, before anything went live
  console_config.fileRoot = m_consoleFileRoot;   // the same
  if( console_config.debug )
    qCWarning( lcApp ) << "BeeBEEP console started with --console-debug: every connection holds debug, with no password -- for the scenarios and development only";

  QString console_error;
  if( !mp_coreServices->startConsoleServer( m_arguments.consoleName, console_config, &console_error ) )
  {
    qCCritical( lcApp ) << qPrintable( QStringLiteral( "%1: %2" ).arg( m_executableName, console_error ) ) << "-- exiting";
    return false;
  }

  // ConsoleServer has no QCoreApplication dependency: this connect() is the
  // only place that ties its "quit" command to a real clean shutdown.
  ConsoleServer* console_server = mp_coreServices->consoleServer();
  QObject::connect( console_server, &ConsoleServer::quitRequested, QCoreApplication::instance(), &QCoreApplication::quit );
#if defined( BEEBEEP_USE_MINI_APPS )
  console_server->setBundleInstaller( mp_miniAppInstaller.get(), mp_catalogueInstaller.get() );
#endif

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  CoreServices* core_services = mp_coreServices.get();
  console_server->setLegacyInstallationImporter( [ core_services ]( const QString& folder )
  {
    ServiceHost* service_host = core_services->serviceHost();
    if( !service_host )
    {
      LegacyImportReport report;
      report.error = QStringLiteral( "not started" );
      return report;
    }

    // **Deliberately waits for the database, never refuses for it**: a
    // program asking at once after the start would otherwise have to try
    // again. Once beebeep.db is open and its data in Core
    // (Core::savedDataLoaded()) the import runs; a database that does not
    // open ends the wait, and importLegacyInstallation() then says why.
    if( service_host->isActive() && !service_host->isSavedDataLoaded() )
    {
      QEventLoop loop;
      QObject::connect( core_services->core(), &Core::savedDataLoaded, &loop, &QEventLoop::quit );
      QObject::connect( service_host, &ServiceHost::databaseReady, &loop, [ &loop ]( bool opened_successfully, DatabaseOpenFailure )
      {
        if( !opened_successfully )
          loop.quit();
      } );
      QTimer::singleShot( c_legacyImportDatabaseWaitMsecs, &loop, &QEventLoop::quit );
      qCDebug( lcApp ) << "CoreBootstrap: the 5.x import waits for beebeep.db to open and load";
      loop.exec();
    }
    return service_host->importLegacyInstallation( folder );
  } );
#endif

  return true;
}

void CoreBootstrap::onSessionEnding()
{
  QElapsedTimer elapsed_timer;
  elapsed_timer.start();

  // Core's settings are synced by the stop itself, on Core's side; a late
  // run (the budget spent) still closes the database, the process on its way out.
  bool stopped = true;
  if( CoreServices* p_services = mp_coreServices.get() )
    stopped = CoreThreadWait::runWithin( *p_services, [ p_services ]() { p_services->stopForSessionEnd(); }, m_diagnosticsConfig.sessionEndBudgetMsecs,
                                         "the stop for the session end" );
  mp_guiSettings->sync();

  if( stopped )
    qCDebug( lcApp ) << "BeeBEEP stopped for the session end in" << elapsed_timer.elapsed() << "ms -- quitting";
  else
    qCWarning( lcApp ) << "BeeBEEP answers the session end without its stop -- Windows may end the process before the database is closed";

  // Windows may end the process at any moment from here, the destructor unseen: the marker is settled now.
  if( mp_runMarker )
  {
    if( stopped )
      mp_runMarker->end();
    else
      mp_runMarker->noteTeardownOverran();
  }

  QCoreApplication::quit();
}

bool CoreBootstrap::loadNetworkInformation()
{
#if defined( Q_OS_ANDROID )
  return true;
#else
  if( QNetworkInformation::instance() || QNetworkInformation::loadDefaultBackend() )
    return true;
  qCWarning( lcApp ) << "BeeBEEP: no QNetworkInformation backend on this platform -- network availability will not be detected";
  return false;
#endif
}

void CoreBootstrap::holdSleepForTheBye()
{
  CoreServices* p_services = mp_coreServices.get();
  if( !p_services )
    return;
  const int budget_msecs = m_diagnosticsConfig.suspendByeBudgetMsecs;
  if( budget_msecs <= 0 )
  {
    postToCore( [ p_services ]() { p_services->onSystemSuspending(); } ); // nothing held: the Bye races the sleep
    return;
  }
  QElapsedTimer elapsed_timer;
  elapsed_timer.start();
  // A late run (the budget spent) still takes Core offline: harmless, the system is going to sleep anyway.
  const bool bye_written = CoreThreadWait::runUntilDoneWithin( *p_services, [ p_services ]( const std::function<void()>& done ) { p_services->onSystemSuspending( done ); },
                                                               budget_msecs, "the Bye before sleep" );
  if( bye_written )
    qCDebug( lcApp ) << "BeeBEEP said Bye in" << elapsed_timer.elapsed() << "ms -- the system may sleep";
}

void CoreBootstrap::setCommitHash( const QString& commit_hash )
{
  m_commitHash = commit_hash;
}

void CoreBootstrap::setStartNote( const QString& note )
{
  m_startNote = note;
}

QString CoreBootstrap::dataFolder() const
{
  return QFileInfo( mp_settings->fileName() ).absolutePath();
}

void CoreBootstrap::noteLastRun( const QString& data_folder )
{
  // A memory snapshot is the keys in a plain file: at each start, whatever is past its week goes, paired or not.
  const QDateTime swept_at = QDateTime::currentDateTime();
  (void)CrashSnapshot::sweep( CrashSnapshot::folder(), swept_at );
  (void)CrashReportStore::sweepSnapshotZips( data_folder, swept_at );

  if( !RunMarker::isSupported() )
    return;

  mp_runMarker = std::make_unique<RunMarker>( data_folder );
  if( const std::optional<RunMarkerFacts> left = mp_runMarker->leftover() )
  {
    const QDateTime now = QDateTime::currentDateTime();
    m_lastRunReportFile = CrashReportStore::write( data_folder, *left, now, CrashPlatformFacts::since( left->startedAt ) );
    m_lastRunReportKind = QLatin1String( left->teardownOverran ? CrashReportStore::c_kindTeardownOverran : CrashReportStore::c_kindDidNotEnd );
    qCWarning( lcApp ) << qPrintable( m_executableName ) << ":" << ( left->teardownOverran ? "the last run was asked to quit and passed its teardown's budget" : "the last run did not end" )
                       << "-- started" << qPrintable( left->startedAt.toString( Qt::ISODate ) ) << "version" << qPrintable( left->version ) << "-- report" << qPrintable( LogText::ownPath( m_lastRunReportFile ) );
  }
  mp_runMarker->begin( QCoreApplication::applicationVersion(), m_commitHash, QDateTime::currentDateTime() );
}

QString CoreBootstrap::crashNoticeReportFile() const
{
  if( m_headless || !CrashReportStore::asksNotice( m_lastRunReportKind ) )
    return QString();
  QStringList warnings;
  const bool allowed = RcPolicy::crashNoticeAllowed( m_rcFilePath, &warnings );
  for( const QString& warning : std::as_const( warnings ) )
    qCWarning( lcApp ) << qPrintable( QStringLiteral( "%1: %2: %3" ).arg( m_executableName, LogText::ownPath( m_rcFilePath ), warning ) );
  if( !allowed )
    return QString();
  qCInfo( lcApp ) << qPrintable( m_executableName ) << ": the crash notice shows for" << qPrintable( LogText::ownPath( m_lastRunReportFile ) );
  return m_lastRunReportFile;
}

int CoreBootstrap::exec()
{
  if( mp_shutdownSignalHandler && mp_shutdownSignalHandler->signalReceived() )
  {
    qCDebug( lcApp ) << "BeeBEEP was asked to quit during startup -- quitting as soon as the event loop starts";
    noteQuitAskedBySystem();
    QMetaObject::invokeMethod( QCoreApplication::instance(), []() { QCoreApplication::quit(); }, Qt::QueuedConnection );
  }

  return QCoreApplication::exec();
}
