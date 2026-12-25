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

#ifndef MM_CORESERVICES_H
#define MM_CORESERVICES_H

#include "LegacyIdentityFacts.h"
#include "SmartPasswordProtection.h"
#include "ConsoleFolderSetting.h"
#include "ConsoleServer.h"
#include "ConsoleSocketPlace.h"
#include "Core.h"
#include "DatabaseOpenFailure.h"
#include "LocalIdentity.h"
#include "LocalIdentityResolution.h"
#include "LocalNetworkProbe.h"
#include "PowerSaveProbe.h"
#include "PresetFirewallProbe.h"
#ifdef Q_OS_WIN
#include "FirewallProbe.h"
#endif
#include "NetworkAddress.h"
#include "NetworkDefaults.h"
#include "SecretStoreInterface.h"
#include "SecretStoreInterface.h"
#include "SecurityManager.h"
#include "ServiceHost.h"
#include "TickManager.h"
#include "VNumberManager.h"

#include <QList>
#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QUuid>

#include <functional>
#include <memory>
#include <optional>

class CorePublisher;
class GuiStallWatchdog;
class QThread;

class DefaultFolderIdentityKeeper;
class DirectoryNamesAsker;
class LegacyVoiceConverterInterface;

/**
 * @class CoreServices
 * @brief Composes and starts BeeBEEP's backend -- Core, ServiceHost (database and network threads), the optional ConsoleServer -- for any front end.
 *
 * **Deliberately a plain QObject owned by `main()`, never a
 * `Q*Application` subclass**: the GUI `beebeep` and a headless node on
 * `QCoreApplication` construct the same object, so the backend
 * composition exists once. It receives the settings it runs on instead of
 * owning them, and knows nothing about windows or QML.
 *
 * **Member order is load-bearing**: `m_tickManager` is declared before
 * `mp_core`/`mp_serviceHost`, so it is built before and destroyed after
 * them -- `ServiceHost` holds a `TickManager&`.
 */
class CoreServices : public QObject
{
  Q_OBJECT
public:
  /**
   * @brief Constructs the backend around settings; nothing is started until startServices().
   * @param settings The process's settings; must outlive this object. Its folder is the data folder
   * (the database goes next to it).
   * @param secret_store The only secret store this process uses: `beebeep.secrets` behind its master
   * secret (CoreBootstrap), or a test's. **Deliberately a reference**: no secret is ever kept per
   * entry, so there is no store of its own to fall back on. Must outlive this object.
   * @param parent Optional QObject parent.
   */
  CoreServices( QSettings& settings, SecretStoreInterface& secret_store, QObject* parent = nullptr );

  /** @brief Stops the database and network threads (via ServiceHost's destructor). */
  ~CoreServices() override;

  CoreServices( const CoreServices& ) = delete;
  CoreServices& operator=( const CoreServices& ) = delete;

  /**
   * @brief HEAD's commit date in whole seconds (BEEBEEP_BUILD_EPOCH_SECS, from main()) -- ClockGuard's one certain floor.
   * @param build_epoch_secs The commit date; 0 means none. Call before startServices().
   */
  void setBuildEpochSecs( qint64 build_epoch_secs );

  /**
   * @brief Whether the secret store writes a file in the data folder (beebeep.secrets), a loaded one -- CoreBootstrap's hook, which knows.
   *
   * False for the store a refusing keyring leaves. Call before
   * startServices(); see Core::setSecretStoreIsFile().
   */
  void setInjectedSecretStoreIsFile( bool is_file ) noexcept;

  /** @brief The data folder holds what this build cannot read without harm (NewerBuild, CannotOpen) -- CoreBootstrap's hook; call before startServices(), see ServiceHost::setDataRefused(). */
  void setInjectedDataRefused( DatabaseOpenFailure why ) noexcept;

  /** @brief Nothing is written into the data folder this run (a master secret this build cannot read) -- CoreBootstrap's hook beside setInjectedDataRefused(), which implies it; see Core::setDataFolderReadOnly(). */
  void setInjectedDataFolderReadOnly( bool read_only ) noexcept;

