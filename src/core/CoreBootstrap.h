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

#ifndef MM_COREBOOTSTRAP_H
#define MM_COREBOOTSTRAP_H

#include "BackupRestoreResult.h"
#include "CommandLineArguments.h"
#include "ConsoleFileRoot.h"
#include "ConsolePasswordFile.h"
#include "CoreServices.h"
#include "CoreThread.h"
#include "DataFolderMove.h"
#include "DiagnosticsConfig.h"
#include "DefaultFolderIdentityKeeper.h"
#include "EncryptedFileSecretStore.h"
#include "MasterSecretStore.h"
#include "NodeClass.h"
#include "PluginTranslationSource.h"
#include "RunMarker.h"
#include "SecurityManager.h"
#include "ShutdownSignalHandler.h"
#if defined( Q_OS_MACOS )
#include "QuitAppleEventHandler.h"
#endif
#include "SingleInstanceGuard.h"
#include "SystemEventWindow.h"
#include "SystemPowerWatcher.h"
#include "TranslationLoader.h"

#include <QSettings>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUuid>

#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class BackupRestoreAtStart;
class EchoTestPlugin;
class ExternalAppLauncherInterface;
class LegacyVoiceConverterInterface;
class MiniAppBrowserRoute;
class CatalogueInstaller;
class MiniAppInstaller;
class MiniAppPlugin;
class MiniAppServer;
class PluginBridgeServer;
class PluginLoader;
class QTranslator;

/**
 * @class CoreBootstrap
 * @brief The process startup every BeeBEEP executable shares: command line, data folder, settings, translations, single instance, signals, logging, CoreServices and the console.
 *
 * **Deliberately two phases, because the application object sits between
 * them and each executable constructs its own** (`QApplication` for the GUI,
 * `QCoreApplication` for a headless node): the static functions run on raw
 * argv before it exists (a help request must not load a QPA plugin; the data
 * folder decides where settings are opened); the object is built right after
 * it and start() does the rest. What stays in each `main()` is only what
 * differs: the application class, the window icon, QML.
 */
class CoreBootstrap
{
public:
  /**
   * @brief Handles the flags that print something and exit before anything starts: `--help`/`-h`, `--version`; then refuses a single-valued flag given twice (CommandLineOptions::repeatedFlags()), exit 1.
   * @param argc Raw argument count.
   * @param argv Raw argument vector.
   * @param executable_name Shown in the usage and version lines, e.g. "beebeep".
   * @param application_version The release, e.g. BEEBEEP_VERSION_STRING.
   * @param commit_hash The build's CommitStamp::of() (`core` never includes Version.h).
   * @return The exit code to return from main() right away, or nullopt to carry on.
   */
  [[nodiscard]] static std::optional<int> handleImmediateOptions( int argc, char* argv[], const QString& executable_name, const QString& application_version,
                                                                  const QString& commit_hash );

  /**
   * @brief Which rc file this run reads: the system's (RcPolicy::defaultRcFilePath()), or `--rc-file`'s in a development build; empty, with *error set, when the flag is refused.
   *
   * **The one answer every reader of the rc asks** (the data folder before
   * the application object exists, the plugin policy at start), so that a
   * third reader cannot forget the flag. In a development build the given
   * file replaces the system's even where one exists: a machine with a
   * policy of its own must still run the scenarios, which give each
   * instance its own rc (`AllowExternal=true` for the plugin bridge's).
   *
   * **Deliberately refused in a release build, never ignored**: an rc brought
   * from the command line (a shortcut, a wrapper, a `.desktop` file in the
   * user's folder) would be the administrator's policy replaced by whoever
   * writes a command line -- `AllowUnsigned` loads a library into the
   * process that holds the database and the keys. And a flag ignored with a
   * warning would let a scenario run silently under the wrong policy, or an
   * administrator believe his policy applied.
   * @param rc_file_argument `--rc-file`'s value as written: a null QString when not given, an empty one when given with no path.
   * @param development_build True in a Debug build; a parameter so that the release build's refusal is tested in a Debug suite.
   * @param error Cleared on success; the reason otherwise, naming the flag. Must not be null.
   * @return The rc file to read (which may not exist: "no policy"), or an empty QString when refused.
   */
  [[nodiscard]] static QString rcFilePath( const QString& rc_file_argument, bool development_build, QString* error );

  /**
   * @brief The health checks' numbers before Core exists: beebeep6.ini's, then --param's and the administrator's rc as Core applies them (RcParameterLayer).
   *
   * The main thread's waits (Core's start, its stop) use them from the
   * first moment: an administrator's budget holds from the start too.
   * @param settings The user's settings.
   * @param rc_file_path The rc this run reads (rcFilePath()).
   * @param parameters Each --param as written.
   */
  [[nodiscard]] static DiagnosticsConfig earlyDiagnosticsConfig( const QSettings& settings, const QString& rc_file_path, const QStringList& parameters );

  /**
   * @brief The administrator's beehosts.ini: the one in the folder of rc_file_path, whether or not the rc itself exists.
   *
   * **Beside the rc, for the same reason as the rc**: a folder an
   * ordinary user cannot write for others (`/etc/beebeep`, the
   * executable's), so
   * its list can be the one `[HostsFile] AcceptOnlyFromListed` and
   * `AnnounceOnlyToListed` speak of. A development build's `--rc-file`
   * moves both.
   * @param rc_file_path The rc this run reads (rcFilePath()).
   * @return The file's path, which may not exist; empty when rc_file_path is (no administrator's folder on this system).
   */
  [[nodiscard]] static QString administratorHostsFilePath( const QString& rc_file_path );

