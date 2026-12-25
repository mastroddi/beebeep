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

#ifndef MM_SERVICEHOST_H
#define MM_SERVICEHOST_H

#include "BackupExport.h"
#include "ChatArchiveService.h"
#include "ChatHistorySearchInput.h"
#include "ConnectionSocketConfigStore.h"
#include "DatabaseOpenFailure.h"
#include "Core.h"
#include "DatabaseTaskRunner.h"
#include "E2ELinkStaticKey.h"
#include "SecretStoreInterface.h"
#include "NetworkDefaults.h"
#include "NetworkManager.h"
#include "NetworkPasswordKeys.h"
#include "PendingUserSaves.h"
#include "SecurityManager.h"
#include "SigningIdentity.h"
#include "ThreadHandOff.h"
#include "TickManager.h"
#include "VNumberManager.h"

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyImport.h"
  #include "LegacyImportReport.h"
  #include "LegacyInstallation.h"
  #include "LegacyInstallationLocations.h"
  #include "LegacyVoiceConverterInterface.h"
#endif

#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QUuid>

#include <functional>
#include <memory>
#include <optional>

class BluetoothAdapterWatch;
class BluetoothAdvertiser;
class BluetoothCentralBackendInterface;
class BluetoothDiscoverer;
class BluetoothManager;
class BluetoothPeripheralBackendInterface;
class DatabaseInterface;
class QThread;
class QThreadPool;

/**
 * @class ServiceHost
 * @brief Starts, cross-wires, and stops the database and network threads around Core.
 *
 * Built on Core's thread, with Core; `NetworkManager`, the database
 * backend, the file transfers' I/O and Bluetooth each get their own
 * dedicated `QThread`. This
 * class is the one place that actually creates those threads, moves the
 * right objects onto them, and connects `Core` to `NetworkManager`
 * across the thread boundary -- kept out of `Main.cpp` specifically so
 * the whole sequence is unit-testable with real `QThread`s instead of
 * only reachable by booting the full GUI app.
 *
 * **Startup order matters**: the database thread is started first, and the
 * network thread only starts once the database has finished opening
 * (`databaseReady()`). `onDatabaseOpened()` also seeds `VNumberManager`'s
 * user and group counters and loads every previously persisted remote
 * `User`/`CustomGroup` into `Core` (`Core::loadSavedUsers()`/
 * `loadSavedGroups()`) from that same database read -- all strictly
 * before `startNetworkThread()` runs, so a returning peer's `VNumber` (or
 * a returning group's) can never collide with one already on disk, and
 * `Core::onIdentityResolutionRequested()` already finds a returning peer
 * via the ordinary `UserManager::findUserByUuid()` lookup it always did,
 * with no change needed there at all.
 *
 * Every object this class hands to a worker thread (`NetworkManager`,
 * `DatabaseTaskRunner`) is owned by this class and moved there with
 * `moveToThread()`; `SecurityManager` and `VNumberManager` are only ever
 * *referenced*, since both are explicitly designed to be shared safely
 * across threads without moving (see their own class comments).
 * `Core::fileTransferIOWorker()` is the one exception to "owned by this
 * class" -- `Core` owns and wires that collaborator itself (see its own
 * doc comment for why), this class only relocates it to a dedicated
 * thread via `startFileTransferIOThread()`.
 *
 * **Low disk space**: `DatabaseMain` itself owns the write-availability
 * tier and the pending-writes queue -- this class's only role is
 * bridging `DatabaseTaskRunner`'s periodic `pendingWritesFlushed()`
 * signal back to `Core` (the state every sweep finds, the recovery's
 * notification, and re-invoking `Core::onChatMessageSaved()` for whatever chat messages a
 * sweep just flushed), the same cross-thread-bridge role it already
 * plays for everything else in `wireCoreAndDatabase()`.
 */
class ServiceHost : public QObject
{
  Q_OBJECT

public:
  /**
   * @brief Why stop() is called: it decides whether the close may do housekeeping.
   *
   * **Never at a system's end**: the pass that gives freed pages back to
   * the file system takes up to a second, and BeeBEEP must never appear
   * as what blocks a shutdown, a logout or a terminal's signal.
   */
  enum class StopReason
  {
    UserQuit,   /**< The person asked, from the interface or the console: the close may spend its bounded second. */
    SessionEnd  /**< The system ends the session, a signal arrives, or nobody asked by name (a plain teardown): close, nothing more. */
  };

  /**
   * @brief Constructs the host; start() must still be called to actually bring services up.
   * @param core Lives on the caller's thread; never moved.
   * @param security_manager Shared crypto engine, forwarded to NetworkManager. Referenced, never moved.
   * @param secret_store The process's one store (CoreServices::secretStore()) -- used to resolve the database encryption password on every start() (see DatabasePasswordStore). Referenced, never moved.
   * @param vnumber_manager Shared id generator; its user counter is seeded from the database on every start() (see class comment).
   * @param tick_manager Application's own heartbeat; NetworkManager's onTickEvent() is connected to it.
   * @param local_private_uuid This host's own persistent identity, forwarded to NetworkManager.
   * @param database_backend Storage backend the database thread will open and run tasks against.
   * @param parent Optional QObject parent.
   */
  explicit ServiceHost( Core& core,
                         SecurityManager& security_manager,
                         SecretStoreInterface& secret_store,
                         VNumberManager& vnumber_manager,
                         TickManager& tick_manager,
                         const QUuid& local_private_uuid,
                         std::shared_ptr<DatabaseInterface> database_backend,
                         QObject* parent = Q_NULLPTR );