  /**
   * @brief Initializes the local user and starts the database/network threads via ServiceHost.
   *
   * A no-op if already called.
   * @param listen_port Preferred TCP port (see NetworkManager::start() -- a fallback port is used if unavailable).
   * @param identity_override When non-null, forces this run's local identity instead of the usual
   * OS-account/persisted derivation -- see Core::initializeLocalUser(). For running several independent
   * identities under one OS account (e.g. --identity-seed), never a normal-run code path.
   * @param display_name_override When non-empty, the local user's display name from now on, set before the network
   * thread starts and saved; refused under the administrator's lock (Core::useCommandLineDisplayName()).
   * @param initial_blocked_addresses Forwarded to ServiceHost::start(), so a peer is refused from this
   * instance's very first announcement (e.g. --block-address, beehosts.ini).
   * @param skip_first_run_review True for a front end with no first-run screen (headless). **A genuine
   * first run normally defers opening the database/starting the network until the first-run screen
   * confirms the profile** (Core::localProfileConfirmed()); headless could never confirm,
   * so true starts both immediately regardless of Core::isLocalProfileConfigured().
   */
  void startServices( quint16 listen_port = NetworkDefaults::c_listenerPort, const QUuid& identity_override = QUuid(),
                      const QString& display_name_override = QString(), const QList<NetworkAddress>& initial_blocked_addresses = QList<NetworkAddress>(),
                      bool skip_first_run_review = false );

  /**
   * @brief Whether a genuine first run waits for the first-run screen; false is the administrator's `[Window] ShowWelcome=false`, on a computer.
   *
   * With false startServices() confirms the profile by itself and starts
   * the services: the name is its source's, colour and picture the
   * proposed ones. **The screen comes all the same** with no name of its
   * own to show (the fallback one, or one that is no name) and in a data
   * folder this run does not write, where nothing could be kept.
   * Call before startServices().
   */
  void setWelcomeShown( bool shown ) noexcept;

  /** @brief True when this run's startServices() confirmed a first run's profile with no question: what the first-run screen would have applied is the front end's to do. */
  [[nodiscard]] inline bool isFirstRunConfirmedAlone() const noexcept { return m_isFirstRunConfirmedAlone; }

  /**
   * @brief Turns peer discovery off for this run -- see ServiceHost::setDiscoveryEnabled().
   *
   * A measurement seam behind `--no-discovery`, never a user setting.
   * Call before startServices(); afterwards it only affects the next
   * network restart.
   * @param enabled False to run with no announcing and no listening for announcements.
   */
  void setDiscoveryEnabled( bool enabled ) noexcept;

  /**
   * @brief The hosts beehosts.ini names for a first contact -- see ServiceHost::setHostsToContact().
   *
   * Call before startServices(), like setDiscoveryEnabled().
   * @param hosts The file's hosts (BeeHostsFile::parseHostsToContact()).
   */
  void setHostsToContact( const QList<HostToContact>& hosts );

  /**
   * @brief setHostsToContact() over the two files, the administrator's first, and Core told which line is whose.
   * @param user_hosts The lines of the user's beehosts.ini.
   * @param administrator_hosts The administrator's; a line in both is theirs.
   */
  void setHostsFileLines( const QList<HostToContact>& user_hosts, const QList<HostToContact>& administrator_hosts );

  /**
   * @brief The administrator's `[HostsFile]` switches and list -- see ServiceHost::setListedHostsPolicy().
   *
   * Call before startServices(), like setHostsToContact().
   * @param policy Built from the rc and the administrator's beehosts.ini.
   */
  void setListedHostsPolicy( const ListedHostsPolicy& policy );

  /** @brief The rc and beehosts.ini files this start read, handed to Core::setPolicyFilePaths(); call before startServices(). */
  void setPolicyFilePaths( const QString& rc_file_path, const QStringList& hosts_file_paths );