  /**
   * @brief The beehosts.ini files this run reads, in order: the administrator's, then the user's in data_folder unless ignore_user_file.
   *
   * The same file named twice (an rc placed in the data folder by
   * `--rc-file`) is read once, as the administrator's.
   * @param rc_file_path The rc this run reads (rcFilePath()).
   * @param data_folder The data folder in force.
   * @param ignore_user_file `[HostsFile] IgnoreUserFile` (RcPolicy::hostsPolicy()).
   */
  [[nodiscard]] static QStringList hostsFilePaths( const QString& rc_file_path, const QString& data_folder, bool ignore_user_file );

  /**
   * @brief The folder the menu's "Open resource folder" shows: the administrator's, where beebeep.rc and its beehosts.ini go, when it exists; the installation's otherwise.
   *
   * **The administrator's first**: it is the folder that the person told
   * "put this file there" needs, and the rc is never read from beside the
   * executable (a portable copy's folder is any user's to write). **The
   * installation's while there is none** -- no policy on this system, the
   * usual case -- rather than an entry that opens nothing; on macOS the
   * folder that holds the bundle, never the bundle's inside.
   * @param rc_file_path The rc this run reads (rcFilePath()); may be empty.
   * @param application_dir_path QCoreApplication::applicationDirPath().
   */
  [[nodiscard]] static QString resourceFolderPath( const QString& rc_file_path, const QString& application_dir_path );

  /**
   * @brief Why --form-factor cannot be taken, or an empty QString when it can (or was not given).
   *
   * **A development build's, like --rc-file**: it exists to take the
   * screenshots of a phone on a computer; an installation lays out as the
   * device it runs on (FormFactor). Refused, never ignored, in a release
   * build: a screenshot run must not silently show a computer's layout.
   * Refused too where there is no window to lay out (the relay, `--no-gui`),
   * and a bare flag even beside a valued one.
   * @param arguments The parsed flags: formFactor and formFactorWithoutValue.
   * @param development_build True in a Debug build; a parameter so that the release build's refusal is tested in a Debug suite.
   * @param headless True for a start with no window: the relay's, `--no-gui`.
   */
  [[nodiscard]] static QString formFactorError( const CommandLineArguments& arguments, bool development_build, bool headless );

  /**
   * @brief Whether this start grants Core the Bluetooth permission itself, as AppController does once the person allows it.
   *
   * **Headless on a desktop system**: Linux, Windows and macOS ask the
   * person nothing at run time through BeeBEEP (macOS's own first-use
   * question comes from the system), so a node with no window would
   * otherwise never go on the air between searches. `[Bluetooth]`
   * always-on and the adapter's state still decide. **Never the relay**:
   * beebeep-relay stays off Bluetooth. A phone has no headless start.
   * @param headless True for a start with no window: the relay's, `--no-gui`.
   * @param node_class The executable's node class: NodeClass::Relay for beebeep-relay.
   */
  [[nodiscard]] static bool grantsBluetoothAtStart( bool headless, NodeClass node_class ) noexcept;

  /**
   * @brief Why `--hide-menu-bar` cannot be used for this start; empty when it can, or was not given.
   *
   * Development builds only, as `--form-factor`: it exists for the
   * screenshots of the guides and the site, a phone's above all, which a
   * computer takes with no menu bar a phone never has; an installation
   * keeps its menu bar. Refused with no window to hide it from.
   * @param arguments The parsed flags: hideMenuBar.
   * @param development_build True in a Debug build; a parameter so that the release build's refusal is tested in a Debug suite.
   * @param headless True for a start with no window: the relay's, `--no-gui`.
   */
  [[nodiscard]] static QString hideMenuBarError( const CommandLineArguments& arguments, bool development_build, bool headless );

  /**
   * @brief Why --synthetic-microphone cannot be honoured, or an empty QString when it can (or was not given).
   *
   * Development builds only, as `--hide-menu-bar`: a test's window lists a
   * synthetic microphone and records a voice note from it with no sound
   * card; an installation lists and records from the person's microphone. Refused with no window: a headless start records
   * nothing.
   * @param arguments The parsed flags: syntheticMicrophone.
   * @param development_build True in a Debug build; a parameter so that the release build's refusal is tested in a Debug suite.
   * @param headless True for a start with no window: the relay's, `--no-gui`.
   */
  [[nodiscard]] static QString syntheticMicrophoneError( const CommandLineArguments& arguments, bool development_build, bool headless );

  /**
   * @brief Why --no-microphone cannot be honoured, or an empty QString when it can (or was not given).
   *
   * Development builds only, as `--synthetic-microphone`: a screenshot's
   * window shows what a computer with no microphone shows; an installation
   * lists the person's microphones. Refused with no window (the devices are
   * the window's to list) and beside `--synthetic-microphone`: one flag says
   * there is no microphone, the other records from one.
   * @param arguments The parsed flags: noMicrophone, syntheticMicrophone.
   * @param development_build True in a Debug build; a parameter so that the release build's refusal is tested in a Debug suite.
   * @param headless True for a start with no window: the relay's, `--no-gui`.
   */
  [[nodiscard]] static QString noMicrophoneError( const CommandLineArguments& arguments, bool development_build, bool headless );