  /**
   * @brief Stops both threads, if still active.
   */
  ~ServiceHost() override;

  /**
   * @brief Starts the database thread, then (once it reports ready) the network thread.
   *
   * Also wires DatabaseTaskRunner::onTickEvent() to the shared heartbeat
   * and DatabaseTaskRunner::pendingWritesFlushed() to onPendingWritesFlushed() --
   * see the class comment's own note on disk-space degradation.
   * @param database_path Path forwarded to DatabaseInterface::open(), on the database thread.
   * @param listen_port TCP port for NetworkManager's listener; 0 picks any available port.
   * @param broadcast_port UDP port for NetworkManager's discovery broadcaster.
   * @param initial_blocked_addresses Applied to the new NetworkManager synchronously, before it ever moves to the network thread or starts listening/broadcasting -- unlike Core::blockNetworkAddress()'s own console-reachable, always-async path, this closes the startup race (a freshly-started instance's own NetworkBroadcaster sends its first announcement synchronously from startBroadcasting(), which can complete faster than a console command's two cross-thread hops into NetworkManager).
   * @return False only if already active; the actual per-thread outcomes arrive via databaseReady()/networkReady().
   */
  bool start( const QString& database_path,
              quint16 listen_port = NetworkDefaults::c_listenerPort,
              quint16 broadcast_port = NetworkDefaults::c_broadcastPort,
              const QList<NetworkAddress>& initial_blocked_addresses = QList<NetworkAddress>() );

  /**
   * @brief Stops the network thread, then the database thread, waiting for each to fully finish before tearing down the next.
   * @param reason A quit the person asked for gives the two files their freed pages back before closing them (StopReason); anything else only closes.
   */
  void stop( StopReason reason = StopReason::UserQuit );

  /**
   * @brief Live-restarts just the network+Bluetooth threads -- database/file-transfer threads and the tick heartbeat are never touched. A no-op while not isActive().
   *
   * `Core::restartNetworkServices()`'s own hook (`CoreServices` wires
   * `Core::networkRestartRequested()` to this), for a just-changed
   * `Connection::Config`/`BluetoothConnectionSocketConfig` (today, only
   * the pre-shared network password) to actually take effect without
   * closing and reopening the app -- see that method's own doc comment
   * for why a brief drop/reconnect of every currently-connected peer is
   * expected and harmless here.
   *
   * Every currently-connected peer is disconnected gracefully first
   * (`NetworkManager::disconnectAllPeers()`, the same call
   * `Core::disconnectAllRequested()` already drives for a real network
   * drop/OS suspend -- unlike the raw `NetworkManager::stop()`/
   * `stopNetworkThread()` teardown below, which skips `peerDisconnected()`
   * entirely since it assumes nobody is listening any more, true for a
   * genuine process shutdown but not here). Network is then stopped *and
   * restarted* on its own (`stopNetworkThread()`/`startNetworkThread()`)
   * before Bluetooth's own stop/restart even begins, deliberately not a
   * stop-both-then-start-both sequence: `BluetoothManager::stopSearching()`
   * can genuinely take a while (a real platform backend, e.g. D-Bus on
   * Linux), and network peers reconnecting is the more time-sensitive half
   * of this restart -- interleaving them the other way would make every
   * network peer's own reconnect wait on however long Bluetooth's teardown
   * happens to take, for no reason, the two transports being otherwise
   * fully independent. Both `startNetworkThread()`/`startBluetoothThread()`
   * already read `m_core.hasNetworkPassword()`/`networkPassword()` fresh
   * on every call, so no special-casing is needed here for what actually
   * changed.
   */
  void restartNetworkAndBluetooth();

  /** @brief True once start() has been called and stop() has not been called since. */
  [[nodiscard]] inline bool isActive() const noexcept;

  /** @brief True while the network thread's NetworkManager exists: what Core asks of the network has someone to reach. */
  [[nodiscard]] bool isNetworkRunning() const noexcept { return mp_networkManager != Q_NULLPTR; }

  /**
   * @brief True once beebeep.db is open and what it holds is loaded into Core (onDatabaseOpened()), until stop().
   *
   * **Not isActive()**: start() returns before the database thread has
   * opened the file, and a write asked for in between reaches a closed
   * database, while the startup load then replaces what Core held. What
   * changes saved data from outside the running flow (the 5.x import)
   * waits for this.
   */
  [[nodiscard]] inline bool isSavedDataLoaded() const noexcept;

  /** @brief The network thread's actual bound TCP listen port, or 0 if not currently active. */
  [[nodiscard]] quint16 listenPort() const noexcept;