  /**
   * @brief The administrator's `[Circles]` -- see Core::setCirclesPolicy().
   *
   * Call before startServices(): Core takes it before it loads the local user.
   */
  void setCirclesPolicy( const CirclesPolicy& policy );

  /** @brief Why this BeeBEEP leaves Bluetooth alone for the whole run (BluetoothTurnedOff::forThisStart()), None where it does not -- see Core::turnBluetoothOff(). Call before startServices(). */
  void setBluetoothTurnedOff( BluetoothSearchProblem why ) noexcept;

  /** @brief What kind of node this process is -- see Core::setLocalNodeClass(). Call before startServices(). */
  void setNodeClass( NodeClass node_class );

  /** @brief The picture types this process can draw -- see Core::setLocalReadableImageTypes(). Call before startServices(). */
  void setReadableImageTypes( const QStringList& mime_types );

  /** @brief The interface's language -- see Core::setInterfaceLanguage(). Call before startServices(). */
  void setInterfaceLanguage( const QString& translation_language );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /** @brief The bridge's voice converter -- see ServiceHost::setLegacyVoiceConverter(). Call before startServices(). */
  void setLegacyVoiceConverter( std::shared_ptr<const LegacyVoiceConverterInterface> converter );
#endif

  /**
   * @brief Queues `--param=<name>=<value>` settings to apply to Core as soon as it exists.
   *
   * Call before startServices(): they are applied right after
   * Core::initializeLocalUser() has read beebeep6.ini, so the command line
   * wins over the file, and before anything has connected -- then the
   * administrator's beebeep.rc on top, its names locked (RcParameterLayer:
   * a release refuses a --param on one of them, a development build lets it
   * override the rc and says so). An unknown name or an unparsable value is
   * warned about and skipped -- a whole launch is not worth losing to one
   * bad knob.
   * @param parameters Each entry as written after `--param=`, i.e. "name=value".
   */
  void setNamedParameters( const QStringList& parameters );

  /**
   * @brief This run's network password from `--network-password-file`, never stored -- see Core::setNetworkPasswordOverride().
   *
   * Call before startServices(): it reaches Core before ServiceHost exists,
   * so the first network start already uses it.
   * @param password The trimmed password; empty means none.
   */
  void setNetworkPasswordOverride( const QByteArray& password );

  /**
   * @brief This run's appVersion from `--app-version`, never stored: announced to every peer instead of QCoreApplication::applicationVersion().
   *
   * Call before startServices(). **Testing only**: one instance posing as a
   * newer 6.x beside another.
   * @param app_version A version number such as "6.1.0"; empty means the build's own.
   */
  void setAppVersionOverride( const QString& app_version );

  /** @brief The rc's `[Network] MinimumPasswordProtection`, for Core (Core::setMinimumPasswordProtection()); applied by startServices(). */
  void setMinimumPasswordProtection( std::optional<SmartPasswordProtection::Level> minimum ) noexcept;

  /**
   * @brief `--firewall-facts`, development builds only: every reading of the firewall answers with that named case's facts (PresetFirewallProbe).
   *
   * **Testing only** -- for the screenshots of what BeeBEEP says about a
   * firewall an administrator would have to set up. Call before
   * startServices(); it takes the real probe's place on every platform.
   */
  void setFirewallFactsPreset( const QString& preset_name );

  /**
   * @brief How this front end derives its uuid from the OS account when none is stored yet. Call before startServices().
   *
   * Default: LocalIdentity::deriveFromAccountAndDomain(); the relay passes
   * LocalIdentity::deriveRelayFromAccountAndDomain() (CoreBootstrap::setIdentityDerivation()).
   */
  void setIdentityDerivation( const std::function<QUuid( const QString&, const QString& )>& derive );