  /**
   * @brief Why `--firewall-facts` cannot be used for this start; empty when it can, or was not given.
   *
   * Development builds only, for the same reason as `--form-factor`: an
   * installation must never report a firewall it did not read. Allowed
   * headless too (the console's `status` shows the verdict). A bare flag,
   * or a word that names no case, is refused.
   * @param arguments The parsed flags: firewallFacts and firewallFactsWithoutValue.
   * @param development_build True in a Debug build; a parameter so that the release build's refusal is tested in a Debug suite.
   */
  [[nodiscard]] static QString firewallFactsError( const CommandLineArguments& arguments, bool development_build );

  /**
   * @brief Why `--bluetooth` cannot be used for this start; empty when it can, or was not given.
   *
   * Development builds only: where Bluetooth is turned off it does not work
   * well enough for a person, and an installation must not offer it. Allowed
   * headless too. A bare flag, or a word that is neither on nor off, is refused.
   * @param arguments The parsed flags: bluetooth and bluetoothWithoutValue.
   * @param development_build True in a Debug build; a parameter so that the release build's refusal is tested in a Debug suite.
   */
  [[nodiscard]] static QString bluetoothError( const CommandLineArguments& arguments, bool development_build );

  /**
   * @brief Resolves and creates the data folder: a `beebeep.rc` policy wins, then `--data-folder` (with "{account}" expanded).
   *
   * **Hard-fails loudly instead of falling back to the platform default**:
   * silently sharing the default location between instances the caller
   * believes are isolated would be actively misleading. The error goes to
   * stderr, since logging isn't installed yet.
   * @param argc Raw argument count.
   * @param argv Raw argument vector.
   * @param executable_name Prefixes the stderr messages.
   * @return The data folder (empty when neither source gave one), or nullopt after printing an error.
   */
  [[nodiscard]] static std::optional<QString> resolveDataFolder( int argc, char* argv[], const QString& executable_name );

  /**
   * @brief Loads QNetworkInformation's default backend, on the calling thread, which must be the application object's; start() calls it.
   *
   * **Here, not in NetworkMonitor**: Qt wants the backend loaded on the
   * application's thread (its backends are destroyed there), and Core --
   * whose NetworkMonitor reads it -- may live on another; the monitor then
   * only connects to its signal. A test runner's main() calls it too, in
   * place of start(). Android follows its default network without it (a
   * no-op there).
   * @return True if a backend is loaded (Android: always).
   */
  static bool loadNetworkInformation();

  /**
   * @brief What is wrong with the console's flags taken together; an empty string when nothing is.
   *
   * `--console-password-file`, `--console-max-scope` and `--console-debug`
   * each need `--console-name`; `--console-file-root` alone holds for the
   * console switched on in Settings, so it needs `--console-name` only
   * where there is no window to switch one on; `--console-debug` excludes
   * the other three (the file root would be ignored: every connection
   * holds `debug`); `--console-max-scope` is `read`, `user` or `admin`.
   * The file root's folder is checked when it is read, at start.
   * **A contradiction is never resolved in silence**: the caller exits 1
   * with this text. Pure, so every combination is tested without a start.
   * @param arguments The parsed flags: consoleName, consolePasswordFile, consoleMaxScope, consoleFileRoot, consoleDebug and consoleFlagsWithoutValue; in a Release build catalogueSource too.
   * @param headless True for a start with no window: the relay's, `--no-gui`.
   */
  [[nodiscard]] static QString consoleArgumentsError( const CommandLineArguments& arguments, bool headless = false );

  /**
   * @brief What makes file_root unsafe for this node; an empty string when nothing does.
   *
   * A root that is the data folder or an ancestor of it (`/`, and `$HOME` on
   * a default installation) would let a `user` connection send a peer the
   * database and the keys; one containing the console's role file, the
   * master secret file or the network password file, what they guard. **A
   * root inside the data folder is accepted**: a subfolder holds neither.
   * Canonical paths throughout, with ConsoleFileRoot's prefix and case
   * rules. The caller exits 1 with this text.
   */
  [[nodiscard]] static QString consoleFileRootError( const ConsoleFileRoot& file_root, const QString& data_folder, const CommandLineArguments& arguments );

  /**
   * @brief Sets the application identity, opens the settings file and installs the translation `[Language]` asks for (the system's by default).
   *
   * A `QCoreApplication` (or subclass) must already exist.
   * @param application_name QCoreApplication::applicationName(), which also names the platform default data folder.
   * @param application_version QCoreApplication::applicationVersion().
   * @param data_folder The result of resolveDataFolder().
   * @param headless True for a front end with no first-run screen and no window to raise: services start
   * immediately, and a duplicate launch is an error instead of a request to raise the running window.
   * @param build_epoch_secs BEEBEEP_BUILD_EPOCH_SECS -- HEAD's commit date in whole seconds, the one
   * floor ClockGuard can be certain of. Passed in from main() for the
   * same reason application_version is: `core` never includes
   * Version.h. 0 means this build has no certain floor.
   */
  CoreBootstrap( const QString& application_name, const QString& application_version, const QString& data_folder, bool headless,
                 qint64 build_epoch_secs = 0 );