  /** @brief The chat archives of `beecache.db`: their list and the round trips to load, delete and store them; refused while stopped. */
  [[nodiscard]] inline ChatArchiveService& chatArchiveService() noexcept { return m_chatArchiveService; }

  /**
   * @brief The backup's export, its copies posted to this host's database and network threads.
   *
   * **Owned here, destroyed after those threads are joined** (stop() runs
   * first, and stops the export before them): a copy's callback, which runs
   * on one of them, never meets the export's destructor.
   */
  [[nodiscard]] inline BackupExport& backupExport() noexcept { return m_backupExport; }

  /** @return The live files an export copies, as this start opened them (beebeep.db, beecache.db, beelegacy.db); empty for databases in memory. */
  [[nodiscard]] QStringList liveDatabasePaths() const;

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief Whether the next network thread start enables the bridge to old BeeBEEP 5.x peers; off until set.
   *
   * CoreServices sets it from LegacyBridgeSettings before the first
   * start(); a change reaches the network only through the next
   * start() or restartNetworkAndBluetooth().
   */
  inline void setLegacyBridgeEnabled( bool enabled ) noexcept { m_legacyBridgeEnabled = enabled; }

  /**
   * @brief The application's voice converter for the bridge; none (the default): a voice note goes to a 5.x as recorded and a 5.x's WAV is kept as it came.
   *
   * Set before the first start(). The WAV toward a 5.x is made on the
   * thread pool, from the vault, twice: at the offer for its size and
   * SHA-256, at the 5.x's request for its bytes -- nothing is kept between.
   */
  void setLegacyVoiceConverter( std::shared_ptr<const LegacyVoiceConverterInterface> converter );
#endif

  /**
   * @brief Turns peer discovery off for every NetworkManager this host starts -- see NetworkManager::setDiscoveryEnabled().
   *
   * A measurement seam, never a user setting; kept here rather than
   * passed to start() so it survives a network restart, the same way the
   * legacy-bridge flag above does. **Deliberately outside
   * BEEBEEP_USE_LEGACY_BRIDGE**: it has nothing to do with the bridge,
   * and sitting inside that guard by accident broke every build with the
   * bridge off.
   * @param enabled False to start the network with no announcing and no listening for announcements.
   */
  inline void setDiscoveryEnabled( bool enabled ) noexcept { m_discoveryEnabled = enabled; }

  /**
   * @brief The data folder holds what this build cannot read without harm -- `beebeep.secrets` a later BeeBEEP sealed or
   * one damaged, an `Identity/LocalUuid` that does not parse: start() leaves the database closed with that refusal.
   *
   * **Deliberately NewerBuild, not "the password cannot be read"**: the
   * person's way out is that later version, and nothing in the folder
   * may be changed meanwhile.
   * A damaged `beebeep.secrets` is CannotOpen the same way: never the
   * wrong password, whose screen offers a fresh start.
   * @param why NewerBuild or CannotOpen when CoreBootstrap found one of them, None otherwise.
   */
  inline void setDataRefused( DatabaseOpenFailure why ) noexcept { m_dataRefused = why; }

  /**
   * @brief The hosts beehosts.ini names for a first contact, handed to every NetworkManager this host starts -- see NetworkManager::setHostsToContact().
   *
   * Kept here rather than passed to start() so a network restart contacts
   * them again, like setDiscoveryEnabled().
   * @param hosts The file's hosts, in its order.
   */
  inline void setHostsToContact( const QList<HostToContact>& hosts ) { m_hostsToContact = hosts; }

  /**
   * @brief The administrator's `[HostsFile]` switches and list, handed to every NetworkManager this host starts -- see NetworkManager::setListedHostsPolicy().
   * @param policy Built from the rc and the administrator's beehosts.ini; the default allows everything.
   */
  inline void setListedHostsPolicy( const ListedHostsPolicy& policy ) { m_listedHostsPolicy = policy; }

  /** @brief How the signing key is derived from the E2E identity: SigningIdentity::fromE2EIdentity() unless replaced, by a test, with one that fails. */
  using SigningKeyDerivation = std::function<SigningIdentity( const E2EIdentityKeyExchange&, bool* )>;

  /** @brief Replaces the signing key's derivation; set before start(). */
  inline void setSigningKeyDerivation( SigningKeyDerivation derive ) { m_signingKeyDerivation = std::move( derive ); }

  /**
   * @brief The network password's slow step every NetworkManager this host starts takes: a test makes it fail as the memory or the library would.
   *
   * Never called by the product. It runs on the network thread.
   */
  inline void setMasterKeyDeriverForTesting( NetworkPasswordKeys::MasterKeyDeriver deriver ) { m_masterKeyDeriver = std::move( deriver ); }

  /** @brief What a Bluetooth manager is given for the real peripheral backend: itself, or a wrapper of it. */
  using BluetoothPeripheralWrapper = std::function<BluetoothPeripheralBackendInterface&( BluetoothPeripheralBackendInterface& )>;
  /** @brief The same for the real central backend. */
  using BluetoothCentralWrapper = std::function<BluetoothCentralBackendInterface&( BluetoothCentralBackendInterface& )>;