  /**
   * @brief The platform's default data folder's identity kept in the OS keyring (CoreBootstrap: its master secret's
   * entry). Null (the default) for any other folder, a keyring that holds no master, or a test. Not owned; it must
   * outlive this object. Call before startServices().
   */
  void setDefaultFolderIdentityKeeper( DefaultFolderIdentityKeeper* keeper ) noexcept;

  /**
   * @brief What the BeeBEEP 5 installation of an account on this machine says of it; default: the welcome import's own search.
   * A test passes its answer, so the machine's own old installations decide nothing. Call before startServices().
   */
  void setLegacyInstallationProbe( const std::function<LegacyIdentityFacts( const LocalIdentity::OsAccountInfo& )>& probe );

  /** @brief The display name of a first run, for a front end that has one of its own (Core::setDefaultDisplayName()). Call before startServices(). */
  void setDefaultDisplayName( const QString& name );

  /**
   * @brief The names the system gives the signed-in person; default: LocalIdentity::detectOsAccount() and directoryNames().
   * A test passes its own: a domain that answers, late or not at all, an account renamed, a phone with none. Only the
   * display name follows them, never the identity. directory_names runs on a thread of its own (DirectoryNamesAsker). Call before startServices().
   */
  void setSystemNames( const std::function<LocalIdentity::OsAccountInfo()>& account, const std::function<DirectoryNames()>& directory_names );

  /**
   * @brief Starts the local-machine-only JSON console on name, once startServices() has been called.
   *
   * Returns false if startServices() hasn't run yet (ConsoleServer needs a
   * live Core), the name's place is refused (ConsoleSocketPlace: the
   * folder, the lock) or the local socket could not be bound; the caller
   * treats false as fatal, since whoever asked for a console needs to rely on it.
   * @param name `--console-name` as written: a plain name or an absolute path, resolved by ConsoleSocketPlace.
   * @param config Forwarded to ConsoleServer: the role passwords, the cap, the debug start; default-constructed is the safe start (every connection at `user`).
   * @param error Set to the refusal's text on false; may be null.
   * @return True once the console is actually listening.
   */
  bool startConsoleServer( const QString& name, const ConsoleServerConfig& config = ConsoleServerConfig(), QString* error = nullptr );

  /** @brief The file root of the console switched on in Settings, the Console page's row. Core's thread only. */
  [[nodiscard]] ConsoleFolderSetting& consoleFolderSetting() noexcept { return m_consoleFolderSetting; }

  /**
   * @brief Closes the console: every connected program hears why and is closed, the socket and its lock are gone.
   *
   * consoleServer() is null on return and consoleServerChanged() emitted.
   * **A command may be running** (ConsoleServer::isRunningCommand(): a
   * handler waiting in a nested event loop while the GUI stays live, which
   * is where a switch turned off lands): the server then stops listening
   * at once, its connections are cut, and it is destroyed only after its
   * last command returned -- never under the handler. A no-op when no
   * console runs.
   * The server is also kept, and the same way, while a farewell is still
   * on its way (ConsoleServer::hasPendingFarewells()): at most the
   * console's farewell budget.
   * @param reason The farewell's: SwitchedOff for the GUI's switch, Quitting for the session's end.
   * @param wait Linger for the GUI's switch (the event loop goes on); NoWait when the system ends the session.
   */
  void stopConsoleServer( ConsoleCloseReason reason = ConsoleCloseReason::SwitchedOff,
                          ConsoleServer::FarewellWait wait = ConsoleServer::FarewellWait::Linger );

  /**
   * @brief The window every console acts on for its `gui_*` commands and the settings a window keeps (ConsoleServer::setGui()): the one running now and each started later.
   *
   * **Deliberately held here**, like the avatar preparer: the front end
   * never reaches the console itself, which is Core's side's.
   * @param gui Not owned; set back to null before it is destroyed.
   * @param context The object gui is, or lives with (ConsoleServer::setGui()).
   */
  void setConsoleGui( ConsoleGuiInterface* gui, QObject* context );