  ~CoreBootstrap();

  CoreBootstrap( const CoreBootstrap& ) = delete;
  CoreBootstrap& operator=( const CoreBootstrap& ) = delete;
  CoreBootstrap( CoreBootstrap&& ) = delete;
  CoreBootstrap& operator=( CoreBootstrap&& ) = delete;

  /** @brief How start() ended: what main() does with what the start wrote to standard error depends on it (showsStartOutput()). */
  enum class StartOutcome
  {
    Refused,            ///< The start could not go on (a damaged file, a bad option): what it said is the reason.
    Started,            ///< Everything is running.
    AlreadyRunningHere, ///< Another instance on this computer owns the data folder; asked to raise its window, this one exits 0.
    HeldElsewhere,      ///< Another computer's lock holds the data folder; main() explains it in a window of its own.
    Restored            ///< A restore asked at this start ended: BeeBEEP starts again on the data as it is now (relaunchArguments()).
  };

  /**
   * @brief Claims the data folder, installs signal handling and logging, then starts CoreServices and the optional console.
   * @return The exit code to return from main() right away (another instance owns the data folder, an
   * unusable console option), or nullopt once everything is running. startOutcome() says which.
   */
  [[nodiscard]] std::optional<int> start();

  /** @brief How the last start() ended; Refused before any. */
  [[nodiscard]] StartOutcome startOutcome() const noexcept { return m_startOutcome; }

  /**
   * @brief Whether a start that ended so shows what it wrote to standard error to the person (a box on the desktop).
   *
   * **Only a refusal does**: a second launch that hands over to the running
   * instance ends as intended, and a box of its start's lines would read as
   * a failure; another computer's lock has a window of its own; a restore
   * starts BeeBEEP again, which the box would hold until it is closed.
   */
  [[nodiscard]] static bool showsStartOutput( StartOutcome outcome ) noexcept { return outcome == StartOutcome::Refused; }

  /**
   * @brief Whether a start that finds another instance running on this computer asks it to raise its window.
   *
   * **Not a start the person did not ask for**: the login entry's start
   * (`--started-at-login`) must not steal the focus, even when it finds
   * BeeBEEP running -- an earlier macOS launch agent ran its entry the moment
   * start at login was turned on; a start by hand still brings the running
   * window forward.
   */
  [[nodiscard]] static bool asksTheRunningInstanceToRaise( const CommandLineArguments& arguments ) noexcept { return !arguments.startedAtLogin; }

  /**
   * @brief Runs the event loop, first honoring a SIGINT/SIGTERM that arrived during startup.
   *
   * **Deliberately re-posts the quit instead of returning early**: a
   * signal delivered by a nested event loop before exec() reached a
   * QCoreApplication::quit() that ignores calls while no event loop
   * runs. A queued quit is only delivered once exec() runs, so every
   * shutdown step after it still happens.
   */
  [[nodiscard]] int exec();

  /**
   * @brief How this front end derives its uuid from the OS account when none is stored yet; ignored under `--identity-seed`. Call before start().
   *
   * For a front end that needs an identity of its own under an OS account the
   * GUI also uses -- see LocalIdentity::deriveRelayFromAccountAndDomain(). The
   * result is stored once like the GUI's (LocalIdentityStore::resolve()).
   * Default: LocalIdentity::deriveFromAccountAndDomain().
   */
  void setIdentityDerivation( const std::function<QUuid( const QString&, const QString& )>& derive );

  /**
   * @brief The display name to use when `--display-name` was not given *and* this installation never persisted one. Call before start().
   *
   * A default, not an override: a name set later (through the console, say)
   * is persisted and wins from then on.
   */
  void setDefaultDisplayName( const QString& display_name );

  /** @brief The commit this binary was built from, CommitStamp::of() (`core` never includes Version.h): what the log's first line and the run marker record. Before start(). */
  void setCommitHash( const QString& commit_hash );

  /** @brief A line said at start before anything else, into the log file too: what the caller did to the process before start(). Before start(). */
  void setStartNote( const QString& note );

  /** @brief Lets `--test-plugin` register the in-process echo plugin in this executable (the GUI's, `--no-gui` included; never the relay's). Call before start(). Debug builds only: a Release build ignores the flag with a warning. */
  void setTestPluginAllowed( bool allowed );

  /**
   * @brief Lets start() load the plugin libraries of `plugins/` beside the executable and under the data folder. Call before start().
   *
   * The GUI's (`--no-gui` included), never the relay's: nobody invites a headless node to a game, and a library it
   * never opens is one less thing running with its rights.
   */
  void setPluginLoadingAllowed( bool allowed );

  /**
   * @brief How a mini-app's page is handed to the system browser where no web view carries it: the process that has a desktop gives QDesktopServices::openUrl(). Call before start().
   *
   * Without one (the headless executables) a mini-app cannot open in a browser from here; the console's `mini_app_session_url` is the way then.
   */
  void setMiniAppBrowserOpener( std::function<bool( const QUrl& )> opener );