  /**
   * @brief Puts a test's wrappers between every Bluetooth manager this host starts and its real backends: a platform's behaviour where there is none of it.
   *
   * Never called by the product; before start(). What they return is not
   * owned and must outlive this host; it works on the Bluetooth thread.
   */
  inline void setBluetoothWrappersForTesting( BluetoothPeripheralWrapper wrap_peripheral, BluetoothCentralWrapper wrap_central )
  {
    m_wrapBluetoothPeripheral = std::move( wrap_peripheral );
    m_wrapBluetoothCentral = std::move( wrap_central );
  }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE

  /**
   * @brief Imports an old BeeBEEP 5.x installation: contacts, groups, the missing parts of the local profile, the bridge's records, beehosts.ini.
   *
   * Only once isSavedDataLoaded(): before that a write would reach a
   * closed database and the startup load would then replace what was
   * imported into Core; refused with "database not open yet".
   * Merges: users and groups already known, profile fields already set and
   * an existing beehosts.ini are left alone. **The bridge's records go
   * through LegacyManager when the bridge is running**, so its in-memory
   * directory stays the one writer of beelegacy.db; otherwise this opens
   * beelegacy.db itself for the import and closes it.
   *
   * **The saved chats are imported after the report**: the old
   * `beebeep.dat` (or its backup, by the old client's own rule) is read and
   * cleaned on a worker thread and stored on the database thread as read-only
   * archives; the report names the file (`chatHistoryFilePath`), and
   * ChatArchiveService::importFinished() says what was stored. A large
   * history never holds up the window.
   * **The old download folder only from this machine's own installation**:
   * taken when the `beebeep.ini` found lies in one of the folders this
   * machine's usual places name (setLegacyOwnLocations()), never from a
   * folder handed over by someone else -- a contact's file is downloaded
   * there with no question.
   * @param folder Where to look (the old executable's or data folder); empty searches this machine's usual places.
   */
  [[nodiscard]] LegacyImportReport importLegacyInstallation( const QString& folder = QString() );

  /**
   * @brief The places this machine's own 5.x installation is looked for: LegacyInstallationImporter::defaultLocations() unless set.
   *
   * What importLegacyInstallation() searches with no folder, and what
   * decides whether an installation found is this machine's own. Tests
   * set a fixture's folder; production never calls it.
   * @param locations The places, as LegacyInstallationImporter::candidateDataFolders() reads them.
   */
  void setLegacyOwnLocations( const LegacyInstallationLocations& locations );

  /** @brief The hash of this person's own 5.x installation, which tells it from a colleague's of the same account (LegacyDirectory::setLocalUser()); empty when not known. **Before start().** */
  void setLegacyOwnUserHash( const QString& user_hash );
#endif

signals:
  /**
   * @brief Emitted once the database has finished attempting to open, before the network thread is started.
   * @param opened_successfully False means the network thread will not be started at all.
   * @param open_failure Why it did not open (DatabaseOpenFailure): WrongPassword offers a fresh start (`Core::startFreshDatabase()`); NewerBuild and CannotOpen offer no fresh start. None when opened_successfully is true, and when the open was skipped (the password could not be kept or read: Core already knows).
   */
  void databaseReady( bool opened_successfully, DatabaseOpenFailure open_failure );

  /**
   * @brief Emitted once the network thread has attempted to start listening and broadcasting.
   */
  void networkReady( bool started_successfully );

private slots:
  /** @brief Copies Core's keepalive numbers into m_connectionConfigStore, for the connections built after this. */
  void applyKeepaliveConfig( const KeepaliveConfig& keepalive_config );

private:
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /** @brief The first part of importLegacyInstallation(): the people of the file, each with the uuid the bridge's directory gives, which learns them, with the groups and addresses, in the same call. */
  [[nodiscard]] LegacyImport learnLegacyImport( const LegacyInstallation& installation, bool own_installation );
  /** @return The name shown for every user saved here, by uuid: what the bridge's directory compares its rows with. */
  [[nodiscard]] QHash<QUuid, QString> savedUserNames() const;

  /** @brief The second half of importLegacyInstallation(): the saved chats, built on a worker thread, then stored. */
  void importLegacyChatArchives( const LegacyInstallation& installation, const LegacyImport& import, const QString& saved_chats_file_path );
#endif

  /** @brief Counts the messages due, a batch at a time on the database thread; the total goes to Core::dueMessagesCounted(). */
  void countDueMessages( const QUuid& request_id, const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages, qint64 counted );