  /** @brief What every console turns an avatar's file into PNG bytes with (ConsoleServer::setAvatarPreparer()): the one running now and each started later. */
  void setConsoleAvatarPreparer( std::function<QByteArray( const QString& file_path )> preparer );

  /** @brief The desktop session became inactive or active again: told to the console running now, if any (ConsoleServer::reportSessionActivity()). */
  void reportSessionActivity( bool active, const QString& reason );

  /**
   * @brief Starts GuiStallWatchdog on a thread of its own, watching the thread watched lives on, once startServices() has been called.
   *
   * **Deliberately called by the front end, never by startServices()**: it
   * knows which thread is the main one, and a test that builds this class
   * gets no extra thread it did not ask for. Paused and resumed with the
   * heartbeat (pause()/resume()), counted in Core::networkStats(), its
   * numbers from Core::diagnosticsConfig(), its ended stalls a console
   * event. A no-op before startServices() or when already started.
   * @param watched An object living on the thread to watch (the application object); must outlive this one.
   */
  void startGuiStallWatchdog( QObject& watched );

  /**
   * @brief Pauses the shared heartbeat, unless already paused.
   *
   * Stopping the TickManager alone already cascades to Core's outbox drain,
   * Connection's keepalive and NetworkBroadcaster's retry logic, all driven by
   * it via ServiceHost. Called on a real OS suspend (onSystemSuspending(), desktop)
   * and by the GUI when a mobile app goes to the background with nothing keeping
   * it alive there (SmartBackgroundHeartbeat). The watchdog pauses too, even
   * before the heartbeat ever started: it must never keep a phone awake.
   */
  void pause();

  /** @brief Restarts the shared heartbeat, unless it is already running, and the watchdog with it. */
  void resume();

  /** @brief A phone or tablet app back in front from the background: restarts the heartbeat, then lets Core open the listening sockets again and search (Core::onBroughtBackToFront()). */
  void onBroughtBackToFront();

  /** @brief A phone's periodic wake in the background, from its platform's alarm: the heartbeat running, then Core::onBackgroundWake(). */
  void onBackgroundWake();

  /** @brief A phone's call notification's Hang up: ends session_id for everybody; one already ended (a late tap) is left alone. */
  void endPluginSession( const QUuid& session_id );

  /**
   * @brief A real OS suspend: pauses the heartbeat, then takes Core offline (Core::onSystemSuspending()).
   *
   * **Desktop only, deliberately separate from pause()**: a mobile app going to
   * the background only pauses, since its connections are meant to idle
   * rather than be force-closed.
   * @param bye_written Called once the network has written its first Bye,
   * or at once when no network runs to write one: whoever holds the
   * system's sleep for it (SystemPowerWatcher's hold) may let go. May be empty.
   */
  void onSystemSuspending( const std::function<void()>& bye_written = {} );

  /**
   * @brief A real OS resume: restarts the heartbeat, then lets Core decide whether to announce (Core::onSystemResumed()).
   *
   * Core checks NetworkMonitor's current state itself: a brief suspend can
   * keep WiFi associated, so no offline->online transition may ever come.
   */
  void onSystemResumed();

  /**
   * @brief A second witness that the machine woke (SystemPowerWatcher::wakeObserved(), the application becoming active): the resume, if the system's own never came.
   *
   * **Never offline for good**: after a suspend's Bye Core stays off the
   * network until onSystemResumed(), and a resume the system failed to
   * deliver would keep it there. Nothing happens unless Core is still
   * suspended (Core::isSystemSuspended()); then one line names source.
   * @param source What woke it, for the log ("NSWorkspaceDidWakeNotification").
   */
  void onWakeObserved( const QString& source );

  /**
   * @brief The OS session is ending: stops the network and database threads now, synchronously -- ServiceHost::stop().
   *
   * **Deliberately early, before the event loop even returns**: Windows
   * may end the session as soon as `WM_ENDSESSION` returns, so the part that
   * closes the database cleanly runs inside it
   * rather than in the destructors after exec(). The rest of the teardown
   * still follows, if the process lives that long. Idempotent; nothing
   * can be restarted afterwards, the process is on its way out.
   */
  void stopForSessionEnd();