  /** @brief The installer of games from `.beebundle` files, once the plugins are loaded (null before, and where plugins are not loaded or mini-apps are not built): the interface's "Install from file". */
#if defined( BEEBEEP_USE_MINI_APPS )
  [[nodiscard]] MiniAppInstaller* miniAppInstaller() const noexcept { return mp_miniAppInstaller.get(); }
  [[nodiscard]] CatalogueInstaller* catalogueInstaller() const noexcept { return mp_catalogueInstaller.get(); }
#else
  [[nodiscard]] MiniAppInstaller* miniAppInstaller() const noexcept { return nullptr; }
  [[nodiscard]] CatalogueInstaller* catalogueInstaller() const noexcept { return nullptr; }
#endif

  /** @brief The interface's colour scheme, told to every mini-app page at connect (MiniAppAppearance). Callable before start() and at any later change. */
  void setMiniAppColorScheme( bool dark );

  /**
   * @brief What kind of node this executable is. Call before start().
   *
   * NodeClass::Relay is the headless relay product's (`src/relay`):
   * it has no circles at all -- no `[Circles]` read from either file, so
   * it is in sight of everyone. **Deliberately not `headless`**, which
   * the GUI's `--no-gui` sets too: the product says what it is.
   * Default: NodeClass::Standard.
   */
  void setNodeClass( NodeClass node_class );

  /**
   * @brief The picture types this executable can draw (QImageReader::supportedMimeTypes()), told to every peer. Call before start().
   *
   * Handed in by the interface, which links the decoders; the relay hands
   * in none, and its peers read it as knowing none.
   */
  void setReadableImageTypes( const QStringList& mime_types );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief The bridge's voice converter (Opus to a 5.x's WAV and back). Call before start().
   *
   * Handed in by the interface, which links the audio library; none: a
   * voice note goes to a 5.x as recorded.
   */
  void setLegacyVoiceConverter( std::shared_ptr<const LegacyVoiceConverterInterface> converter );
#endif

  /** @brief Core's instance of the settings file: every subsystem of Core uses it, on Core's thread. */
  [[nodiscard]] inline QSettings& settings() noexcept;

  /**
   * @brief The data folder this run uses: the settings file's folder, wherever it was decided (the rc, --data-folder, the platform's default).
   *
   * **Deliberately never resolveDataFolder()'s result**: that one is empty
   * on an ordinary installation, where the platform's default decides; a
   * caller handed it opened nothing and listed no crash report there.
   */
  [[nodiscard]] QString dataFolder() const;

  /**
   * @brief The GUI thread's own instance of the same settings file: every interface object uses it, never Core.
   * **Deliberately a second object, not a shared one**: a QSettings is
   * safe only from one thread, while distinct instances on one file may
   * be used from different threads at once and each sees a change made
   * through the other immediately. beebeep-relay never asks for it.
   */
  [[nodiscard]] inline QSettings& guiSettings() noexcept;

  /**
   * @brief Whether this run writes nothing into the data folder -- the one fact Core asks too (Core::isDataFolderReadOnly()).
   *
   * Known once start() has opened the secret store: a refusal (a later
   * BeeBEEP's data, a damaged secrets file, an Identity/LocalUuid that does
   * not parse) or a master secret this build cannot read. The GUI's
   * writers into guiSettings() ask it.
   */
  [[nodiscard]] inline bool isDataFolderReadOnly() const noexcept;

  /** @brief True when this start was a first run the administrator's rc lets go with no question (CoreServices::isFirstRunConfirmedAlone()). */
  [[nodiscard]] inline bool isFirstRunConfirmedAlone() const noexcept;

  /**
   * @brief The program and arguments to start once this run has ended: set when start() returned 0 after a restore (made, or put back).
   *
   * The same arguments without the answers of one start: the restore's options in either form, --accept-new-keys (CommandLineOptions::withoutOneStartAnswers()).
   */
  [[nodiscard]] inline const std::optional<QStringList>& relaunchArguments() const noexcept { return m_relaunchArguments; }

  /** @return What the restore of this start said when it restored nothing and the start went on (Done when none was asked or it relaunched). */
  [[nodiscard]] inline BackupRestoreResult restoreResult() const noexcept { return m_restoreResult; }

  /** @return For a restore refused as NotEnoughSpace: the whole amount needed. */
  [[nodiscard]] inline qint64 restoreNeededBytes() const noexcept { return m_restoreNeededBytes; }

  /** @return True when this start put back a restore that failed or did not finish (BackupRestore::putBack()): the window says so. */
  [[nodiscard]] inline bool restoreUndone() const noexcept { return m_restoreUndone; }

  /** @brief Every flag's value, parsed from QCoreApplication::arguments(). */
  [[nodiscard]] inline const CommandLineArguments& arguments() const noexcept;

  /** @brief The rc file this run reads (rcFilePath(), resolved by start()); it may not exist. */
  [[nodiscard]] inline const QString& rcFileInForce() const noexcept;

  /**
   * @brief The crash report whose notice a window should show: the one this start made, if the run closed by itself and the rc allows it.
   *
   * **Once per report, with nothing to remember**: a report is made by the start that found the marker, so the notice lives and
   * dies with that start. **A teardown past its budget has none**: the person asked to quit, so saying it closed
   * unexpectedly would be false; the report stays in the list, ours to read.
   * @return The report's file name, or empty for none.
   */
  [[nodiscard]] QString crashNoticeReportFile() const;

  /** @brief The backend; only valid once start() returned nullopt. */
  [[nodiscard]] inline CoreServices& coreServices() noexcept;

  /** @brief Core's diagnostics numbers as last told, for the main thread: the budgets of its waits on Core (CoreThreadWait). */
  [[nodiscard]] const DiagnosticsConfig& diagnosticsConfig() const noexcept { return m_diagnosticsConfig; }

  /** @brief The one translation loader of this process: which language and which `.qm` file were actually installed. */
  [[nodiscard]] inline const TranslationLoader& translationLoader() const noexcept;

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  /** @brief The data folder's single-instance guard: the GUI raises its window on anotherInstanceLaunched(). Desktop only. */
  [[nodiscard]] inline SingleInstanceGuard& singleInstanceGuard() noexcept;
  /** @brief The computer whose lock refused the data folder at this start (start() returned 1); empty otherwise. */
  [[nodiscard]] QString dataFolderHolderHost() const { return m_dataFolderHolderHost; }