  /**
   * @brief Seeds VNumberManager/Core from the database read, then starts the network thread -- in that exact order.
   *
   * **This ordering is the entire guarantee against a duplicate-VNumber
   * race and must never change**: initializeCounter() (seeded with
   * max(max_user_id, max_group_id), since User and Group ids share one
   * counter -- see VNumberManager's own class comment) and
   * loadSavedUsers()/loadSavedGroups() all have to run before
   * startNetworkThread(), since that call is the only thing that makes
   * Core::onIdentityResolutionRequested()/incoming Group snapshots
   * reachable at all (via wireCoreAndNetworkManager() and the network
   * thread's own event loop actually starting) -- a connection resolved
   * before any of the seeding lines run could mint a fresh VNumber that
   * later collides with one this same load was about to seed. The
   * relative order between the user and group loading themselves doesn't
   * matter (see Core::loadSavedGroups()'s own comment) -- only that
   * both finish before startNetworkThread(). Core::loadUnreadCounts()/
   * loadChatIdsWithMessages() are seeded in the same
   * pass, right alongside -- no correctness ordering requirement of their
   * own (nothing about the VNumber counter depends on them), just seeded
   * here for consistency, before anything could plausibly ask Core about
   * either cache.
   *
   * **`persisted_known_addresses` is the one exception to "seed before
   * startNetworkThread()"**: `Core::loadSavedKnownAddresses()` is called
   * *after* `startNetworkThread()` returns, not alongside the others above
   * -- see that method's own doc comment for why (it needs
   * `directConnectRequested()` already wired to a live `NetworkManager`).
   * `persisted_blocked_users` is back in the "before" bucket, alongside
   * users/groups: `Core::loadSavedBlockedUsers()` populates the cache
   * `resolveIncomingPeerIdentity()` checks synchronously for every
   * connection, so it must already be seeded before `startNetworkThread()`
   * makes a single one reachable -- unlike known-address reconnection, it
   * emits nothing toward `NetworkManager`, so it carries none of that
   * method's own "must be wired first" constraint.
   *
   * `LocalNetworks::start()` runs before `startNetworkThread()` too, so
   * the network thread starts with the networks joined.
   *
   * `persisted_group_acceptances` goes to
   * `Core::loadSavedGroupAcceptances()` right after the groups, before
   * `startNetworkThread()`: the snapshot of a group we accepted may be
   * the first message a peer sends.
   *
   * `last_reactions` goes to `Core::loadLastReactions()` beside the last
   * messages, before `Core::savedDataLoaded()`: the chat list's first build
   * compares the two.
   *
   * `persisted_chat_drafts` goes to `Core::loadSavedChatDrafts()` after the
   * users and the groups (a draft whose chat is gone is dropped there) and
   * before `Core::savedDataLoaded()`, so the chat list's first build
   * already shows every "Draft:".
   *
   * `persisted_preset_messages` goes to
   * `PresetMessageList::loadSavedPresetMessages()` right after the drafts:
   * nothing in it names a user or a group, so its place is free.
   *
   * `expired_copies` is what the start's own sweep of the waiting copies
   * failed (DatabaseInterface::expireWaitingCopies(), run right after
   * open(), before anything is read back): `Core::onWaitingCopiesExpired()`
   * announces them, and since the sweep ran first the undelivered
   * messages read back no longer hold them -- a copy given up is never
   * queued again.
   *
   * **Deliberately nothing when the answer is late**: start_generation is
   * the start() that asked; after a stop (the host inactive) or a later
   * start (another generation) the answer is dropped -- a network begun
   * from it would never be stopped, a later start seeded twice.
   */
  void onDatabaseOpened( quint64 start_generation, bool opened_successfully, DatabaseOpenFailure open_failure, VNumber max_user_id, const QList<User>& persisted_users,
                          VNumber max_group_id, const QList<Group>& persisted_groups,
                          const UnreadCounts& unread_counts,
                          const QSet<VNumber>& chat_ids_with_messages,
                          const QSet<QUuid>& written_here_uuids,
                          const QHash<VNumber, ChatMessage>& last_messages,
                          const QHash<VNumber, ChatLastReaction>& last_reactions,
                          const QList<ChatMessage>& undelivered_outgoing_messages,
                          const QList<FileTransferRecord>& persisted_active_file_transfers,
                          const QList<FileTransferRecord>& persisted_pending_file_offers,
                          const QList<KnownAddress>& persisted_known_addresses,
                          const QList<BlockedUser>& persisted_blocked_users,
                          const QList<GroupAcceptance>& persisted_group_acceptances,
                          const QList<PluginOutboxEntry>& persisted_plugin_outbox,
                          const QList<PluginSession>& persisted_plugin_sessions,
                          const QList<ChatDraft>& persisted_chat_drafts,
                          const QList<PresetMessage>& persisted_preset_messages,
                          const QList<ChatMessageReceiptUpdate>& expired_copies );
  /**
   * @brief Hands the network's start to Core, and arms its retry when the cause passes.
   *
   * **Tried again by itself only for the want of memory**
   * (NetworkStartProblem::PasswordKeysMemory): a single-shot timer starts
   * the network again, on its thread, after DialConfig::networkKeysRetryMsecs.
   * Ended by a start that succeeds, by a problem that does not pass, and by
   * stopNetworkThread() -- a stop, or a restart for the password turned off
   * or changed.
   *
   * **An answer of another generation is dropped whole**: a start already
   * posted when the network stopped (a retry whose timer had fired) still
   * runs, and its answer would otherwise be told as the new network's and
   * could arm a retry that starts the running one a second time.
   * @param generation m_networkStartGeneration when the start was posted.
   */
  void onNetworkStarted( bool started_successfully, NetworkStartProblem problem, quint64 generation );
  /** @brief NetworkManager::start(), called on the network thread, its result handed back to onNetworkStarted() on this one. */
  void startOnNetworkThread( NetworkManager* network_manager, quint16 listen_port, quint16 broadcast_port, quint64 generation );
  /** @brief The retry's start: startOnNetworkThread() queued to the network thread; nothing once the network is stopped. */
  void retryNetworkStart();