  /**
   * @brief A signal or a console control asked the process to quit (ShutdownSignalHandler::quitRequested()): the teardown then closes the files with no housekeeping, like a session's end.
   */
  void noteQuitAskedBySystem() noexcept;

  /** @brief The process's single shared heartbeat. */
  [[nodiscard]] inline TickManager& tickManager() noexcept;

  /**
   * @brief This installation's persistent local identity: resolved once per process (LocalIdentityStore::resolve()) and handed to Core and ServiceHost alike.
   *
   * The stored uuid, else the OS-account derivation (stored once a
   * database opens under it), else a fresh one. Under
   * `--identity-seed` (startServices()'s identity_override) that uuid
   * instead, never stored.
   * @return A valid, non-null QUuid.
   */
  [[nodiscard]] QUuid localPrivateUuid();

  /** @brief The user repository and identity resolver; null until startServices() has been called. */
  [[nodiscard]] inline Core* core() const noexcept;

  /** @brief Hands each turn of Core to the interface (CoreClient); null until startServices() has been called. */
  [[nodiscard]] inline CorePublisher* corePublisher() const noexcept;

  /** @brief Owns/starts/stops the database and network threads; null until startServices() has been called. */
  [[nodiscard]] inline ServiceHost* serviceHost() const noexcept;

  /**
   * @brief Starts a backup of this installation into target_path; ServiceHost::backupExport() says how it goes and how it ends.
   *
   * The request is made here, from what this run knows: the data folder,
   * the live databases, the avatar, this build's version, and whether the
   * data folder is read-only for this run (a refused database included),
   * which the export refuses.
   * @param target_path The `.beebackup` to write.
   * @param password Moved in: the export wipes the buffer it then holds. Blank: the file is not sealed.
   * @return False with nothing started (no finished()): before startServices(), while an export runs, or in a read-only data folder.
   */
  [[nodiscard]] bool startBackupExport( const QString& target_path, QString&& password );

  /** @brief The local scripting console; null unless startConsoleServer() was called and succeeded. */
  [[nodiscard]] inline ConsoleServer* consoleServer() const noexcept;

  /** @brief The lock file guarding the console's name while consoleServer() listens (ConsoleSocketPlace::lockPath()); empty otherwise. */
  [[nodiscard]] inline QString consoleLockPath() const;

signals:
  /** @brief consoleServer() changed: a console started, or stopConsoleServer() closed it. Read consoleServer() again. */
  void consoleServerChanged();

  /** @brief What ConsoleFacts::of( consoleServer() ) answers changed: a console started or stopped, a program came or went, or presented a password. */
  void consoleFactsChanged();

  /** @brief The domain answered and the local user's name took it, or stayed: at most once, some time after a start that asked. */
  void directoryNamesTaken();

private:
  /** @brief Asks the domain for the person's names, the answer applied and kept when it comes; a quit before it drops it. */
  void askDirectoryNames();

  /**
   * @brief Opens the database and starts the network via ServiceHost::start() -- the part startServices() defers on a genuine first run.
   *
   * Uses the settings file's folder for the database and the port/blocked
   * addresses captured by startServices(). ServiceHost::start() is a no-op
   * while already active, so a genuine restart calls ServiceHost::stop() first.
   */
  void startServiceHost();
  /** @brief A first run with setWelcomeShown( false ): the profile confirmed here, false when the first-run screen is needed after all. */
  [[nodiscard]] bool confirmFirstRunAlone();

  /** @brief The secret store every consumer uses: the injected one, or the keyring/ini resolution. */
  [[nodiscard]] SecretStoreInterface& secretStore();

  /** @brief Keeps the own 5.x installation's hash, and offers its import once more where an earlier version took people of one account for one. */
  void noteLegacyInstallation( const LegacyIdentityFacts& facts );