#endif

private:
  /** @brief Starts ConsoleServer when --console-name was given; false means the process must exit with an error. */
  [[nodiscard]] bool startConsoleServer();

  /** @brief Starts the secret store: `beebeep.secrets` unlocked by --secret-file's master secret when given, startMasterSecretStore() otherwise; false means the process must exit with an error. */
  [[nodiscard]] bool startFileSecretStore( const QString& data_folder );

  /** @brief Without --secret-file: the platform's keyring and settings stores, and MasterSecretStore over them; false means the process must exit. */
  [[nodiscard]] bool startMasterSecretStore( const QString& data_folder );

  /**
   * @brief `--restore-backup`'s road, on Core's thread, after the store is loaded and before any service: BackupRestoreAtStart.
   * @return The exit code when this start ends here (0 to start again restored, 1 for a headless start that cannot restore); std::nullopt to go on.
   */
  [[nodiscard]] std::optional<int> restoreAtStart( const QString& data_folder );

  /**
   * @brief Windows: the OS session is ending -- stops the services (CoreServices::stopForSessionEnd(), at most `sessionEndBudgetMsecs`), syncs the GUI's settings, then quits.
   *
   * Runs inside the first `WM_ENDSESSION` with wParam TRUE, on whichever
   * window of the process it reaches first, never inside the query: the
   * session may end as soon as that message returns, so the database is
   * closed and the run marker settled before it does, while a session
   * end refused or cancelled after the query leaves BeeBEEP running.
   */
  void onSessionEnding();

  /**
   * @brief The system asked the quit (a signal; on macOS a logout, a restart or a shutdown): CoreServices hears it first, then the event loop ends.
   *
   * **No housekeeping**: the person did not ask by name, so the close only
   * closes the files. The one place both sources reach.
   */
  void onQuitAskedBySystem();

  /**
   * @brief The power watcher's hold: the system is about to sleep -- Core goes offline, and the sleep waits for the first Bye.
   *
   * At most `suspendByeBudgetMsecs`: the network writes the Bye on its own
   * thread and calls back, so the wait never needs this thread's event
   * loop. Nothing is held before the services exist.
   */
  void holdSleepForTheBye();

  /**
   * @brief Waits for a start step past its budget however long it takes (CoreThread::waitPatiently()); a request to quit meanwhile ends the process here.
   *
   * **Deliberately ended, the start abandoned, never waited for**: the
   * step may sit in a prompt nobody answers (a keyring's unlock, a
   * keychain's "Always Allow"), so the main thread, which waits outside
   * its event loop, reads ShutdownSignalHandler::signalArrived() every
   * tenth of a second. Once it is true the process ends at once, with
   * the status of an ordinary quit: nothing is synced, nothing torn down
   * -- the settings, the database and the plugins are in Core's thread's
   * hands, half built, and the destructor would wait for that thread first.
   * @param what The step, in the log lines.
   */
  void waitPatientlyForCore( const char* what );

  /** @brief On Core's thread, as the teardown stop() runs there: the plugins' objects, then CoreServices, in the order they depend on each other. */
  void tearDownCore();

  /** @brief Runs work on Core's thread, queued after what is there; dropped before the thread starts and from its stop. */
  void postToCore( std::function<void()> work );

  /** @brief Tells CoreServices, on its thread, that the system asked the quit (a signal, the session's end): no housekeeping. */
  void noteQuitAskedBySystem();

  /** @brief Reads what the last run left behind, makes a report of a run that did not end, and says this one is going. */
  void noteLastRun( const QString& data_folder );

  /** @brief Logs the rc read: its form, a warning per value not taken as written, then one line per key (RcFile::describedLines()). */
  void logRcFile() const;

  /** @brief Logs each beebeep.rc this version does not read where it was put -- a 5.x one where 5.x looked (RcPolicy::unreadLegacyRcFiles()), one of this version beside the program (RcPolicy::misplacedRcFiles()) -- with where it belongs. */
  void logUnreadLegacyRcFiles() const;

  QString m_executableName;
  bool m_headless = false;
  StartOutcome m_startOutcome = StartOutcome::Refused; /**< See startOutcome(): set by start(), Refused until it reaches an outcome of its own. */
  std::unique_ptr<DataFolderMove> mp_dataFolderMove; /**< The default folder's move on Apple, run by the constructor, reported by start() once the log exists. */
  bool m_dataFolderPrivate = true; /**< PrivateFolder::make()'s answer for the data folder, at start(); told to Core once it exists. */
  bool m_isPortable = false;       /**< The data folder in force is PortableMode::detect()'s: no --data-folder, no policy's DataFolder/Path. */
  bool m_masterKeptWithData = false; /**< A portable copy's master secret really came from its own settings file: told to Core once it exists. */
  bool m_masterWithoutKeyring = false; /**< An installed BeeBEEP's master secret came from its settings file, this computer having no keyring: told to Core once it exists. */
  bool m_restoreUndone = false; /**< This start put back a restore that failed or did not finish (BackupRestore::putBack()): the window says so. */
  std::optional<QStringList> m_relaunchArguments; /**< relaunchArguments(). */
  BackupRestoreResult m_restoreResult = BackupRestoreResult::Done; /**< restoreResult(). */
  qint64 m_restoreNeededBytes = 0; /**< For a restore refused as NotEnoughSpace: the whole amount needed. */
  qint64 m_buildEpochSecs = 0; /**< See the constructor: ClockGuard's certain floor, handed to CoreServices by start(). */
  std::function<QUuid( const QString&, const QString& )> m_identityDerivation; /**< See setIdentityDerivation(); empty means CoreServices' default. */
  QString m_defaultDisplayName;
  bool m_testPluginAllowed = false;
  bool m_pluginLoadingAllowed = false;
  std::function<bool( const QUrl& )> m_miniAppBrowserOpener; /**< See setMiniAppBrowserOpener(). */
  bool m_miniAppDark = false;                                /**< See setMiniAppColorScheme(). */
  NodeClass m_nodeClass = NodeClass::Standard; /**< See setNodeClass(). */
  QStringList m_readableImageTypes; /**< See setReadableImageTypes(). */
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  std::shared_ptr<const LegacyVoiceConverterInterface> mp_legacyVoiceConverter; /**< See setLegacyVoiceConverter(). */
#endif
  /** @brief Only with --test-plugin in an executable that allows it: the echo plugin, declared before mp_coreServices so that it outlives Core; unregistered in the destructor before Core goes. */
  std::unique_ptr<EchoTestPlugin> mp_testPlugin;
  /** @brief The plugin libraries this process loaded (setPluginLoadingAllowed()); reset in the destructor before Core goes, since it unregisters from Core's host and unloads the code Core's sessions run. */
  std::unique_ptr<PluginLoader> mp_pluginLoader;
  /**
   * @brief The loaded plugins' translators, each with where it was read from: installed and removed on this object's thread, the application's.
   *
   * **Deliberately not the loader's**: the loader runs on Core's thread, and QCoreApplication::installTranslator() and
   * removeTranslator() send the application an event, which only its own thread may do. Removed in the destructor once
   * Core's thread has ended.
   */
  std::vector<std::pair<PluginTranslationSource, std::unique_ptr<QTranslator>>> m_pluginTranslators;
  /** @brief The plugin bridge external plugins' apps connect to, with the launcher their endpoints use: built with the loader, reset in the destructor right after it (their sessions go with the loader) and before Core, whose counters it writes. */
  std::unique_ptr<PluginBridgeServer> mp_pluginBridgeServer;
  std::unique_ptr<ExternalAppLauncherInterface> mp_externalAppLauncher;