  /**
   * @brief Reacts to DatabaseTaskRunner's periodic disk-space sweep: reports the state it found to Core::reportLowDiskSpace(), raises a Core notification once writes held are saved again, and re-invokes Core::onChatMessageSaved() for every message the sweep just flushed.
   * @param result What changed this sweep -- see DatabaseFlushResult's own doc comment.
   */
  void onPendingWritesFlushed( const DatabaseFlushResult& result );

  void startNetworkThread();
  void wireCoreAndNetworkManager();

  /**
   * @brief Releases the network thread's own resources (socket, broadcaster, connections) -- the exact block stop()/restartNetworkAndBluetooth() both need.
   *
   * Leaves mp_networkManager/mp_networkThread both Q_NULLPTR, same
   * postcondition as before this was ever running -- startNetworkThread()
   * is always safe to call again afterward, whether from start() or
   * restartNetworkAndBluetooth().
   */
  void stopNetworkThread();

  /**
   * @brief Bluetooth's own counterpart to stopNetworkThread() -- see that method's own doc comment.
   */
  void stopBluetoothThread();

  /**
   * @brief stopBluetoothThread() while everything else goes on: the links say goodbye first, and whoever was reached only over them is offline after (Core::forgetBluetoothPeople()).
   *
   * stop() needs none of it, since Core goes with it; here Core stays, with
   * people online over a thread that is no more.
   */
  void endBluetoothWhileRunning();

  /**
   * @brief Relocates Core's own FileTransferIOWorker onto a dedicated thread -- no wiring performed here, unlike every other worker this class starts.
   *
   * Unlike `NetworkManager`/`DatabaseTaskRunner`, `Core` owns this
   * collaborator directly and already connected itself to it in its own
   * constructor (see `Core::m_fileTransferIOWorker`'s own doc comment) --
   * every one of those connections upgrades itself from direct to queued
   * automatically the moment `moveToThread()` below actually runs, Qt's
   * `AutoConnection` deciding purely from each object's thread affinity at
   * emit time. No dependency on the database/network threads being ready
   * first (pure local file I/O), so this runs immediately, the same
   * reasoning `m_tickManager.startTicks()` already gets in `start()`.
   */
  void startFileTransferIOThread();

  /**
   * @brief Constructs the real BluetoothAdvertiser/BluetoothDiscoverer/BluetoothManager, moves them to their own thread, and wires the latter to Core.
   *
   * Mirrors startNetworkThread() exactly, including being called from
   * onDatabaseOpened()'s own success branch right alongside it (a
   * Bluetooth-discovered peer's identity resolution needs
   * VNumberManager already seeded, exactly like a network one does).
   * Unlike the network thread, starting this thread does not itself make
   * this installation discoverable or start scanning -- BluetoothManager::startSearching()
   * is a separate, deliberately unwired step for now: the thread simply
   * runs, ready for
   * whatever future console/UI action calls it.
   */
  void startBluetoothThread();
  void wireCoreAndBluetoothManager();