  /** @brief Resolves the local identity on the first call (see localPrivateUuid()) and logs how; the same resolution afterwards. */
  const LocalIdentityResolution& localIdentity();

  /** @brief The one fact for this run: a refusal, or a master secret this build cannot read -- nothing written into the data folder. */
  [[nodiscard]] bool dataFolderReadOnly() const noexcept;

  /** @brief Ends the watchdog's thread, which deletes the watchdog there; a no-op when it never started. Before Core goes: the watchdog counts into Core's statistics. */
  void stopGuiStallWatchdog();

  QSettings& m_settings;
  TickManager m_tickManager;
  SecurityManager m_securityManager;
  VNumberManager m_vnumberManager;

  /** @brief Captured by startServices(), reused by startServiceHost() on every call. */
  quint16 m_listenPort = 0;
  QList<NetworkAddress> m_initialBlockedAddresses;
  bool m_discoveryEnabled = true; /**< See setDiscoveryEnabled(). */
  QList<HostToContact> m_hostsToContact; /**< See setHostsToContact(). */
  QList<HostToContact> m_userHostsFileLines;          /**< See setHostsFileLines(). */
  QList<HostToContact> m_administratorHostsFileLines; /**< See setHostsFileLines(). */
  ListedHostsPolicy m_listedHostsPolicy; /**< See setListedHostsPolicy(). */
  QString m_rcFilePath;                  /**< See setPolicyFilePaths(). */
  QStringList m_hostsFilePaths;          /**< See setPolicyFilePaths(). */
  CirclesPolicy m_circlesPolicy;         /**< See setCirclesPolicy(). */
  BluetoothSearchProblem m_bluetoothTurnedOff = BluetoothSearchProblem::None; /**< See setBluetoothTurnedOff(). */
  NodeClass m_nodeClass{ NodeClass::Standard }; /**< See setNodeClass(). */
  QStringList m_readableImageTypes; /**< See setReadableImageTypes(). */
  QString m_interfaceLanguage; /**< See setInterfaceLanguage(). */
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  std::shared_ptr<const LegacyVoiceConverterInterface> mp_legacyVoiceConverter; /**< See setLegacyVoiceConverter(). */
#endif
  QStringList m_namedParameters; /**< See setNamedParameters(); applied by startServices(). */
  QByteArray m_networkPasswordOverride; /**< See setNetworkPasswordOverride(); applied by startServices(). */
  QString m_appVersionOverride; /**< See setAppVersionOverride(); applied by startServices(). */
  std::optional<SmartPasswordProtection::Level> m_minimumPasswordProtection; /**< See setMinimumPasswordProtection(). */
  qint64 m_buildEpochSecs{ 0 }; /**< See setBuildEpochSecs(); handed to Core::initializeLocalUser() by startServices(). */
  bool m_injectedSecretStoreIsFile{ false }; /**< See setInjectedSecretStoreIsFile(). */
  DatabaseOpenFailure m_injectedDataRefused{ DatabaseOpenFailure::None }; /**< See setInjectedDataRefused(). */
  bool m_welcomeShown{ true };               /**< See setWelcomeShown(). */
  bool m_isFirstRunConfirmedAlone{ false };  /**< See isFirstRunConfirmedAlone(). */
  bool m_injectedDataFolderReadOnly{ false }; /**< See setInjectedDataFolderReadOnly(). */
  std::function<QUuid( const QString&, const QString& )> m_identityDerivation; /**< See setIdentityDerivation(). */
  DefaultFolderIdentityKeeper* mp_identityKeeper = nullptr; /**< See setDefaultFolderIdentityKeeper(). */
  QString m_defaultDisplayName;          /**< See setDefaultDisplayName(). */
  std::function<LocalIdentity::OsAccountInfo()> m_systemAccount{ &LocalIdentity::detectOsAccount }; /**< See setSystemNames(). */
  std::function<DirectoryNames()> m_directoryNames{ &LocalIdentity::directoryNames }; /**< See setSystemNames(). */
  QString m_legacyOwnUserHash; /**< The hash of this person's own 5.x installation, read or kept; empty when not known. */
  std::function<LegacyIdentityFacts( const LocalIdentity::OsAccountInfo& )> m_legacyInstallationProbe; /**< See setLegacyInstallationProbe(); empty: the default search. */
  std::optional<LocalIdentityResolution> m_localIdentity; /**< See localIdentity(); stored by the first database open under it. */
  bool m_databaseRetryPending = false; /**< A retry with a re-entered password is under way: its open may store a new identity, which is warned about. */
  bool m_quitAskedBySystem = false; /**< See noteQuitAskedBySystem(): decides ServiceHost::StopReason at the teardown. */