#if defined( BEEBEEP_USE_MINI_APPS )
  /** @brief The loopback web server mini-app pages are served from: built with the bridge, whose WebSockets it hands over; reset after the plugins whose sessions it serves and after the bridge, whose page connections hold sockets its ports accepted. */
  std::unique_ptr<MiniAppServer> mp_miniAppServer;
  /** @brief The route that opens a page in the system browser through a one-time launch file; built with the server, reset before it. */
  std::unique_ptr<MiniAppBrowserRoute> mp_miniAppBrowserRoute;
  /** @brief Installs a `.beebundle` into the data folder's plugins/ and registers it with the loader: built with the loader, reset before it. */
  std::unique_ptr<MiniAppInstaller> mp_miniAppInstaller;
  std::unique_ptr<CatalogueInstaller> mp_catalogueInstaller; /**< After the installer it borrows, and destroyed before it. */
  /** @brief Only with --test-plugin in a Debug build: the echo test bundle as a mini-app (EchoTestMiniApp); unregistered in the destructor before the server and Core go. */
  std::unique_ptr<MiniAppPlugin> mp_testMiniApp;
#endif
  CommandLineArguments m_arguments;
  QString m_rcFilePath;                     /**< The rc this run reads (rcFilePath()), resolved at start before anything starts. */
  QString m_commitHash;                     /**< See setCommitHash(). */
  QString m_startNote;                      /**< See setStartNote(). */
  std::unique_ptr<RunMarker> mp_runMarker;  /**< This run's marker, from start() on; null on a phone. */
  QString m_lastRunReportFile;              /**< The crash report this start made; empty when the last run ended. */
  QString m_lastRunReportKind;              /**< Its kind, CrashReportStore's word. */
  ConsolePasswordFile m_consolePasswords;   /**< --console-password-file, read at start; empty without one. */
  ConsoleFileRoot m_consoleFileRoot;        /**< --console-file-root, checked and made canonical at start; empty without one. */
  std::unique_ptr<QSettings> mp_settings;
  std::unique_ptr<QSettings> mp_guiSettings;   /**< The same file, for the GUI thread (guiSettings()). */
  TranslationLoader m_translationLoader;
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  SingleInstanceGuard m_singleInstanceGuard;
  QString m_dataFolderHolderHost; /**< The computer whose lock refused the data folder at this start; empty otherwise. */