  /**
   * @brief Connects Core::userUpdated()/groupUpdated()/chatMessageAdded() to a database save, and Core::chatMessageSaveRequested() to a save-then-report-back round trip.
   *
   * Called once, from the constructor -- never from start() -- since this
   * connects to `this`, which (unlike mp_networkManager, a fresh object
   * every startNetworkThread()) outlives any number of start()/stop()
   * cycles; reconnecting per start() would duplicate the connection and
   * save every change more than once. userUpdated() already fires from
   * every on...MessageReceived() handler (preferences, profile, avatar),
   * including the very first UserPreferences message a
   * newly-connected peer sends -- so even a brand-new peer is persisted
   * almost immediately after connecting. groupUpdated() fires from both
   * Core::createCustomGroup()/addUserToGroup() (a local change) and
   * onGroupMessageReceived() (an incoming one) -- see its own class
   * comment -- so either source saves the same way, no special-casing
   * needed at any of those call sites.
   *
   * **chatMessageSaveRequested() is the one connection here that
   * isn't fire-and-forget**: it exists specifically so
   * Core::onChatMessageReceived() can withhold a ChatMessage's DeliveryAck
   * until its own database row is actually confirmed durable -- see
   * Core::onChatMessageSaved()'s own doc comment for the full
   * reasoning. Its database-thread lambda reports the outcome straight
   * back to Core (`QMetaObject::invokeMethod( &m_core, &Core::onChatMessageSaved, ... )`),
   * not through a ServiceHost-private method first, since nothing at this
   * layer needs deciding from the result.
   *
   * **`chatHistoryRequested()` is the other non-fire-and-forget
   * connection**: a pure read (`DatabaseInterface::loadChatMessages()`)
   * with nothing for Core to decide either, so its database-thread lambda
   * invokes `Core::chatHistoryLoaded()` directly -- a signal is still an
   * ordinary invokable method once compiled, so no dummy pass-through
   * slot is needed on Core's side purely to have something to target.
   *
   * **`chatReadMarkRequested()`** follows chatMessageSaveRequested()'s own
   * hybrid shape: the database marks the messages Read and answers which
   * (`DatabaseInterface::markChatRead()`), and the reply lands on a slot
   * (`Core::onChatMessagesMarkedRead()`), not a signal, since Core still has
   * to announce, send the resulting acknowledgment(s) and update the unread
   * count -- unlike chatHistoryRequested()'s own pure passthrough.
   *
   * **Every other change to a stored message is one operation**:
   * chatMessageReceiptChanged(), chatMessageRecipientsWithdrawn(),
   * chatMessageReactionChanged(), chatMessageReactionPendingChanged(),
   * chatMessageStarredChanged(), chatMessageVoicePlayed() and
   * chatMessageCallLengthWritten() each become
   * one write of what changed -- never the message rewritten, so no write
   * can carry back an older copy's state.
   *
   * **`readCursorCheckRequested()`** reads
   * `DatabaseInterface::loadOwnMessageUuidsAwaitingReadBy()`: our newest
   * messages still waiting for the peer's read, from the recipients' rows
   * alone -- see Core::onReadCursorCheckCompleted()'s own doc comment for
   * why the newest are enough for this particular check.
   */
  void wireCoreAndDatabase();
  /** @brief Gives the backup's export its copy functions: posted to the database and network threads, read when called. */
  void wireBackupExport();

  /**
   * @brief Answers request_id with the page load_page reads in one database task, the page's file transfers first.
   *
   * What chatHistoryRequested() and chatHistoryUntilRequested() share:
   * the page differs, the answer (chatHistoryFileTransfersLoaded(), then
   * chatHistoryLoaded()) does not.
   */
  void answerChatHistory( const QUuid& request_id, const std::function<QList<ChatMessage>( DatabaseInterface* )>& load_page );

  /**
   * @brief Starts a ChatHistorySearch job in Qt's thread pool for request_id, cancelling the one running.
   *
   * **A job, not a thread of ours**: a search may never come, so nothing
   * is kept alive for it; the job opens its own read-only connection and
   * keys its own cipher. Its batches become Core::chatSearchFound(), its
   * end Core::chatSearchFinished() -- both only while request_id is the
   * current search and was not cancelled. With no database running the
   * search finishes at once.
   */
  void startChatSearch( const QUuid& request_id, const ChatHistorySearchInput& input );

  /**
   * @brief Cancels every search job and waits for each to end: once it returns, no job reads the database file.
   *
   * The first thing stop() does with the database -- before it is closed
   * and before a "start fresh" renames the file aside, both of which go
   * through stop().
   */
  void stopChatSearches();

  Core& m_core;
  SecurityManager& m_securityManager;
  SecretStoreInterface& m_secretStore;
  VNumberManager& m_vnumberManager;
  TickManager& m_tickManager;
  QUuid m_localPrivateUuid;
  std::shared_ptr<DatabaseInterface> m_databaseBackend;

  quint16 m_listenPort{ 0 };
  quint16 m_broadcastPort{ 0 };
  QTimer m_networkKeysRetryTimer; /**< Single-shot: see onNetworkStarted(). */
  quint64 m_networkStartGeneration = 0; /**< Bumped by stopNetworkThread(): onNetworkStarted() drops an answer of an earlier one. */
  QList<NetworkAddress> m_initialBlockedAddresses; /**< See start()'s own doc comment -- applied in startNetworkThread(), before NetworkManager ever moves to its own thread. */
  bool m_active = false;
  bool m_bluetoothMayRun = false; /**< From the start's own startBluetoothThread() to stop(): before it the person's switch has nothing to make yet. */
  quint64 m_startGeneration = 0; /**< Counts the start() calls; each database answer carries the one that asked it. */
  bool m_savedDataLoaded = false; /**< See isSavedDataLoaded(). */
  bool m_discoveryEnabled = true; /**< See setDiscoveryEnabled() -- outside the legacy-bridge guard on purpose. */
  DatabaseOpenFailure m_dataRefused = DatabaseOpenFailure::None; /**< See setDataRefused(). */
  QList<HostToContact> m_hostsToContact; /**< See setHostsToContact(). */
  ListedHostsPolicy m_listedHostsPolicy; /**< See setListedHostsPolicy(). */
  SigningKeyDerivation m_signingKeyDerivation = &SigningIdentity::fromE2EIdentity; /**< See setSigningKeyDerivation(). */
  NetworkPasswordKeys::MasterKeyDeriver m_masterKeyDeriver; /**< See setMasterKeyDeriverForTesting(); empty: NetworkManager's own. */
  BluetoothPeripheralWrapper m_wrapBluetoothPeripheral; /**< See setBluetoothWrappersForTesting(); empty: the backend itself. */
  BluetoothCentralWrapper m_wrapBluetoothCentral; /**< See setBluetoothWrappersForTesting(); empty: the backend itself. */
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  bool m_legacyBridgeEnabled = false;
  std::shared_ptr<const LegacyVoiceConverterInterface> mp_legacyVoiceConverter; /**< See setLegacyVoiceConverter(); shared with the pool's jobs, which may outlive a call. */
  /** Every 5.x voice conversion, either way, one at a time and never on the global pool: each holds a note and its WAV at once. Shared with the database thread's jobs that start one; its end waits for the one running. */
  std::shared_ptr<QThreadPool> mp_legacyVoicePool;
  QString m_legacyDatabasePath;       /**< beelegacy.db, set by start(), opened by LegacyManager on the network thread. */
  QByteArray m_legacyDatabasePassword; /**< beebeep.db's password, resolved by start() before any thread starts. */
  QString m_legacyOwnUserHash; /**< See setLegacyOwnUserHash(). */
  std::optional<LegacyInstallationLocations> m_legacyOwnLocations; /**< See setLegacyOwnLocations(); unset: the defaults. */
#endif