  SecretStoreInterface& m_secretStore; /**< The process's one secret store, the caller's. */

  /** @brief The real probe behind Core::localNetworks() -- declared before mp_core so it outlives the Core that points at it. */
  LocalNetworkProbe m_localNetworkProbe;

  /** @brief The real probe behind Core::isPowerSaving() -- declared before mp_core for the same reason. */
  PowerSaveProbe m_powerSaveProbe;

#ifdef Q_OS_WIN
  /** @brief The real probe behind Core::firewallWatcher() -- Windows only, declared before mp_core for the same reason. */
  FirewallProbe m_firewallProbe;
#endif
  /** @brief What Core::firewallWatcher() reads instead under `--firewall-facts` -- declared before mp_core for the same reason. */
  PresetFirewallProbe m_presetFirewallProbe;

  std::unique_ptr<DirectoryNamesAsker> mp_directoryNamesAsker; /**< See askDirectoryNames(). */
  std::unique_ptr<Core> mp_core;
  /** @brief Built right after Core, on its thread, and destroyed before it: it reads Core at each turn's end. */
  std::unique_ptr<CorePublisher> mp_corePublisher;
  std::unique_ptr<ServiceHost> mp_serviceHost;
  ConsoleFolderSetting m_consoleFolderSetting; /**< See consoleFolderSetting(). */
  std::unique_ptr<ConsoleSocketPlace> mp_consoleSocketPlace; /**< The console socket's path and its lock; declared before the server, so the lock outlives the socket. */
  std::unique_ptr<ConsoleServer> mp_consoleServer;
  /** @brief A stopped console whose command was still running or whose farewells were still on their way: destroyed once both are over. See stopConsoleServer(). */
  std::unique_ptr<ConsoleServer> mp_retiringConsoleServer;
  ConsoleGuiInterface* mp_consoleGui = nullptr; /**< See setConsoleGui(); not owned. */
  QObject* mp_consoleGuiContext = nullptr;      /**< See setConsoleGui(); not owned. */
  std::function<QByteArray( const QString& file_path )> m_consoleAvatarPreparer; /**< See setConsoleAvatarPreparer(); empty: the console's own. */

  /** @brief See startGuiStallWatchdog(); stopped by the destructor before Core goes. */
  std::unique_ptr<QThread> mp_guiStallWatchdogThread;
  /** @brief Lives on mp_guiStallWatchdogThread and **owned by it**: deleted there when it finishes (QThread::finished to deleteLater), never here. */
  GuiStallWatchdog* mp_guiStallWatchdog = nullptr;

};

inline TickManager& CoreServices::tickManager() noexcept { return m_tickManager; }
inline Core* CoreServices::core() const noexcept { return mp_core.get(); }
inline CorePublisher* CoreServices::corePublisher() const noexcept { return mp_corePublisher.get(); }
inline ServiceHost* CoreServices::serviceHost() const noexcept { return mp_serviceHost.get(); }
inline ConsoleServer* CoreServices::consoleServer() const noexcept { return mp_consoleServer.get(); }
inline QString CoreServices::consoleLockPath() const { return mp_consoleSocketPlace ? mp_consoleSocketPlace->lockPath() : QString(); }

#endif // MM_CORESERVICES_H