#endif
#if defined( Q_OS_WIN )
  /** @brief The process's one hidden window, shared by the shutdown handler and the power watcher, both destroyed before it. */
  std::unique_ptr<SystemEventWindow> mp_systemEventWindow;
#endif
  std::unique_ptr<ShutdownSignalHandler> mp_shutdownSignalHandler;
#if defined( Q_OS_MACOS )
  /** @brief loginwindow's quit, told from the person's by its reason (onQuitAskedBySystem()); inert without an AppKit application. */
  std::unique_ptr<QuitAppleEventHandler> mp_quitAppleEventHandler;
#endif
  /** @brief The OS's sleep and resume, on the main thread where the OS delivers them (an IOKit run-loop source on macOS); its hold says the Bye (holdSleepForTheBye()). Destroyed after mp_coreServices. */
  std::unique_ptr<SystemPowerWatcher> mp_systemPowerWatcher;
  /** @brief Core's diagnostics numbers as last told (Core::diagnosticsConfigChanged()): the budgets of the waits made on this thread. */
  DiagnosticsConfig m_diagnosticsConfig;
  /** @brief The secret backends of this process (startFileSecretStore()), declared before mp_coreServices, which points at mp_secretStore. */
  SecurityManager m_securityManager;
  std::unique_ptr<EncryptedFileSecretStore> mp_fileSecretStore;
  std::unique_ptr<SecretStoreInterface> mp_keyringSecretStore;    /**< The master secret's entry in the OS keyring. */
  std::unique_ptr<SecretStoreInterface> mp_settingsSecretStore;   /**< With no keyring: the master secret, in the settings file. */
  std::unique_ptr<DefaultFolderIdentityKeeper> mp_identityKeeper; /**< The default folder's identity in the keyring entry; null for any other folder or no keyring. */
  std::unique_ptr<MasterSecretStore> mp_masterSecretStore;        /**< Without --secret-file: `beebeep.secrets` and its master secret. */
  SecretStoreInterface* mp_secretStore = nullptr;                /**< What CoreServices uses; set by startFileSecretStore(). */
  DatabaseOpenFailure m_dataRefused = DatabaseOpenFailure::None; /**< The data folder holds what this build cannot read without harm -- beebeep.secrets a later BeeBEEP sealed (NewerBuild) or damaged (CannotOpen), an Identity/LocalUuid that does not parse (NewerBuild): the database stays closed with it (CoreServices::setInjectedDataRefused()). */
  bool m_firstRunConfirmedAlone = false;                           /**< See isFirstRunConfirmedAlone(). */
  bool m_masterUnreadable = false;                                 /**< The master secret is in a form this build cannot read (MasterSecretStore::masterUnreadable()): nothing written into the data folder (isDataFolderReadOnly()). */
  bool m_secretStoreIsFile = false;                              /**< mp_secretStore writes beebeep.secrets, a loaded store; false for one the keyring refused (CoreServices::setInjectedSecretStoreIsFile()). */
  std::unique_ptr<EncryptedFileSecretStore> mp_refusingSecretStore; /**< While a restore waits for its password: what the services get, never loaded, so they read and write no secret. */
  std::unique_ptr<BackupRestoreAtStart> mp_restoreRoad; /**< While a restore waits for its password (RestorePending): the road, on the real store, until the screen answers. */
  bool m_restorePending = false; /**< A restore waits for its password: no update check, no catalogue, no plugin, the database closed -- nothing reaches the network. */
  std::unique_ptr<CoreServices> mp_coreServices; /**< Built, used and destroyed on Core's thread alone (start(), tearDownCore()). */
  std::unique_ptr<CoreThread> mp_coreThread;     /**< Core's thread: the build at start(), the teardown in the destructor. */

};

inline QSettings& CoreBootstrap::settings() noexcept { return *mp_settings; }
inline QSettings& CoreBootstrap::guiSettings() noexcept { return *mp_guiSettings; }
inline bool CoreBootstrap::isFirstRunConfirmedAlone() const noexcept { return m_firstRunConfirmedAlone; }
inline bool CoreBootstrap::isDataFolderReadOnly() const noexcept { return m_dataRefused != DatabaseOpenFailure::None || m_masterUnreadable; }
inline const CommandLineArguments& CoreBootstrap::arguments() const noexcept { return m_arguments; }
inline const QString& CoreBootstrap::rcFileInForce() const noexcept { return m_rcFilePath; }
inline CoreServices& CoreBootstrap::coreServices() noexcept { return *mp_coreServices; }
inline const TranslationLoader& CoreBootstrap::translationLoader() const noexcept { return m_translationLoader; }
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
inline SingleInstanceGuard& CoreBootstrap::singleInstanceGuard() noexcept { return m_singleInstanceGuard; }
#endif

#endif // MM_COREBOOTSTRAP_H