  QThread* mp_databaseThread = Q_NULLPTR;
  ThreadHandOff::Mark m_databaseThreadStarted; /**< markStarted() of mp_databaseThread: acquired before the stop posts to it. */
  DatabaseTaskRunner* mp_databaseTaskRunner = Q_NULLPTR;
  QString m_databasePath;        /**< beebeep.db as start() opened it: what a search job opens read-only. */
  QByteArray m_databasePassword; /**< The password start() opened beebeep.db with, for a search job's own cipher. */
  /** Every search job not ended yet, the cancelled ones included -- children of this, deleted when they end or by stopChatSearches(). */
  QHash<QUuid, QFutureWatcher<QList<QUuid>>*> m_chatSearches;
  QUuid m_currentChatSearchId; /**< The one search whose answers still reach Core; null when none. */
  ChatArchiveService m_chatArchiveService; /**< Given mp_databaseTaskRunner while the database thread runs. */
  BackupExport m_backupExport; /**< See backupExport(): its copy functions read mp_databaseTaskRunner and the network manager when called. */
  /** The users whose save waits on the database thread, shared with the queued tasks -- see PendingUserSaves; replaced by every start(). */
  std::shared_ptr<PendingUserSaves> mp_pendingUserSaves = std::make_shared<PendingUserSaves>();

  QThread* mp_networkThread = Q_NULLPTR;
  ThreadHandOff::Mark m_networkThreadStarted; /**< markStarted() of mp_networkThread: acquired before the stop posts to it. */
  /**
   * The keepalive numbers every new ConnectionSocket is built from.
   * **The crossing between two threads**: Core writes them from the main
   * one (beebeep.rc, `--param`, the console's `set_parameter`) and
   * NetworkManager reads a snapshot on its own whenever it builds a
   * socket. This is the production caller ConnectionSocketConfigStore was
   * written for.
   */
  ConnectionSocketConfigStore m_connectionConfigStore;

  NetworkManager* mp_networkManager = Q_NULLPTR;

  /**
   * Core's E2E identity as every link's handshake uses it, built once the
   * database is open; null while there is no identity, which is also what
   * keeps the network and Bluetooth threads down (onDatabaseOpened()).
   * Shared, immutable, by the network and Bluetooth threads.
   */
  std::unique_ptr<E2ELinkStaticKey> mp_linkStaticKey;

  QThread* mp_fileTransferIOThread = Q_NULLPTR;
  ThreadHandOff::Mark m_fileTransferIOThreadStarted; /**< markStarted() of mp_fileTransferIOThread: acquired before the stop posts to it. */

  QThread* mp_bluetoothThread = Q_NULLPTR;
  /** markStarted() of mp_bluetoothThread: acquired before the stop posts to it, and before Core's search request does. */
  ThreadHandOff::Mark m_bluetoothThreadStarted;
  BluetoothAdvertiser* mp_bluetoothAdvertiser = Q_NULLPTR; // parented to mp_bluetoothManager, so deleted along with it
  BluetoothDiscoverer* mp_bluetoothDiscoverer = Q_NULLPTR; // parented to mp_bluetoothManager, so deleted along with it
  BluetoothManager* mp_bluetoothManager = Q_NULLPTR;
  BluetoothAdapterWatch* mp_bluetoothAdapterWatch = Q_NULLPTR; // parented to mp_bluetoothManager, so deleted along with it
};

// Inline Functions
inline bool ServiceHost::isActive() const noexcept { return m_active; }
inline bool ServiceHost::isSavedDataLoaded() const noexcept { return m_savedDataLoaded; }

#endif // MM_SERVICEHOST_H
