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

#include "ServiceHost.h"
#include "ProcessRunId.h"
#include "HandedFutureWatcher.h"
#include "PluginHost.h"
#include "BeepFileCheck.h"
#include "BeepSoundNames.h"
#include "BlueZMtuSource.h"
#include "BluetoothAdapterWatch.h"
#include "BluetoothAdvertiser.h"
#include "BluetoothDefaults.h"
#include "BluetoothDiscoverer.h"
#include "BluetoothLocalDevice.h"
#include "BluetoothManager.h"
#include "ChatHistorySearch.h"
#include "CoreThreadWait.h"
#include "DatabaseInterface.h"
#include "DatabasePasswordStore.h"
#include "FolderAccess.h"
#include "LinkEncryptionRule.h"
#include "Log.h"
#include "LogText.h"
#include "X25519Utils.h"

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyChatArchiveBuilder.h"
  #include "LegacyConnectionSocketConfig.h"
  #include "LegacyDirectory.h"
  #include "LegacyInstallationImporter.h"
  #include "LegacySavedChatsReader.h"
  #include "LegacyManager.h"
  #include "LocalIdentity.h"
#endif

#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QStandardPaths>
#include <QThread>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <new>

namespace
{

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
/**
 * The WAV a 5.x gets for note; empty when there is no converter, no note, or no memory to make it.
 * **The last guard**: a pool's job that throws ends the process, so a std::bad_alloc is caught here and the 5.x refused.
 */
QByteArray legacyWavOf( const LegacyVoiceConverterInterface* converter, const QByteArray& note, const QUuid& message_id )
{
  if( !converter || note.isEmpty() )
    return QByteArray();
  try
  {
    return converter->toLegacyWav( note );
  }
  catch( const std::bad_alloc& )
  {
    qCWarning( lcServiceHost ) << "ServiceHost: no memory to make the WAV of the voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) );
    return QByteArray();
  }
}
#endif

/** A console read of the file transfers answered later than this logs its queue wait and its total: what a burst of writes costs a read. */
constexpr qint64 c_slowDatabaseAnswerMsecs = 1000;

/** How many of our newest messages a reconnect asks a peer about, at most: reads are applied a whole chat at a time, so the newest stand for the rest. */
constexpr int c_readCursorMessagesMax = 50;

/** The budget of the pass that gives freed pages back at a close the person asked for: a long reclaim finishes over the next closes. */
constexpr int c_vacuumAtCloseMaxMs = 1000;

/** The rows a page that reaches a search's match holds beyond it, so the match is not the topmost row of the conversation. */
constexpr int c_searchContextRows = 5;

/** How long a stop waits for the Bluetooth objects to go on their thread and the thread to end: a Bluetooth stack that hangs is left behind, never waited for. */
constexpr int c_bluetoothStopBudgetMsecs = 3000;

/**
 * @brief A mark thread releases once it runs, its event loop's wake made: acquired before a post to it.
 *
 * **Deliberately marked**: the thread makes its wake on its own, behind
 * Qt's locks, and a post from here writes to it. Connected before
 * start(), run directly on the new thread.
 */
ThreadHandOff::Mark markStarted( QThread& thread )
{
  const ThreadHandOff::Mark started;
  QObject::connect( &thread, &QThread::started, &thread, [ started ]() { started.release(); }, Qt::DirectConnection );
  return started;
}

/** @brief The saved addresses' rules in force: Core's dial parameters. */
KnownAddressRetention knownAddressRetentionOf( const DialConfig& dial_config )
{
  return KnownAddressRetention( dial_config.knownAddressNetworksPerUserMax, dial_config.knownAddressMaxAgeDays );
}

/**
 * @brief On the database thread, after messages and their file_transfers rows went: the vault's voice messages and thumbnails nothing refers to any more go too.
 *
 * hasAnyFileTransferReferencingContentHash() is asked only now, after the
 * rows are removed -- before, it would see them and keep every hash.
 * Fails closed: a check that never ran keeps the entry.
 */
void evictUnreferencedContent( DatabaseTaskRunner* task_runner, const QSet<QByteArray>& voice_content_hashes, const QSet<QByteArray>& attachment_content_hashes )
{
  for( const QByteArray& content_hash : voice_content_hashes )
  {
    bool still_referenced = true; // fails closed if the task below never actually runs
    task_runner->executeTask( [ &still_referenced, &content_hash ]( DatabaseInterface* db )
    {
      still_referenced = db->hasAnyFileTransferReferencingContentHash( content_hash );
    } );

    if( !still_referenced )
    {
      task_runner->executeCacheTask( [ content_hash ]( DatabaseCache* cache_db )
      {
        DeleteMeasure measure = cache_db->beginDelete( DeleteTaskLog::Kind::VoiceNote );
        if( !cache_db->removeVaultEntry( content_hash ) )
          qCWarning( lcServiceHost ) << "ServiceHost failed to evict now-unreferenced voice message vault entry" << content_hash.toHex();
        else
          (void)measure.finish( 1 ); // a voice note is hundreds of kilobytes: given back by the task that freed them
      } );
    }
  }

  // A thumbnail is a few kilobytes: no page reclaimed for it alone.
  for( const QByteArray& content_hash : attachment_content_hashes )
  {
    bool still_referenced = true; // fails closed, as above
    task_runner->executeTask( [ &still_referenced, &content_hash ]( DatabaseInterface* db )
    {
      still_referenced = db->hasAnyFileTransferReferencingContentHash( content_hash );
    } );

    if( !still_referenced )
    {
      task_runner->executeCacheTask( [ content_hash ]( DatabaseCache* cache_db )
      {
        if( !cache_db->removeAttachmentThumbnail( content_hash ) )
          qCWarning( lcServiceHost ) << "ServiceHost failed to evict now-unreferenced attachment thumbnail" << content_hash.toHex();
      } );
    }
  }
}

/**
 * @brief On the database thread: deletes the next batch of messages past their time, with what BeeBEEP holds for them.
 *
 * The cascade of "Delete conversation", for the messages of the batch.
 * **The freed pages are not given back here**: that pass, and the WAL's
 * truncate with it, are two syncs whatever the batch's size -- once, when
 * the sweep ends (giveBackAfterSweep()).
 */
MessageRetentionBatch removeDueMessages( DatabaseTaskRunner* task_runner, const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages )
{
  MessageRetentionBatch batch;
  batch.ok = false; // unless the task below runs
  task_runner->executeTask( [ &batch, &sweep, &from, max_messages ]( DatabaseInterface* db )
  {
    batch = db->deleteDueMessages( sweep, from, max_messages );
  } );

  QSet<QByteArray> voice_content_hashes;
  QSet<QByteArray> attachment_content_hashes;
  for( const FileTransferRecord& transfer : std::as_const( batch.transfers ) )
    ( transfer.isVoiceMessage() ? voice_content_hashes : attachment_content_hashes ).insert( transfer.contentHash );
  evictUnreferencedContent( task_runner, voice_content_hashes, attachment_content_hashes );
  return batch;
}

/** @brief On the database thread: a sweep has ended, its freed pages go back and nothing it deleted stays in the WAL. */
void giveBackAfterSweep( DatabaseTaskRunner* task_runner )
{
  task_runner->executeTask( []( DatabaseInterface* db ) { (void)db->reclaimFreedPages( 0 ); } ); // a large rest by passes of their own
}

/**
 * @brief On the database thread: deletes what was kept until BeeBEEP closed.
 * @param budget_msecs No batch begins after it; negative for no limit.
 */
void removeMessagesKeptUntilClose( DatabaseTaskRunner* task_runner, const MessageRetentionSweep& sweep, int max_messages, int budget_msecs )
{
  if( sweep.isEmpty() )
    return;
  QElapsedTimer clock;
  clock.start();
  qsizetype removed = 0;
  MessageRetentionBatch batch;
  batch.isLast = false;
  while( batch.ok && !batch.isLast && ( budget_msecs < 0 || clock.elapsed() < budget_msecs ) )
  {
    batch = removeDueMessages( task_runner, sweep, batch.next, max_messages );
    removed += batch.expiredCount();
  }
  if( removed > 0 )
    giveBackAfterSweep( task_runner );
  qCInfo( lcServiceHost ) << "ServiceHost deleted" << removed << "message(s) kept until BeeBEEP closes, in" << clock.elapsed() << "ms"
                          << ( batch.ok && batch.isLast ? "" : "-- the rest at the next start" );
}

} // namespace

#if !defined( QT_NO_DEBUG )
#include <cstdio>
#include <cstdlib>
#if defined( Q_OS_WIN )
#include <qt_windows.h>
#else
#include <csignal>
#include <unistd.h>
#endif

namespace
{

/**
 * @brief **Testing only, a debug build's**: ends this process as a crash would -- no destructor, no atexit, nothing flushed (Core::dieAfterReceiveCheckpointForTest()).
 *
 * **Not std::_Exit()**: on Windows it goes through ExitProcess(), which
 * runs every DLL's detach (Qt's included) under the loader lock -- not a
 * crash, and it may hang. SIGKILL and TerminateProcess() leave only what
 * already reached the kernel, the state a real crash leaves.
 */
[[noreturn]] void terminateAbruptlyForTest()
{
#if defined( Q_OS_WIN )
  ::TerminateProcess( ::GetCurrentProcess(), 137 );
#else
  ::kill( ::getpid(), SIGKILL );
#endif
  std::abort(); // never reached: both calls end the process before returning
}

} // namespace
#endif

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
namespace
{

/**
 * @brief What the bridge tells an old BeeBEEP 5.x peer about this host.
 *
 * **The OS account and domain are sent only when they are this host's
 * identity** (LocalIdentity::accountToAnnounce(), the rule the native
 * UserPreferences follows too): an identity from a stored fallback or
 * `--identity-seed` sends none, and the old side falls back to the
 * nickname and the user hash (the uuid as text, stable for life).
 */
LegacyConnectionSocketConfig legacyConnectionConfig( const Core& core, const QUuid& local_private_uuid )
{
  const User& local_user = core.userManager().localUser();
  // The account and domain the uuid was derived from, never the live
  // detection; the host name is today's.
  LocalIdentity::OsAccountInfo seed = core.localIdentitySeed();
  seed.hostName = LocalIdentity::detectOsAccount().hostName;
  const LocalIdentity::OsAccountInfo os_account = LocalIdentity::accountToAnnounce( seed, local_private_uuid, core.legacyBridgeEnabled() );

  LegacyConnectionSocketConfig config;
  config.localHello.nickname = local_user.profile().displayName();
  config.localHello.color = local_user.profile().color();
  config.localHello.status = 1;
  config.localHello.accountName = os_account.accountName;
  config.localHello.domainName = os_account.domainName;
  config.localHello.hostName = os_account.hostName;
  config.localHello.appVersion = local_user.systemInfo().appVersion();
  config.localHello.qtVersion = QString::fromLatin1( qVersion() );
  config.localCircles = core.circles();
  config.localHello.workgroups = LegacyCodec::workgroupsFromCircles( config.localCircles );
  // An old peer lists this back in group member records, and 5.9.1 recognizes
  // it as this user. An old user hash is 64 hex digits, so a uuid here is
  // unambiguous without needing a marker of its own.
  config.localHello.userHash = local_private_uuid.toString( QUuid::WithoutBraces );
  config.localUuid = local_private_uuid;
  if( core.hasNetworkPassword() )
    config.networkPassword = QString::fromUtf8( core.networkPassword() );
  return config;
}

} // anonymous namespace
#endif

ServiceHost::ServiceHost( Core& core, SecurityManager& security_manager, SecretStoreInterface& secret_store,
                           VNumberManager& vnumber_manager, TickManager& tick_manager, const QUuid& local_private_uuid,
                           std::shared_ptr<DatabaseInterface> database_backend, QObject* parent )
  : QObject( parent )
  , m_core( core )
  , m_securityManager( security_manager )
  , m_secretStore( secret_store )
  , m_vnumberManager( vnumber_manager )
  , m_tickManager( tick_manager )
  , m_localPrivateUuid( local_private_uuid )
  , m_databaseBackend( std::move( database_backend ) )
{
  setObjectName( "ServiceHost" );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  mp_legacyVoicePool = std::make_shared<QThreadPool>();
  mp_legacyVoicePool->setObjectName( QStringLiteral( "LegacyVoicePool" ) );
  mp_legacyVoicePool->setMaxThreadCount( 1 );
#endif

  m_networkKeysRetryTimer.setSingleShot( true );
  connect( &m_networkKeysRetryTimer, &QTimer::timeout, this, &ServiceHost::retryNetworkStart );

  // Core's outbox-draining tick doesn't depend on the network thread
  // existing yet (it's a no-op while nothing is queued), so this is wired
  // immediately rather than deferred to startNetworkThread() like
  // NetworkManager's own tick connection has to be.
  connect( &m_tickManager, &TickManager::tickEvent, &m_core, &Core::onTickEvent );

  connect( &m_core, &Core::bluetoothUseChanged, this, [ this ]( bool used )
  {
    if( !used )
      endBluetoothWhileRunning();
    else if( m_bluetoothMayRun )
      startBluetoothThread();
  } );

  // Wired once here, like the tick connection above -- never in start(),
  // since unlike mp_networkManager (a fresh object recreated by every
  // startNetworkThread()), this connects to `this`, which outlives any
  // number of start()/stop() cycles; reconnecting on every start() would
  // stack up duplicate connections and save each updated user more than
  // once per change.
  wireCoreAndDatabase();
  wireBackupExport();
}

ServiceHost::~ServiceHost()
{
  stop( StopReason::SessionEnd ); // a teardown nobody asked for by name: close, no housekeeping
}

quint16 ServiceHost::listenPort() const noexcept
{
  return mp_networkManager ? mp_networkManager->listenPort() : 0;
}

bool ServiceHost::start( const QString& database_path, quint16 listen_port, quint16 broadcast_port,
                          const QList<NetworkAddress>& initial_blocked_addresses )
{
  if( m_active )
    return false;

  m_listenPort = listen_port;
  m_broadcastPort = broadcast_port;
  m_initialBlockedAddresses = initial_blocked_addresses;
  m_active = true;
  const quint64 start_generation = ++m_startGeneration; // the database's answer names its start
  m_core.reportCacheUnavailable( false ); // an earlier start's verdict says nothing of this one's

  // A soft pre-flight check, not a hard abort: a genuinely unwritable data
  // folder (permission denied, a read-only remount, a stale network share)
  // still surfaces the normal way below -- DatabaseInterface::open()
  // failing and databaseReady(false) firing -- this only makes sure the
  // reason is loud and visible up front rather than discovered cold from
  // a bare "failed to open" a moment later.
  const QString data_folder = QFileInfo( database_path ).absolutePath();
  const bool data_folder_writable = database_path == QStringLiteral( ":memory:" ) || FolderAccess::isWritable( data_folder );
  if( !data_folder_writable )
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "data folder is not accessible/writable:" << qPrintable( LogText::ownPath( data_folder ) );
  m_core.reportDataFolderWritable( data_folder, data_folder_writable );
  m_core.checkSettingsFileWritable(); // silent beside the folder's own state
  m_core.refreshSetAsideEntries(); // what an earlier start or a Start fresh just set aside

  qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "starting: database thread first, network thread once it reports ready";

  // Core's outbox drain doesn't depend on the network thread existing yet
  // (see the constructor's own comment on that connection), so the shared
  // heartbeat starts unconditionally here rather than waiting on
  // onNetworkStarted() -- consumers that do need the network thread
  // (NetworkManager::onTickEvent) aren't wired until startNetworkThread()
  // regardless, so an early tick before then simply has nothing to reach.
  m_tickManager.startTicks();
  startFileTransferIOThread();

  mp_databaseThread = new QThread( this );
  mp_databaseThread->setObjectName( "DatabaseThread" );

  mp_databaseTaskRunner = new DatabaseTaskRunner( m_databaseBackend );
  mp_databaseTaskRunner->setBackendOpened( false ); // until this start's open says so: nothing posted before reaches the file
  mp_databaseTaskRunner->moveToThread( mp_databaseThread );
  const DatabaseConfig& database_config = m_core.databaseConfig(); // later changes arrive by databaseConfigChanged()
  mp_databaseTaskRunner->setWriteBatching( database_config.databaseBatchWrites != 0, database_config.databaseBatchMaxWrites );
  mp_databaseTaskRunner->setSlowTaskLogMsecs( database_config.databaseSlowTaskLogMsecs );
  mp_databaseTaskRunner->setDeleteLogMsecs( database_config.deleteLogMsecs );
  m_chatArchiveService.setTaskRunner( mp_databaseTaskRunner );
  // Fresh with every database thread: a save task lost with the last one must not pin its user's entry.
  mp_pendingUserSaves = std::make_shared<PendingUserSaves>();

  // AutoConnection marshals this onto the database thread once
  // mp_databaseTaskRunner has actually moved there -- same precedent as
  // mp_networkManager's own tick connection a little further down in
  // startNetworkThread(). Re-wired fresh every start(), since
  // mp_databaseTaskRunner itself is a fresh object each time.
  connect( &m_tickManager, &TickManager::tickEvent, mp_databaseTaskRunner, &DatabaseTaskRunner::onTickEvent );
  connect( mp_databaseTaskRunner, &DatabaseTaskRunner::pendingWritesFlushed, this, &ServiceHost::onPendingWritesFlushed );

  // Resolved here, on the caller's (main) thread, before the database
  // thread even starts: a store backed by the OS keyring may run a real
  // D-Bus round trip via its own private QEventLoop, which is safest kept
  // off the database thread entirely. Captured by value into the
  // task below, exactly like database_path already is.
  // A password that could not be saved -- the person's own, refused earlier
  // in this run, or a fresh one refused now -- opens nothing: a database
  // under it would be lost at the next start. The open below is skipped,
  // and the database reported unavailable like any other failed open.
  // **Deliberately the same for a password the keyring would not give**: an
  // empty one would fail the open as a wrong password, and the recovery
  // screen would offer to throw intact data away.
  bool database_password_unsaved = m_core.isDatabasePasswordUnsaved();
  bool database_password_unreadable = m_core.isDatabasePasswordUnreadable();
  const DatabaseOpenFailure data_refused = m_dataRefused; // no password is asked of the store (it refuses every read), no banner of its own
  const bool data_newer = data_refused != DatabaseOpenFailure::None;
  const QByteArray database_password = database_password_unsaved || database_password_unreadable || data_newer
    ? QByteArray()
    : DatabasePasswordStore::loadOrCreate( m_secretStore, m_localPrivateUuid, &database_password_unsaved, &database_password_unreadable );
  if( database_password_unsaved )
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "the database password could not be saved; the database is not opened";
    m_core.reportDatabasePasswordUnsaved( data_folder );
  }
  else if( database_password_unreadable )
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "the database password could not be read from the secret store; the database is not opened";
    m_core.reportDatabasePasswordUnreadable( data_folder );
  }
  if( data_newer )
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "the data folder holds what this build cannot read without harm; the database is not opened";
  const bool database_left_closed = database_password_unsaved || database_password_unreadable || data_newer;
  m_databasePath = database_path;
  m_databasePassword = database_password;

  // Same folder, same password as beebeep.db, own file: voice messages
  // persist here rather than in beebeep.db itself or the OS
  // Downloads/Documents folder every other attachment uses.
  const QString cache_database_path = database_path == QStringLiteral( ":memory:" )
    ? QStringLiteral( ":memory:" )
    : data_folder + QStringLiteral( "/beecache.db" );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // Kept for startNetworkThread(): LegacyManager opens beelegacy.db on the
  // network thread, same folder and password.
  m_legacyDatabasePath = database_path == QStringLiteral( ":memory:" )
    ? QStringLiteral( ":memory:" )
    : data_folder + QStringLiteral( "/beelegacy.db" );
  m_legacyDatabasePassword = database_password;
#endif

  // The saved addresses are pruned before they are read, under the rules
  // and the clock of the main thread, taken now: Core has read `[Scaling]`.
  const KnownAddressRetention known_address_retention = knownAddressRetentionOf( m_core.dialConfig() );
  const QDateTime known_address_now = m_core.clockGuard().nowUtc();
  // So is the waiting copies' term, against the active day Core keeps.
  const int today_active_day = m_core.activeDayCalendar().today();
  const int copy_term_active_days = m_core.databaseConfig().queuedCopyMaxActiveDays;
  const int mark_term_active_days = m_core.databaseConfig().deletedMessageMarkActiveDays;
  // What was kept until BeeBEEP closed and is still here -- a crash, a
  // shutdown that left no time -- goes before anything is read back.
  const MessageRetentionSweep kept_until_close = m_core.messageRetentionSweep( MessageRetention::Moment::Closed );
  const int sweep_batch_rows = m_core.databaseConfig().keepMessagesBatchRows;
  const bool synchronous_normal = m_core.databaseConfig().databaseSynchronousNormal != 0;
  const bool deletes_securely = m_core.deletesSecurely(); // later changes arrive by secureDeleteChanged()

  DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
  const QString host_name = objectName(); // read here, never from the database thread
  connect( mp_databaseThread, &QThread::started, task_runner, [ this, task_runner, host_name, database_path, database_password, database_left_closed, data_refused,
                                                                cache_database_path, known_address_retention, known_address_now, today_active_day,
                                                                copy_term_active_days, mark_term_active_days, synchronous_normal, deletes_securely, start_generation,
                                                                kept_until_close, sweep_batch_rows ]()
  {
    // Runs on the database thread from here on.
    // The open and the housekeeping that must precede every read back:
    // the saved addresses pruned, the copies past their term given up (a
    // copy given up here is neither queued again nor shown waiting in a
    // chat's last message), the voice and attachment hashes the transfers
    // still name.
    bool opened = false;
    QList<ChatMessageReceiptUpdate> expired_copies;
    QSet<QByteArray> vault_hashes_still_named;
    QSet<QByteArray> attachment_hashes_still_named;
    const DatabaseConfig hold_config = m_core.databaseConfig();
    task_runner->executeLifecycleTask( [ task_runner, &opened, database_path, database_password, database_left_closed, deletes_securely, hold_config ]( DatabaseInterface* db )
    {
      db->setSecureDelete( deletes_securely ); // kept for the open: one PRAGMA, nothing more at start
      db->setLowDiskHoldBounds( hold_config.lowDiskHoldOwnMax, hold_config.lowDiskHoldPerSender );
      opened = !database_left_closed && db->open( database_path, database_password );
      task_runner->setBackendOpened( opened ); // the one test every later task and write passes
    } );

    // beecache.db only beside a beebeep.db this start opened (a cache task
    // is skipped otherwise). Its verdict reaches Core before the database's
    // own answer: one that does not open is a state the person is told --
    // the messages work, the voice notes and the previews cannot be kept.
    task_runner->executeCacheTask( [ this, cache_database_path, database_password, deletes_securely, start_generation ]( DatabaseCache* cache_db )
    {
      cache_db->setSecureDelete( deletes_securely );
      const bool cache_opened = cache_db->open( cache_database_path, database_password );
      if( !cache_opened )
        qCWarning( lcServiceHost ) << "ServiceHost failed to open beecache.db at" << LogText::ownPath( cache_database_path );
      QMetaObject::invokeMethod( this, [ this, cache_opened, start_generation ]()
      {
        if( m_active && start_generation == m_startGeneration )
          m_core.reportCacheUnavailable( !cache_opened );
      }, Qt::QueuedConnection );
    } );

    task_runner->executeTask( [ &opened, &expired_copies, known_address_retention,
                                known_address_now, today_active_day, copy_term_active_days, mark_term_active_days, synchronous_normal ]( DatabaseInterface* db )
    {
      if( opened && synchronous_normal )
        db->setSynchronousNormal( true );
      if( opened )
      {
        db->pruneKnownAddresses( known_address_retention, known_address_now );
        expired_copies = db->expireWaitingCopies( today_active_day, copy_term_active_days );
        static_cast<void>( db->expireOwedActs( today_active_day, copy_term_active_days ) ); // given up before anything is read back: none of it reaches memory
        static_cast<void>( db->expireDeletedMessageMarks( today_active_day, mark_term_active_days ) );
      }
    } );
    if( opened )
      removeMessagesKeptUntilClose( task_runner, kept_until_close, sweep_batch_rows, -1 );

    task_runner->executeTask( [ opened, &vault_hashes_still_named, &attachment_hashes_still_named ]( DatabaseInterface* db )
    {
      if( opened )
      {
        vault_hashes_still_named = db->loadVaultContentHashes();
        attachment_hashes_still_named = db->loadAttachmentContentHashes();
      }
    } );

    // The vault's orphans, once per start: a row no transfer names any
    // more is reached by nothing (a crash between the vault write and the
    // transfer's row, an eviction that failed) and would stay for ever.
    // The pictures' thumbnails the same way, from the other rows' hashes.
    if( opened )
    {
      task_runner->executeCacheTask( [ &vault_hashes_still_named, &attachment_hashes_still_named, host_name ]( DatabaseCache* cache_db )
      {
        DeleteMeasure measure = cache_db->beginDelete( DeleteTaskLog::Kind::VaultSweep );
        const int removed = cache_db->removeVaultEntriesExcept( vault_hashes_still_named );
        if( removed > 0 )
          qCDebug( lcServiceHost ) << qPrintable( host_name ) << "removed" << removed << "voice message(s) from the vault that no transfer names any more";
        const int removed_thumbnails = cache_db->removeAttachmentThumbnailsExcept( attachment_hashes_still_named );
        if( removed_thumbnails > 0 )
          qCDebug( lcServiceHost ) << qPrintable( host_name ) << "removed" << removed_thumbnails << "attachment thumbnail(s) that no transfer names any more";
        if( removed > 0 || removed_thumbnails > 0 )
          (void)measure.finish( removed + removed_thumbnails );
      } );
    }

    task_runner->executeLifecycleTask( [ this, opened, database_left_closed, data_refused, expired_copies, start_generation ]( DatabaseInterface* db )
    {
      // Never opened this time: an earlier open's verdict says nothing.
      DatabaseOpenFailure open_failure = data_refused != DatabaseOpenFailure::None ? data_refused
                                         : opened || database_left_closed ? DatabaseOpenFailure::None : db->lastOpenFailure();
      if( !opened && !database_left_closed && open_failure == DatabaseOpenFailure::None )
        open_failure = DatabaseOpenFailure::CannotOpen; // a failed open always says something
      // Read the seeding data on this same database-thread pass, right
      // after open() -- skipped on failure, since onDatabaseOpened() bails
      // out before touching any of it when opened_successfully is false.
      const VNumber max_user_id = opened ? db->maxUserId() : ID_START;
      const QList<User> persisted_users = opened ? db->loadUsers() : QList<User>();
      const VNumber max_group_id = opened ? db->maxGroupId() : ID_START;
      const QList<Group> persisted_groups = opened ? db->loadGroups() : QList<Group>();
      const UnreadCounts unread_counts = opened ? db->loadUnreadMessageCounts() : UnreadCounts();
      const QSet<VNumber> chat_ids_with_messages = opened ? db->loadChatIdsWithMessages() : QSet<VNumber>();
      const QSet<QUuid> written_here_uuids = opened ? db->loadWrittenHereMessageUuids() : QSet<QUuid>();
      const QHash<VNumber, ChatMessage> last_messages = opened ? db->loadLastMessagePerChat() : QHash<VNumber, ChatMessage>();
      const QHash<VNumber, ChatLastReaction> last_reactions = opened ? db->loadLastReactionPerChat() : QHash<VNumber, ChatLastReaction>();
      const QList<ChatMessage> undelivered_outgoing_messages = opened ? db->loadUndeliveredOutgoingChatMessages() : QList<ChatMessage>();
      const QList<FileTransferRecord> persisted_active_file_transfers = opened ? db->loadActiveFileTransfers() : QList<FileTransferRecord>();
      const QList<FileTransferRecord> persisted_pending_file_offers = opened ? db->loadPendingIncomingFileOffers() : QList<FileTransferRecord>();
      const QList<KnownAddress> persisted_known_addresses = opened ? db->loadKnownAddresses() : QList<KnownAddress>();
      const QList<BlockedUser> persisted_blocked_users = opened ? db->loadBlockedUsers() : QList<BlockedUser>();
      const QList<GroupAcceptance> persisted_group_acceptances = opened ? db->loadGroupAcceptances() : QList<GroupAcceptance>();
      const QList<PluginOutboxEntry> persisted_plugin_outbox = opened ? db->loadPluginOutbox() : QList<PluginOutboxEntry>();
      const QList<PluginSession> persisted_plugin_sessions = opened ? db->loadPluginSessions() : QList<PluginSession>();
      const QList<ChatDraft> persisted_chat_drafts = opened ? db->loadChatDrafts() : QList<ChatDraft>();
      const QList<PresetMessage> persisted_preset_messages = opened ? db->loadPresetMessages() : QList<PresetMessage>();
      QMetaObject::invokeMethod( this, &ServiceHost::onDatabaseOpened, Qt::QueuedConnection,
                                  start_generation, opened, open_failure, max_user_id, persisted_users, max_group_id, persisted_groups,
                                  unread_counts, chat_ids_with_messages, written_here_uuids, last_messages, last_reactions, undelivered_outgoing_messages,
                                  persisted_active_file_transfers, persisted_pending_file_offers,
                                  persisted_known_addresses, persisted_blocked_users,
                                  persisted_group_acceptances, persisted_plugin_outbox, persisted_plugin_sessions,
                                  persisted_chat_drafts, persisted_preset_messages, expired_copies );
    } );
  } );

  m_databaseThreadStarted = markStarted( *mp_databaseThread );
  mp_databaseThread->start();
  return true;
}

void ServiceHost::onDatabaseOpened( quint64 start_generation, bool opened_successfully, DatabaseOpenFailure open_failure, VNumber max_user_id, const QList<User>& persisted_users,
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
                                     const QList<ChatMessageReceiptUpdate>& expired_copies )
{
  // Stopped meanwhile -- the session ended during the start -- or stopped and started again (a data folder switched, a
  // database password retried): the answer of an earlier start starts nothing, or a network begun now would never be
  // stopped, or this start would be seeded twice.
  if( !m_active || start_generation != m_startGeneration )
  {
    qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "the database answered start" << start_generation << "after a stop: nothing started";
    return;
  }
  emit databaseReady( opened_successfully, open_failure );

  if( !opened_successfully )
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "database failed to open"
                                << ( open_failure == DatabaseOpenFailure::WrongPassword ? "(wrong password)"
                                     : open_failure == DatabaseOpenFailure::NewerBuild ? "(written by a newer build)"
                                     : open_failure == DatabaseOpenFailure::CannotOpen ? "(cannot be opened here)"
                                     : open_failure == DatabaseOpenFailure::KeyMissing ? "(the secrets do not open with this computer's key)"
                                     : open_failure == DatabaseOpenFailure::RestorePending ? "(a backup waits to be restored over it)" : "(left closed)" )
                                << "; network services will not start";
    return;
  }

  // Order matters -- see this method's own doc comment in ServiceHost.h.
  // User and Group ids share one VNumberManager counter (see its own class
  // comment), so seeding takes the max of both, not each independently.
  const VNumber max_id = std::max( max_user_id, max_group_id );
  m_vnumberManager.initializeCounter( max_id );
  m_core.loadSavedUsers( persisted_users );
  m_core.loadSavedGroups( persisted_groups );
  m_chatArchiveService.refresh(); // beecache.db opened just before beebeep.db, on the same pass
  m_core.loadSavedGroupAcceptances( persisted_group_acceptances ); // beside the groups: a snapshot arriving at once must find them
  m_core.loadSavedPluginOutbox( persisted_plugin_outbox ); // the Durable plugin messages awaiting their receipt
  m_core.loadSavedPluginSessions( persisted_plugin_sessions ); // after the users: the records name participants
  m_core.loadSavedChatDrafts( persisted_chat_drafts ); // after the users and groups: a draft whose chat is gone is dropped
  m_core.presetMessages().loadSavedPresetMessages( persisted_preset_messages );
  m_core.loadUnreadCounts( unread_counts );
  m_core.loadChatIdsWithMessages( chat_ids_with_messages );
  m_core.loadWrittenHereMessageUuids( written_here_uuids ); // before anything can be reacted to or quoted
  m_core.loadLastMessages( last_messages );
  m_core.loadLastReactions( last_reactions ); // beside the last messages: the chat list's first build compares the two
  m_savedDataLoaded = true;

  // Nothing above emits anything a UI model could react to -- see
  // Core::savedDataLoaded()'s own doc comment for why that silence is a
  // problem. Emitted here, once every one of the loads a UI model
  // actually reads from is applied, not folded into any single one of
  // them above (order between those five is otherwise free to change
  // without this needing to move).
  emit m_core.savedDataLoaded();

  m_core.loadPersistedActiveFileTransfers( persisted_active_file_transfers );
  m_core.loadPersistedPendingFileOffers( persisted_pending_file_offers );
  // Needs users/groups already loaded (recipients are resolved against
  // UserManager) and must precede startNetworkThread(), so the very first
  // drain after a peer reconnects already finds these queued.
  m_core.loadUndeliveredOutgoingChatMessages( undelivered_outgoing_messages );
  m_core.onWaitingCopiesExpired( expired_copies ); // what the start's sweep gave up: announced, nothing in memory to drop
  // Before startNetworkThread(): resolveIncomingPeerIdentity() must already
  // see every previously blocked peer the moment a connection becomes
  // possible -- see this method's own doc comment in ServiceHost.h.
  m_core.loadSavedBlockedUsers( persisted_blocked_users );
  m_core.sweepDueMessages(); // after everything is in memory: what goes is told to what was loaded
  // The first look at the networks joined, before startNetworkThread() -- see onDatabaseOpened()'s own doc comment in ServiceHost.h.
  m_core.localNetworks().start();

  // No identity, no network (Core::reportIdentityAvailability()): a link
  // proves its uuid with the static key, and a key made up for this run
  // would be a key change at every peer. The database opened, so the saved
  // chats above stay readable.
  // A keypair that is there but corrupt (a truncated key, a public half
  // that is not its own) would fail every link: the same refusal.
  const E2EIdentityKeyExchange* e2e_identity = m_core.e2eIdentity();
  mp_linkStaticKey.reset(); // rebuilt at every start: nothing reads it while the network is down
  QByteArray derived_public_key;
  if( e2e_identity == nullptr || !X25519Utils::publicKeyFromPrivateKey( e2e_identity->privateKey(), derived_public_key )
      || derived_public_key != e2e_identity->publicKey() )
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "this installation's E2E identity could not be read; network services will not start";
    m_core.reportIdentityAvailability( true );
    return;
  }
  // **Deliberately the same refusal for a signing key that cannot be made** (a crypto library refusing Ed25519):
  // a node that announces nothing is unreachable on the LAN, and a network up and silent looks like no peers.
  bool signing_key_ok = false;
  static_cast<void>( m_signingKeyDerivation( *e2e_identity, &signing_key_ok ) );
  if( !signing_key_ok )
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "no signing key could be derived from the E2E identity; network services will not start";
    m_core.reportIdentityAvailability( true );
    return;
  }
  mp_linkStaticKey = std::make_unique<E2ELinkStaticKey>( *e2e_identity );
  m_core.reportIdentityAvailability( false );

  qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "database ready; starting network thread";
  startNetworkThread();

  // Strictly after startNetworkThread(): directConnectRequested() must
  // already be wired to a live NetworkManager, or every emission below is
  // simply lost -- see Core::loadSavedKnownAddresses()'s own doc comment.
  m_core.loadSavedKnownAddresses( persisted_known_addresses );

  startBluetoothThread();
}

void ServiceHost::startFileTransferIOThread()
{
  mp_fileTransferIOThread = new QThread( this );
  mp_fileTransferIOThread->setObjectName( "FileTransferIOThread" );
  m_core.fileTransferIOWorker().moveToThread( mp_fileTransferIOThread );
  m_fileTransferIOThreadStarted = markStarted( *mp_fileTransferIOThread );
  mp_fileTransferIOThread->start();
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void ServiceHost::setLegacyOwnLocations( const LegacyInstallationLocations& locations )
{
  m_legacyOwnLocations = locations;
}

LegacyImportReport ServiceHost::importLegacyInstallation( const QString& folder )
{
  LegacyImportReport report;
  if( !m_active || !mp_databaseTaskRunner )
  {
    report.error = QStringLiteral( "not started" );
    return report;
  }
  if( !m_savedDataLoaded )
  {
    report.error = QStringLiteral( "database not open yet" );
    return report;
  }

  const LegacyInstallationLocations own_locations = m_legacyOwnLocations.value_or( LegacyInstallationImporter::defaultLocations() );
  LegacyInstallationLocations locations = own_locations;
  if( !folder.isEmpty() )
    locations = LegacyInstallationImporter::locationsForFolder( folder, own_locations );
  const LegacySettingsSource source = LegacyInstallationImporter::findSettings( locations );
  if( !source.isFound() )
  {
    report.error = QStringLiteral( "no old BeeBEEP installation found" );
    return report;
  }

  bool read_ok = false;
  const LegacyInstallation installation = LegacyInstallationImporter::read( source, locations, &read_ok );
  if( !read_ok )
  {
    report.error = QStringLiteral( "could not read %1" ).arg( source.settingsFilePath );
    return report;
  }
  report.found = true;
  report.settingsFilePath = source.settingsFilePath;
  report.programVersion = installation.programVersion;

  // **This machine's own installation**: the beebeep.ini found lies in one of
  // the folders its usual places name, whoever named the folder. Only then
  // the old download folder, the contacts' other fields and the profile
  // beyond its name come over; a folder handed over by someone else gives
  // the cleaned names. Settings in the system store are this user's own,
  // whatever folder led to them.
  const QString found_folder = QDir::cleanPath( source.dataFolderPath );
  const bool own_installation = source.inSystemStore || LegacyInstallationImporter::candidateDataFolders( own_locations ).contains( found_folder );
  const LegacyImport import = learnLegacyImport( installation, own_installation );
  report.usersAdded = m_core.importLegacyUsers( import.users );
  report.usersAlreadyKnown = import.users.size() - report.usersAdded;
  report.contactsMerged = import.contactsMerged;
  report.groupsAdded = m_core.importLegacyGroups( import.groups );
  report.groupsAlreadyKnown = import.groups.size() - report.groupsAdded;
  report.refusedGroups = import.directoryGroups.size() - import.groups.size();
  report.profileUpdated = m_core.importLegacyLocalProfile( import.localProfile, import.localAvatarPng );

  // The circles only where none are set here yet, by the user or the rc;
  // otherwise the old workgroups are named as left out.
  report.workgroupsLeftOut = import.workgroupsLeftOut;
  if( m_core.importLegacyCircles( import.circles ) )
    report.circlesImported = import.circles.texts();
  else
    report.workgroupsLeftOut += import.circles.texts();
  report.circlesShortened = import.circlesShortened;
  report.circlesRefused = import.circlesRefused;
  report.groupUsersByCircle = import.groupUsersByCircle;

  // The old download folder, when it still exists and is not the system one
  // anyway -- never over a folder the user already chose here. **Only
  // from this machine's own installation** (found in its usual places,
  // whoever named the folder): a folder handed over by someone else must
  // not choose where a contact's files land without a question.
  const QString system_downloads = locations.downloadsFolder.isEmpty() ? QStandardPaths::writableLocation( QStandardPaths::DownloadLocation )
                                                                        : locations.downloadsFolder;
  const QString old_download_folder = own_installation ? LegacyInstallationImporter::downloadFolderToImport( installation.downloadFolderPath, system_downloads )
                                                       : QString();
  if( !old_download_folder.isEmpty() && m_core.isDownloadFolderDefault() && m_core.setDownloadFolder( old_download_folder ) )
    report.downloadFolderImported = old_download_folder;

  // The sound of a new message, only one the person chose in 5.x: 5.x writes
  // its own beep.wav's path even when nobody chose, so that one stays
  // BeeBEEP's (its louder successor), never "beebeep5". Only from this
  // machine's own installation, and only while nothing was chosen here.
  if( own_installation && !installation.beepFilePath.isEmpty() && m_core.beepSound() == BeepSoundNames::c_beeBeep )
  {
    QFile beep_file( installation.beepFilePath );
    const QByteArray beep_bytes = beep_file.open( QIODevice::ReadOnly ) ? beep_file.read( BeepFileCheck::c_largestBytes + 1 ) : QByteArray();
    QString beep_refusal;
    if( beep_bytes.isEmpty() || BeepFileCheck::isBeeBeep5Beep( beep_bytes ) )
      qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "5.x played its own beep (or its file is gone): the sound of a new message stays BeeBEEP's";
    else if( m_core.setOwnBeepFile( installation.beepFilePath, &beep_refusal ) )
      qCInfo( lcServiceHost ) << qPrintable( objectName() ) << "took 5.x's own sound of a new message";
    else
      qCInfo( lcServiceHost ) << qPrintable( objectName() ) << "left 5.x's sound of a new message:" << beep_refusal;
  }

  // The preset messages, merged after the ones here.
  report.presetMessagesAdded = m_core.presetMessages().appendImported( installation.presetMessages, &report.presetMessagesAlreadyKnown,
                                                                      &report.presetMessagesLeftOut );

  // beehosts.ini lives next to beebeep.db; an existing one is the user's own.
  if( !import.beehostsFilePath.isEmpty() && m_legacyDatabasePath != QStringLiteral( ":memory:" ) && !m_legacyDatabasePath.isEmpty() )
  {
    const QString target = QFileInfo( m_legacyDatabasePath ).absolutePath() + QStringLiteral( "/beehosts.ini" );
    report.beehostsCopied = !QFileInfo::exists( target ) && QFile::copy( import.beehostsFilePath, target );
  }

  // The saved chats, as read-only archives: read and cleaned on a worker
  // thread, stored on the database thread; ChatArchiveService says the rest.
  const QString backup_folder = installation.backupFolderPath.isEmpty() ? installation.dataFolderPath : installation.backupFolderPath;
  report.chatHistoryFilePath = LegacySavedChatsReader::chooseFile( installation.dataFolderPath + QStringLiteral( "/beebeep.dat" ),
                                                                    backup_folder + QStringLiteral( "/beebeep.bak" ) );
  if( !report.chatHistoryFilePath.isEmpty() )
    importLegacyChatArchives( installation, import, report.chatHistoryFilePath );

  qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "imported the old installation" << LogText::ownPath( source.settingsFilePath ) << "-- users added" << report.usersAdded
                           << "already known" << report.usersAlreadyKnown << "the same installation twice" << report.contactsMerged.size()
                           << "groups added" << report.groupsAdded << "refused groups" << report.refusedGroups
                           << "profile updated" << report.profileUpdated << "beehosts copied" << report.beehostsCopied
                           << "circles" << report.circlesImported << "workgroups left out" << report.workgroupsLeftOut
                           << "preset messages added" << report.presetMessagesAdded;
  return report;
}

LegacyImport ServiceHost::learnLegacyImport( const LegacyInstallation& installation, bool own_installation )
{
  LegacyImport import;
  const auto learn = [ this, &installation, own_installation, &import ]( LegacyDirectory& directory )
  {
    import = LegacyInstallationImporter::toImport( installation, m_localPrivateUuid, own_installation, directory );
    directory.importRecords( import.directoryGroups, import.directoryAddresses );
  };

  if( LegacyManager* legacy_manager = mp_networkManager ? mp_networkManager->legacyManager() : Q_NULLPTR )
  {
    // **Asked and learned in one call on the network thread, which is waited
    // for**: the directory is that thread's alone, and between a question
    // and its answer a HELLO could give the same uuid to somebody else.
    // That thread never waits for this one. The way there is the post's
    // mark, the way back this one's.
    const ThreadHandOff::Mark returned;
    QMetaObject::invokeMethod( legacy_manager, ThreadHandOff::wrap( [ legacy_manager, &learn, returned ]()
    {
      legacy_manager->noteInstallationHere(); // from another folder too: a 5.x office is where it came from
      learn( legacy_manager->directory() );
      returned.release();
    } ), QThread::currentThread() == legacy_manager->thread() ? Qt::DirectConnection : Qt::BlockingQueuedConnection );
    returned.acquire();
    return import;
  }

  // No LegacyManager holds the directory right now: nobody else writes beelegacy.db.
  LegacyDirectory directory;
  directory.setLocalUser( m_localPrivateUuid, m_core.userManager().localUser().profile().displayName(), m_legacyOwnUserHash );
  directory.setSavedUserNames( savedUserNames() );
  if( !m_legacyDatabasePath.isEmpty() )
    static_cast<void>( directory.open( m_legacyDatabasePath, m_legacyDatabasePassword ) ); // it says so itself when it does not open
  m_core.onLegacyUsersLeftToNobody( directory.leftToNobody() );
  learn( directory );
  directory.close();
  return import;
}

QHash<QUuid, QString> ServiceHost::savedUserNames() const
{
  QHash<QUuid, QString> names;
  for( const User& user : m_core.userManager().remoteUsers() )
    names.insert( user.privateUuid(), user.profile().displayName() );
  return names;
}

void ServiceHost::setLegacyOwnUserHash( const QString& user_hash )
{
  m_legacyOwnUserHash = user_hash;
}

void ServiceHost::importLegacyChatArchives( const LegacyInstallation& installation, const LegacyImport& import, const QString& saved_chats_file_path )
{
  LegacyChatArchiveRequest request;
  request.savedChatsFilePath = saved_chats_file_path;
  request.dataFolderPath = installation.dataFolderPath;
  request.programVersion = installation.programVersion;
  request.settingsVersion = installation.settingsVersion;
  request.importedAt = QDateTime::currentDateTimeUtc();
  LegacyChatArchiveBuilder::addLinks( import, request );

  using Built = std::pair<QList<ChatArchiveImportItem>, ChatArchiveImportResult>;
  auto* watcher = new QFutureWatcher<Built>( this );
  connect( watcher, &QFutureWatcherBase::finished, this, [ this, watcher ]()
  {
    const Built built = watcher->result();
    watcher->deleteLater();
    if( built.first.isEmpty() )
      m_chatArchiveService.reportImport( built.second );
    else
      m_chatArchiveService.store( built.first, built.second );
  } );
  // The worker touches only files and its own copy of the request.
  watcher->setFuture( QtConcurrent::run( [ request ]()
  {
    ChatArchiveImportResult result;
    QList<ChatArchiveImportItem> items = LegacyChatArchiveBuilder::build( request, &result );
    return Built( std::move( items ), result );
  } ) );
}
#endif

void ServiceHost::applyKeepaliveConfig( const KeepaliveConfig& keepalive_config )
{
  ConnectionSocketConfig config = m_connectionConfigStore.snapshot();
  config.pingIdleMsecs = keepalive_config.pingIdleMsecs;
  config.pingRetryIntervalMsecs = keepalive_config.pingRetryMsecs;
  config.pongTimeoutMsecs = keepalive_config.deadSilenceMsecs;
  config.probeSilenceMsecs = keepalive_config.probeSilenceMsecs;
  config.calleePingIdleMsecs = keepalive_config.calleePingIdleMsecs; // the fallback only: the tick's schedule carries the live one
  config.maxAdoptedIntervalMsecs = keepalive_config.maxAdoptedIntervalMsecs; // likewise
  config.connectTimeoutMsecs = keepalive_config.connectTimeoutMsecs;
  config.linkWriteHighWaterBytes = keepalive_config.linkWriteHighWaterBytes;
  config.linkKernelUnsentLowatBytes = keepalive_config.linkKernelUnsentLowatBytes;
  config.linkMediaBytesPerBulkFrame = keepalive_config.linkMediaBytesPerBulkFrame;
  config.linkQueueMaxBytes = keepalive_config.linkQueueMaxBytes;
  config.helloRefusalWindowMsecs = keepalive_config.helloRefusalWindowMsecs;
  config.helloRefusalWarnCount = keepalive_config.helloRefusalWarnCount;
  config.helloRefusalDelayMsecs = keepalive_config.helloRefusalDelayMsecs;
  config.helloRefusalMaxHosts = keepalive_config.helloRefusalMaxHosts;
  config.otherPasswordConfirmMsecs = keepalive_config.otherPasswordConfirmMsecs;
  config.otherPasswordWindowMsecs = keepalive_config.otherPasswordWindowMsecs;
  config.otherPasswordMaxHosts = keepalive_config.otherPasswordMaxHosts;
  config.localNetworkRefusedRounds = keepalive_config.localNetworkRefusedRounds;
  config.localNetworkRefusedMsecs = keepalive_config.localNetworkRefusedMsecs;
  config.encryptionPolicy = LinkEncryptionRule::forClearLinksAllowed( keepalive_config.clearLinksAllowed != 0 );
  config.pendingBytesBeforeIdentityMax = keepalive_config.pendingBytesBeforeIdentityMax;
  config.inboundNotReadyMax = keepalive_config.inboundNotReadyMax;
  config.closeLingerMsecs = keepalive_config.closeLingerMsecs;
  config.closeLingerMaxPerHost = keepalive_config.closeLingerMaxPerHost;
  config.closeLingerMax = keepalive_config.closeLingerMax;
  m_connectionConfigStore.update( config );
}

void ServiceHost::startNetworkThread()
{
  mp_networkThread = new QThread( this );
  mp_networkThread->setObjectName( "NetworkThread" );

  Connection::Config network_connection_config;
  // This process's run id in every Hello, and Core's to compare: a copy of this installation is told from ourselves.
  m_core.setLocalRunId( ProcessRunId::value() );
  network_connection_config.runId = ProcessRunId::value();
  if( m_core.hasNetworkPassword() )
  {
    network_connection_config.networkPassword = m_core.networkPassword();
    network_connection_config.networkMasterKey = m_core.networkMasterKey();
  }
  else
  {
    network_connection_config.listenOnlyMasterKey = m_core.listenOnlyNetworkMasterKey();
  }
  network_connection_config.isNetworkPasswordMissing = m_core.isNetworkPasswordMissing();
  network_connection_config.isNetworkPasswordUnreadable = m_core.isNetworkPasswordUnreadable() || network_connection_config.isNetworkPasswordMissing;

  mp_networkManager = new NetworkManager( m_securityManager, *mp_linkStaticKey, m_localPrivateUuid, network_connection_config );

  // The keepalive numbers live in Core, on the main thread, and every
  // socket is built on the network thread: the store is the crossing, and
  // its snapshot() is why it exists.
  m_connectionConfigStore.update( network_connection_config );
  mp_networkManager->setConnectionConfigStore( &m_connectionConfigStore );
  applyKeepaliveConfig( m_core.keepaliveConfig() );
  connect( &m_core, &Core::keepaliveConfigChanged, this, &ServiceHost::applyKeepaliveConfig );

  // The dial numbers and the dial reason cross to the network thread inside
  // queued signals: registered by hand, so a queued connection can never
  // meet an unknown type at run time (it would fail with one log line and
  // the dial would simply not happen).
  qRegisterMetaType<DialConfig>();
  qRegisterMetaType<DialReason>();
  qRegisterMetaType<HostEndpoint>();
  qRegisterMetaType<QList<JoinedNetwork>>();
  mp_networkManager->setDialConfig( m_core.dialConfig() );
  // The keepalive budget and the callee's base are read live by the
  // network thread's per-tick schedule, so the whole KeepaliveConfig
  // crosses too, queued, like the dial numbers.
  qRegisterMetaType<KeepaliveConfig>();
  mp_networkManager->setKeepaliveConfig( m_core.keepaliveConfig() );
  connect( &m_core, &Core::keepaliveConfigChanged, mp_networkManager, &NetworkManager::setKeepaliveConfig );
  connect( &m_core, &Core::dialConfigChanged, mp_networkManager, &NetworkManager::setDialConfig );
  // The link limits are read on the network thread at each resolved link.
  qRegisterMetaType<NetworkLimitsConfig>();
  mp_networkManager->setNetworkLimitsConfig( m_core.networkLimitsConfig() );
  connect( &m_core, &Core::networkLimitsConfigChanged, mp_networkManager, &NetworkManager::setNetworkLimitsConfig );

  // The joined networks key the dialer's prefix memory, and a change of them
  // makes it forget what it learned. The list travels by value in a queued
  // signal, like the dial numbers.
  mp_networkManager->setJoinedNetworks( m_core.localNetworks().joinedNetworks() );
  connect( &m_core, &Core::joinedNetworksChanged, mp_networkManager, &NetworkManager::setJoinedNetworks );

  // The lease: the network thread makes its own anonymous ids, one per
  // network, and tells Core their public halves to bind on its links;
  // Core tells it back whose each id it heard is.
  qRegisterMetaType<AnnounceConfig>();
  qRegisterMetaType<LocalAnnounce>();
  qRegisterMetaType<CircleList>();
  qRegisterMetaType<QList<OwnAnnounceScope>>();
  qRegisterMetaType<QHash<QByteArray, QUuid>>();
  connect( mp_networkManager, &NetworkManager::ownAnnounceIdsChanged, &m_core, &Core::onOwnAnnounceIdsChanged );
  connect( &m_core, &Core::announceBindingsChanged, mp_networkManager, &NetworkManager::setAnnounceBindings );
  mp_networkManager->setAnnounceConfig( m_core.announceConfig() );
  mp_networkManager->setLocalAnnounce( m_core.localAnnounce() );
  connect( &m_core, &Core::announceConfigChanged, mp_networkManager, &NetworkManager::setAnnounceConfig );
  connect( &m_core, &Core::localAnnounceChanged, mp_networkManager, &NetworkManager::setLocalAnnounce );

  // Applied synchronously, right here, on the caller's own thread -- still
  // safe since mp_networkManager hasn't moved anywhere yet and start() (a
  // few lines below, only actually invoked once mp_networkThread's own
  // event loop starts) is what fires the first broadcast. See start()'s
  // own doc comment for the startup race this closes.
  for( const NetworkAddress& blocked_address : m_initialBlockedAddresses )
    mp_networkManager->blockAddress( blocked_address );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( m_legacyBridgeEnabled )
  {
    mp_networkManager->enableLegacyBridge( legacyConnectionConfig( m_core, m_localPrivateUuid ), m_core.groupManager().defaultGroup().privateUuid(),
                                           m_legacyDatabasePath, m_legacyDatabasePassword, m_core.downloadFolder(),
                                           knownAddressRetentionOf( m_core.dialConfig() ), m_core.clockGuard().nowUtc() );
    mp_networkManager->legacyManager()->setOwnInstallation( m_legacyOwnUserHash );
    mp_networkManager->legacyManager()->setSavedUserNames( savedUserNames() );
    // An old installation on this machine makes 5.x a fact here: a search's unicasts carry its datagram too.
    if( LegacyInstallationImporter::findSettings( LegacyInstallationImporter::defaultLocations() ).isFound() )
      mp_networkManager->legacyManager()->noteInstallationHere();
  }
#endif

  // Same "before it moves to its own thread" reasoning as the blocked
  // addresses above: the counters must already be in place for the very
  // first frame, and the discovery decision for the very first start().
  mp_networkManager->setNetworkStats( &m_core.networkStats() );
  if( m_masterKeyDeriver )
    mp_networkManager->setMasterKeyDeriverForTesting( m_masterKeyDeriver );
  mp_networkManager->setTickIntervalMsecs( m_tickManager.intervalMsecs() );
  mp_networkManager->setDiscoveryEnabled( m_discoveryEnabled );
  mp_networkManager->setHostsToContact( m_hostsToContact );
  mp_networkManager->setListedHostsPolicy( m_listedHostsPolicy );
  mp_networkManager->setAddedHosts( m_core.addedAddresses().hosts() );

  // Before the thread starts: NetworkManager::start() then publishes and browses if on,
  // and announces over IPv6 multicast too if IPv6 is preferred.
  mp_networkManager->setBonjourEnabled( m_core.useBonjour() );
  mp_networkManager->setPreferIPv6( m_core.preferIPv6() );
  mp_networkManager->moveToThread( mp_networkThread );

  wireCoreAndNetworkManager();
  connect( &m_tickManager, &TickManager::tickEvent, mp_networkManager, &NetworkManager::onTickEvent );
  // From here a manual dial has a receiver: Core refuses one before
  // this line, never holds it.
  m_core.setNetworkStarted( true );

  NetworkManager* network_manager = mp_networkManager;
  const quint16 listen_port = m_listenPort;
  const quint16 broadcast_port = m_broadcastPort;
  const quint64 generation = m_networkStartGeneration;

  // Run on the network thread as it starts, before anything queued to the manager.
  connect( mp_networkThread, &QThread::started, network_manager, [ this, network_manager, listen_port, broadcast_port, generation ]()
  {
    startOnNetworkThread( network_manager, listen_port, broadcast_port, generation );
  } );

  m_networkThreadStarted = markStarted( *mp_networkThread );
  mp_networkThread->start();
}

void ServiceHost::startOnNetworkThread( NetworkManager* network_manager, quint16 listen_port, quint16 broadcast_port, quint64 generation )
{
  const bool started = network_manager->start( listen_port, broadcast_port );
  const NetworkStartProblem problem = network_manager->lastStartProblem();
  QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this, started, problem, generation ]() { onNetworkStarted( started, problem, generation ); } ),
                             Qt::QueuedConnection );
}

void ServiceHost::retryNetworkStart()
{
  if( mp_networkManager == Q_NULLPTR )
    return; // stopped meanwhile
  NetworkManager* network_manager = mp_networkManager;
  const quint16 listen_port = m_listenPort;
  const quint16 broadcast_port = m_broadcastPort;
  const quint64 generation = m_networkStartGeneration;
  QMetaObject::invokeMethod( network_manager, ThreadHandOff::wrap( [ this, network_manager, listen_port, broadcast_port, generation ]()
  {
    startOnNetworkThread( network_manager, listen_port, broadcast_port, generation );
  } ), Qt::QueuedConnection );
}

void ServiceHost::wireCoreAndNetworkManager()
{
  // AutoConnection: Qt decides queued vs. direct at emit time based on the
  // receiver's thread affinity at that moment, not at connect() time -- safe
  // to wire here, before mp_networkThread has even started, as long as
  // nothing emits before both objects are on their final threads (true:
  // NetworkManager only starts reacting to sockets once its own thread's
  // event loop is running).
  connect( mp_networkManager, &NetworkManager::networkMasterKeyDerived, &m_core, &Core::keepNetworkMasterKey ); // the slow step paid once per password
  connect( mp_networkManager, &NetworkManager::identityResolutionRequested, &m_core, &Core::onIdentityResolutionRequested );
  connect( &m_core, &Core::identityResolved, mp_networkManager, &NetworkManager::resolveIdentity );
  connect( &m_core, &Core::identityInUseRefused, mp_networkManager, &NetworkManager::refuseIdentityInUse );
  connect( mp_networkManager, &NetworkManager::identityInUseSeen, &m_core, &Core::onIdentityInUseSeen );
  connect( mp_networkManager, &NetworkManager::peerConnected, &m_core, &Core::onPeerConnected );
  // The one start problem that comes and goes with the network up: a retry that binds the discovery port clears it.
  connect( mp_networkManager, &NetworkManager::discoveryPortBusyChanged, &m_core, [ this ]( bool busy, quint16 port )
  {
    if( busy )
      m_core.reportNetworkStartProblem( NetworkStartProblem::DiscoveryPortBusy, port );
    else if( m_core.networkStartProblem() == NetworkStartProblem::DiscoveryPortBusy )
      m_core.reportNetworkStartProblem( NetworkStartProblem::None );
  } );
  connect( mp_networkManager, &NetworkManager::peerLinkJoined, &m_core, &Core::onPeerLinkJoined );
  connect( mp_networkManager, &NetworkManager::peerDisconnected, &m_core, &Core::onPeerDisconnected );
  connect( mp_networkManager, &NetworkManager::linkUp, &m_core, &Core::onPeerLinkUp );
  connect( mp_networkManager, &NetworkManager::linkRefusedByPeerOutOfSight, &m_core, &Core::onPeerRefusedOutOfSight );
  connect( mp_networkManager, &NetworkManager::linkDown, &m_core, &Core::onPeerLinkDown );
  // The lease: one queued signal per datagram accepted, never the raw
  // bytes; HeardAnnounce is registered by hand as the dial numbers are,
  // so a queued connection never meets it unknown.
  qRegisterMetaType<HeardAnnounce>();
  connect( mp_networkManager, &NetworkManager::announceHeard, &m_core, &Core::onAnnounceHeard );
  connect( mp_networkManager, &NetworkManager::otherPasswordHostsChanged, &m_core, &Core::reportOtherPasswordHosts );
  connect( mp_networkManager, &NetworkManager::ownPasswordHostsChanged, &m_core, &Core::reportOwnPasswordHosts );
  connect( mp_networkManager, &NetworkManager::localNetworkUnreachableChanged, &m_core, &Core::reportLocalNetworkUnreachable );
  connect( &m_core, &Core::localNetworkRecheckRequested, mp_networkManager, &NetworkManager::recheckLocalNetwork );
  connect( mp_networkManager, &NetworkManager::byeHeard, &m_core, &Core::onByeHeard );
  connect( mp_networkManager, &NetworkManager::addressClaimVoided, &m_core, &Core::onAddressClaimVoided );
  connect( mp_networkManager, &NetworkManager::dialEndedWithoutHandshake, &m_core, &Core::onDialEndedWithoutHandshake );
  connect( mp_networkManager, &NetworkManager::dialFailedOnTheWire, &m_core, &Core::onDialFailedOnTheWire );
  connect( mp_networkManager, &NetworkManager::inboundLinkUp, &m_core, &Core::onInboundLinkUp );
  connect( mp_networkManager, &NetworkManager::manualDialGaveUp, &m_core, &Core::onManualDialGaveUp );
  connect( mp_networkManager, &NetworkManager::linkRttMeasured, &m_core, &Core::onPeerLinkRttMeasured );
  connect( mp_networkManager, &NetworkManager::linkNotResponding, &m_core, &Core::onPeerLinkNotResponding );
  connect( mp_networkManager, &NetworkManager::linkRespondingAgain, &m_core, &Core::onPeerLinkRespondingAgain );
  connect( mp_networkManager, &NetworkManager::connectionProblemsChanged, &m_core, &Core::onLocalConnectionProblemsChanged );
  connect( mp_networkManager, &NetworkManager::peerSuspected, &m_core, &Core::onPeerSuspected );
  connect( &m_core, &Core::peerCheckRequested, mp_networkManager, &NetworkManager::checkPeer );
  // Core only signals changes: a NetworkManager built by a restart is told
  // who is heard already, or its links would stay on the formula's pace.
  for( VNumber user_id : m_core.heardInBroadcastUserIds() )
    mp_networkManager->setHeardInBroadcast( user_id, true );
  connect( &m_core, &Core::heardInBroadcastChanged, mp_networkManager, &NetworkManager::setHeardInBroadcast );
  connect( &m_core, &Core::probeOnSilenceRequested, mp_networkManager, &NetworkManager::probeOnSilence );
  connect( mp_networkManager, &NetworkManager::listeningStarted, &m_core, &Core::onNetworkListeningStarted );
  connect( mp_networkManager, &NetworkManager::newMessage, &m_core, &Core::onMessageReceived );
  connect( mp_networkManager, &NetworkManager::newUnsupportedMessageType, &m_core, &Core::onUnsupportedMessageTypeReceived );
  connect( &m_core, &Core::sendMessageRequested, mp_networkManager, &NetworkManager::sendMessage );
  connect( &m_core, &Core::disconnectAllRequested, mp_networkManager, &NetworkManager::disconnectAllPeers );
  connect( &m_core, &Core::disconnectPeerRequested, mp_networkManager, &NetworkManager::disconnectPeer );
  connect( &m_core, &Core::closePeerLinksRequested, mp_networkManager, &NetworkManager::closePeerLinks );
  connect( &m_core, &Core::broadcastRequested, mp_networkManager, &NetworkManager::requestBroadcast );
  connect( &m_core, &Core::presenceRestartRequested, mp_networkManager, &NetworkManager::restartPresence );
  connect( &m_core, &Core::backgroundWakeProbeRequested, mp_networkManager, &NetworkManager::probeLinksAtWake );
  connect( mp_networkManager, &NetworkManager::backgroundWakeProbesSettled, &m_core, &Core::onBackgroundWakeProbesSettled );
  connect( &m_core, &Core::backgroundWakeDialsSettleRequested, mp_networkManager, &NetworkManager::reportWhenDialsSettle );
  connect( mp_networkManager, &NetworkManager::dialsSettled, &m_core, &Core::onBackgroundWakeDialsSettled );
  connect( &m_core, &Core::listenersReopenRequested, mp_networkManager, &NetworkManager::reopenListeners );
  connect( &m_core, &Core::departureRequested, mp_networkManager, &NetworkManager::departPresence );
  connect( &m_core, &Core::presenceReturnRequested, mp_networkManager, &NetworkManager::returnPresence );
  // A plain function-pointer connect can't bind here: startMulticastDiscovery()'s
  // two parameters (overridable for tests, see its own doc comment) make its
  // pointer-to-member-function type incompatible with multicastSearchRequested()'s
  // zero-argument signal, even though both have defaults -- Qt's connect()
  // compares the declared type, not what a caller could omit. A lambda
  // resolves the defaults itself; AutoConnection/threading is unaffected,
  // since that is decided by mp_networkManager's own thread affinity as the
  // context object, not by how the call is spelled.
  connect( &m_core, &Core::multicastSearchRequested, mp_networkManager, [ this ]() { mp_networkManager->startMulticastDiscovery(); } );
  connect( &m_core, &Core::multicastSearchStopRequested, mp_networkManager, &NetworkManager::stopMulticastDiscovery );
  connect( &m_core, &Core::bonjourEnabledChanged, mp_networkManager, &NetworkManager::setBonjourEnabled );
  connect( &m_core, &Core::preferIPv6Changed, mp_networkManager, &NetworkManager::setPreferIPv6 );
  connect( &m_core, &Core::directConnectRequested, mp_networkManager, &NetworkManager::connectToAddress );
  connect( &m_core, &Core::savedAddressesAnnounceRequested, mp_networkManager, &NetworkManager::announceToSavedAddresses );
  connect( mp_networkManager, &NetworkManager::savedAddressesNotAnnounced, &m_core, &Core::onSavedAddressesNotAnnounced );
  connect( mp_networkManager, &NetworkManager::savedAddressesAnnounced, &m_core, &Core::onSavedAddressesAnnounced );
  connect( mp_networkManager, &NetworkManager::ownSubnetRunEnded, &m_core, &Core::onOwnSubnetRunEnded );
  connect( mp_networkManager, &NetworkManager::searchRunProgressed, &m_core, &Core::onSearchRunProgressed );
  connect( &m_core, &Core::searchStopRequested, mp_networkManager, &NetworkManager::stopSearch );
  connect( &m_core, &Core::oneNetworkSearchRequested, mp_networkManager, &NetworkManager::searchOneNetwork );
  connect( &m_core, &Core::addedHostsChanged, mp_networkManager, &NetworkManager::setAddedHosts );
  connect( &m_core, &Core::hostConnectRequested, mp_networkManager, &NetworkManager::connectToHost );

  // The connection test: Core's runner asks, the network thread dials and
  // reports each fact back -- the plain ones straight to the runner, the
  // ones Core adds to (its own networks, the peer's version) through Core.
  qRegisterMetaType<DialEndFacts>();
  qRegisterMetaType<ConnectionTestWayBack>();
  qRegisterMetaType<LinkByeReason>();
  qRegisterMetaType<QList<QHostAddress>>();
  connect( &m_core, &Core::connectionTestDialRequested, mp_networkManager, &NetworkManager::startConnectionTestDial );
  connect( &m_core, &Core::connectionTestLinkEndRequested, mp_networkManager, &NetworkManager::endConnectionTestLink );
  connect( &m_core, &Core::connectionTestWayBackRequested, mp_networkManager, &NetworkManager::probeWayBack );
  ConnectionTestRunner* connection_test_runner = &m_core.connectionTestRunner();
  connect( mp_networkManager, &NetworkManager::connectionTestLookedUp, &m_core, &Core::onConnectionTestLookedUp );
  connect( mp_networkManager, &NetworkManager::connectionTestAlreadyConnected, &m_core, &Core::onConnectionTestAlreadyConnected );
  connect( mp_networkManager, &NetworkManager::connectionTestDialed, &m_core, &Core::onConnectionTestDialed );
  connect( mp_networkManager, &NetworkManager::connectionTestDialRefused, connection_test_runner, &ConnectionTestRunner::noteDialRefused );
  connect( mp_networkManager, &NetworkManager::connectionTestDialEnded, connection_test_runner, &ConnectionTestRunner::noteDialEnded );
  connect( mp_networkManager, &NetworkManager::connectionTestLegacyRetrying, connection_test_runner, &ConnectionTestRunner::noteLegacyRetrying );
  connect( mp_networkManager, &NetworkManager::connectionTestLegacyWithheld, connection_test_runner, &ConnectionTestRunner::noteLegacyWithheld );
  connect( mp_networkManager, &NetworkManager::connectionTestLegacyAnswered, connection_test_runner, &ConnectionTestRunner::noteLegacyAnswered );
  connect( mp_networkManager, &NetworkManager::connectionTestLinkEnded, connection_test_runner, &ConnectionTestRunner::noteLinkEnded );
  connect( mp_networkManager, &NetworkManager::wayBackProbed, connection_test_runner, &ConnectionTestRunner::noteWayBack );
  connect( mp_networkManager, &NetworkManager::hostNotFound, &m_core, &Core::onHostNotFound );
  connect( mp_networkManager, &NetworkManager::hostLookedUp, &m_core, &Core::onHostLookedUp );
  connect( mp_networkManager, &NetworkManager::manualDialUnanswered, &m_core, &Core::manualDialUnanswered );
  connect( mp_networkManager, &NetworkManager::manualDialRefused, &m_core, &Core::manualDialRefused );
  connect( &m_core, &Core::blockAddressRequested, mp_networkManager, &NetworkManager::blockAddress );
  connect( &m_core, &Core::unblockAddressRequested, mp_networkManager, &NetworkManager::unblockAddress );
  connect( &m_core, &Core::closeNetworkLinkRequested, mp_networkManager, &NetworkManager::closeLink );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  connect( mp_networkManager, &NetworkManager::legacyIdentityResolutionRequested, &m_core, &Core::onLegacyIdentityResolutionRequested );
  connect( &m_core, &Core::legacyIdentityResolved, mp_networkManager, &NetworkManager::resolveLegacyIdentity );
  connect( mp_networkManager, &NetworkManager::legacyPeerConnected, &m_core, &Core::onLegacyPeerConnected );
  connect( mp_networkManager, &NetworkManager::legacyPeerDisconnected, &m_core, &Core::onLegacyPeerDisconnected );
  connect( mp_networkManager, &NetworkManager::legacyKnownPeersLoaded, &m_core, &Core::onLegacyKnownPeersLoaded );
  connect( mp_networkManager, &NetworkManager::legacyKnownAddressesLoaded, &m_core, &Core::onLegacyKnownAddressesLoaded );
  connect( mp_networkManager, &NetworkManager::legacySharedAccountsKnown, &m_core, &Core::onLegacySharedAccountsKnown );
  connect( mp_networkManager, &NetworkManager::legacyUsersLeftToNobody, &m_core, &Core::onLegacyUsersLeftToNobody );
  connect( mp_networkManager, &NetworkManager::legacyUpgradedInstallationMet, &m_core, &Core::onLegacyUpgradedInstallationMet );
  connect( &m_core, &Core::legacyConnectRequested, mp_networkManager, &NetworkManager::connectToLegacyAddress );
  connect( &m_core, &Core::legacyFileOffered, mp_networkManager, &NetworkManager::registerLegacyFileOffer );
  connect( &m_core, &Core::legacyVoiceOffered, mp_networkManager, &NetworkManager::registerLegacyVoiceOffer );
  connect( &m_core, &Core::legacyAccountAnnounced, mp_networkManager, &NetworkManager::noteNativeAccount );
  connect( &m_core, &Core::legacyUserNamed, mp_networkManager, &NetworkManager::noteLegacyUserName );
  connect( &m_core, &Core::legacyPeerProvenNative, mp_networkManager, &NetworkManager::noteNativePeer );
  connect( &m_core, &Core::legacyLinkCloseRequested, mp_networkManager, &NetworkManager::closeLegacyLinksOf );
  connect( mp_networkManager, &NetworkManager::legacyFileTransferStateChanged, &m_core, &Core::onLegacyFileTransferStateChanged );
  connect( mp_networkManager, &NetworkManager::legacyFileTransferProgress, &m_core, &Core::onLegacyFileTransferProgress );
  connect( mp_networkManager, &NetworkManager::legacyFileTransferCompleted, &m_core, &Core::onLegacyFileTransferCompleted );
  connect( mp_networkManager, &NetworkManager::legacyFileReceivedInMemory, &m_core, &Core::onLegacyVoiceReceivedInMemory );
  connect( &m_core, &Core::legacyVoiceReceiveSettled, mp_networkManager, &NetworkManager::settleLegacyFileReceivedInMemory );
  // An old peer asks for a file BeeBEEP made: read from the vault on the
  // database thread, handed back to the engine on the network thread -- a
  // voice note offered as its WAV made again first, on the thread pool.
  connect( mp_networkManager, &NetworkManager::legacyFileUploadBytesRequested, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& content_hash, bool convert_to_wav )
  {
    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    const QPointer<NetworkManager> network_manager = mp_networkManager;
    if( !task_runner || !network_manager )
      return;
    const std::shared_ptr<const LegacyVoiceConverterInterface> converter = convert_to_wav ? mp_legacyVoiceConverter : nullptr;
    const std::shared_ptr<QThreadPool> pool = mp_legacyVoicePool;
    QMetaObject::invokeMethod( task_runner, [ task_runner, network_manager, message_id, peer_uuid, content_hash, convert_to_wav, converter, pool ]()
    {
      QByteArray bytes;
      task_runner->executeCacheTask( [ &bytes, &content_hash ]( DatabaseCache* cache_db ) { bytes = cache_db->loadPlayableVoice( content_hash ); } );
      if( !convert_to_wav )
      {
        if( network_manager )
          QMetaObject::invokeMethod( network_manager, &NetworkManager::grantLegacyFileUploadBytes, Qt::QueuedConnection, message_id, peer_uuid, bytes );
        return;
      }
      // The engine checks the WAV against the SHA-256 its offer promised: no converter, or none made, is a refusal.
      pool->start( [ network_manager, message_id, peer_uuid, converter, note = std::move( bytes ) ]()
      {
        const QByteArray wav = legacyWavOf( converter.get(), note, message_id );
        if( network_manager )
          QMetaObject::invokeMethod( network_manager, &NetworkManager::grantLegacyFileUploadBytes, Qt::QueuedConnection, message_id, peer_uuid, wav );
      } );
    }, Qt::QueuedConnection );
  } );
  // Read here, on Core's thread, and handed over: the engine names a download's partial in it when the download starts.
  connect( &m_core, &Core::downloadFolderChanged, this, [ this ]()
  {
    NetworkManager* network_manager = mp_networkManager;
    const QString download_folder_path = m_core.downloadFolder();
    QMetaObject::invokeMethod( network_manager, ThreadHandOff::wrap( [ network_manager, download_folder_path ]() { network_manager->setLegacyDownloadFolder( download_folder_path ); } ),
                               Qt::QueuedConnection );
  } );
#endif
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void ServiceHost::setLegacyVoiceConverter( std::shared_ptr<const LegacyVoiceConverterInterface> converter )
{
  mp_legacyVoiceConverter = std::move( converter );
  m_core.setLegacyVoiceConversionAvailable( mp_legacyVoiceConverter != nullptr );
}
#endif

void ServiceHost::startBluetoothThread()
{
  m_bluetoothMayRun = true;
  if( m_core.isBluetoothTurnedOff() || mp_bluetoothThread )
    return; // none is made, here nor at a restart: every stop below finds nothing to stop
  mp_bluetoothThread = new QThread( this );
  mp_bluetoothThread->setObjectName( "BluetoothThread" );

  mp_bluetoothAdvertiser = new BluetoothAdvertiser();
  mp_bluetoothDiscoverer = new BluetoothDiscoverer();
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  mp_bluetoothDiscoverer->setMtuSource( std::make_unique<BlueZMtuSource>( BluetoothDefaults::c_writeCharacteristicUuid ) );
#endif
  BluetoothConnectionSocketConfig bluetooth_connection_config;
  bluetooth_connection_config.runId = ProcessRunId::value();
  if( m_core.hasNetworkPassword() )
  {
    bluetooth_connection_config.networkPassword = m_core.networkPassword();
    bluetooth_connection_config.networkMasterKey = m_core.networkMasterKey();
  }
  bluetooth_connection_config.isNetworkPasswordMissing = m_core.isNetworkPasswordMissing();
  bluetooth_connection_config.isNetworkPasswordUnreadable = m_core.isNetworkPasswordUnreadable() || bluetooth_connection_config.isNetworkPasswordMissing;
  // The Debug switch as it stands at the start: Bluetooth links do not follow a later change.
  bluetooth_connection_config.encryptionPolicy = LinkEncryptionRule::forClearLinksAllowed( m_core.keepaliveConfig().clearLinksAllowed != 0 );
  bluetooth_connection_config.pendingBytesBeforeIdentityMax = m_core.keepaliveConfig().pendingBytesBeforeIdentityMax;

  BluetoothPeripheralBackendInterface& peripheral_backend = m_wrapBluetoothPeripheral ? m_wrapBluetoothPeripheral( *mp_bluetoothAdvertiser ) : *mp_bluetoothAdvertiser;
  BluetoothCentralBackendInterface& central_backend = m_wrapBluetoothCentral ? m_wrapBluetoothCentral( *mp_bluetoothDiscoverer ) : *mp_bluetoothDiscoverer;
  mp_bluetoothManager = new BluetoothManager( m_securityManager, *mp_linkStaticKey, m_localPrivateUuid, peripheral_backend,
                                               central_backend, bluetooth_connection_config );

  // Explicit parenting before moveToThread(), so it cascades to both
  // backends -- the same real bug this class's own comment already
  // documents for NetworkServer/NetworkBroadcaster (a plain value member
  // with no parent silently stays behind on the constructing thread).
  mp_bluetoothAdvertiser->setParent( mp_bluetoothManager );
  mp_bluetoothDiscoverer->setParent( mp_bluetoothManager );

  // The adapter's power, watched on the same thread: the device opens there, at start() -- and only once the
  // Bluetooth permission is granted (a search or the air turning on calls start() again, below).
  auto* local_device = new BluetoothLocalDevice();
  mp_bluetoothAdapterWatch = new BluetoothAdapterWatch( *local_device, mp_bluetoothManager );
  local_device->setParent( mp_bluetoothAdapterWatch );
  mp_bluetoothAdapterWatch->setConfig( m_core.meshConfig() );

  // What it starts from, before its thread runs; changes follow by signal.
  mp_bluetoothManager->setMeshConfig( m_core.meshConfig() );
  mp_bluetoothManager->setPowerSaving( m_core.isPowerSaving() );
  mp_bluetoothManager->setPasswordKeysRetryMsecs( m_core.dialConfig().networkKeysRetryMsecs ); // the network's own wait
  mp_bluetoothManager->setMeshStats( &m_core.meshStats() );
  mp_bluetoothManager->setHelloStampCounter( m_core.takeBluetoothHelloCounter() ); // the one settings write of this start
  mp_bluetoothDiscoverer->setMeshStats( &m_core.meshStats() );

  mp_bluetoothManager->moveToThread( mp_bluetoothThread );
  m_bluetoothThreadStarted = markStarted( *mp_bluetoothThread ); // before the wiring, which hands it on

  wireCoreAndBluetoothManager();
  connect( &m_tickManager, &TickManager::tickEvent, mp_bluetoothManager, &BluetoothManager::onTickEvent );

  mp_bluetoothThread->start();
  BluetoothAdapterWatch* adapter_watch = mp_bluetoothAdapterWatch;
  QMetaObject::invokeMethod( adapter_watch, ThreadHandOff::wrap( [ adapter_watch ]() { adapter_watch->start(); } ), Qt::QueuedConnection );

  // Wired: Core may decide the air now. Its decision reaches the manager
  // through the wiring above, queued to the manager's own thread, where its
  // backends live -- the presence first, then always-on.
  m_core.setBluetoothServicesStarted( true );
}

void ServiceHost::wireCoreAndBluetoothManager()
{
  // Same AutoConnection reasoning as wireCoreAndNetworkManager().
  // **Deliberately no Bluetooth counterpart for disconnectAllRequested()**:
  // a lost network leaves Bluetooth links up, the very fallback for it; a
  // suspend closes them, bluetoothLinksCloseRequested() below.
  connect( mp_bluetoothManager, &BluetoothManager::identityResolutionRequested, &m_core, &Core::onBluetoothIdentityResolutionRequested );
  connect( &m_core, &Core::bluetoothIdentityResolved, mp_bluetoothManager, &BluetoothManager::resolveIdentity );
  connect( mp_bluetoothManager, &BluetoothManager::peerConnected, &m_core, &Core::onBluetoothPeerConnected );
  connect( mp_bluetoothManager, &BluetoothManager::peerDisconnected, &m_core, &Core::onBluetoothPeerDisconnected );
  connect( mp_bluetoothManager, &BluetoothManager::linkNotResponding, &m_core, &Core::onPeerLinkNotResponding );
  connect( mp_bluetoothManager, &BluetoothManager::linkRespondingAgain, &m_core, &Core::onPeerLinkRespondingAgain );
  connect( mp_bluetoothManager, &BluetoothManager::linkUp, &m_core, &Core::onPeerLinkUp );
  connect( mp_bluetoothManager, &BluetoothManager::linkDown, &m_core, &Core::onPeerLinkDown );
  connect( &m_core, &Core::closeBluetoothLinkRequested, mp_bluetoothManager, &BluetoothManager::closeLink );
  connect( &m_core, &Core::bluetoothMeshFrameRequested, mp_bluetoothManager, &BluetoothManager::sendMeshFrame );
  connect( &m_core, &Core::bluetoothMeshOrderForced, mp_bluetoothManager, &BluetoothManager::forceMeshOrder );
  connect( &m_core, &Core::closePeerLinksRequested, mp_bluetoothManager, &BluetoothManager::closePeerLinks );
  connect( &m_core, &Core::bluetoothLinksCloseRequested, mp_bluetoothManager, &BluetoothManager::closeAllLinks );
  connect( mp_bluetoothManager, &BluetoothManager::newMessage, &m_core, &Core::onMessageReceived );
  connect( mp_bluetoothManager, &BluetoothManager::newUnsupportedMessageType, &m_core, &Core::onUnsupportedMessageTypeReceived );
  connect( &m_core, &Core::sendBluetoothMessageRequested, mp_bluetoothManager, &BluetoothManager::sendMessage );
  // Before the queued request below, so it runs first, here: Core's first post to the thread; gone with the manager.
  connect( &m_core, &Core::bluetoothSearchRequested, mp_bluetoothManager, [ started = m_bluetoothThreadStarted ]() { started.acquire(); },
           Qt::DirectConnection );
  // The watch first, so an adapter switched off is known before the search starts: a search or the air
  // turning on is the moment the Bluetooth permission may have just been granted.
  connect( &m_core, &Core::bluetoothSearchRequested, mp_bluetoothAdapterWatch, &BluetoothAdapterWatch::start );
  connect( &m_core, &Core::bluetoothSearchRequested, mp_bluetoothManager, &BluetoothManager::startSearching );
  connect( &m_core, &Core::bluetoothSearchStopRequested, mp_bluetoothManager, &BluetoothManager::stopSearching );
  connect( mp_bluetoothManager, &BluetoothManager::searchProblem, &m_core, &Core::reportBluetoothSearchProblem );

  // The always-on air: the manager hears and reads, Core knows the keys.
  qRegisterMetaType<MeshConfig>();
  connect( mp_bluetoothManager, &BluetoothManager::recognitionRequested, &m_core, &Core::onBluetoothRecognitionRequested );
  connect( mp_bluetoothManager, &BluetoothManager::presenceRead, &m_core, &Core::onBluetoothPresenceRead );
  connect( &m_core, &Core::bluetoothBeaconOwnerResolved, mp_bluetoothManager, &BluetoothManager::setBeaconOwner );
  connect( &m_core, &Core::bluetoothBeaconOwnerForgotten, mp_bluetoothManager, &BluetoothManager::forgetBeaconOwner );
  connect( mp_bluetoothManager, &BluetoothManager::nearbyHeard, &m_core, &Core::onBluetoothNearbyHeard );
  connect( mp_bluetoothManager, &BluetoothManager::linkPersonNearby, &m_core, &Core::onBluetoothLinkPersonNearby );
  connect( &m_core, &Core::meshConfigChanged, mp_bluetoothManager, &BluetoothManager::setMeshConfig );
  connect( &m_core, &Core::meshConfigChanged, mp_bluetoothAdapterWatch, &BluetoothAdapterWatch::setConfig );
  // Core first: a never-chosen desktop search follows the adapter, and Core must know it off before the manager's
  // PoweredOff problem reaches it -- no "Bluetooth is off" bar for a search nobody turned on.
  connect( mp_bluetoothAdapterWatch, &BluetoothAdapterWatch::adapterAbsentChanged, mp_bluetoothManager, &BluetoothManager::setAdapterAbsent );
  connect( mp_bluetoothAdapterWatch, &BluetoothAdapterWatch::poweredRead, &m_core, &Core::setBluetoothAdapterPowered );
  // Each read, not only each change: a powered read while a problem stands tries again what it stopped.
  connect( mp_bluetoothAdapterWatch, &BluetoothAdapterWatch::poweredRead, mp_bluetoothManager, &BluetoothManager::setAdapterPowered );
  connect( mp_bluetoothManager, &BluetoothManager::searchProblem, mp_bluetoothAdapterWatch, &BluetoothAdapterWatch::setSearchProblem );
  connect( &m_core, &Core::powerSavingChanged, mp_bluetoothManager, &BluetoothManager::setPowerSaving );
  connect( &m_core, &Core::bluetoothOwnPresenceChanged, mp_bluetoothManager, &BluetoothManager::setOwnPresence );
  connect( &m_core, &Core::bluetoothSearchPresenceChanged, mp_bluetoothManager, &BluetoothManager::setSearchPresence );
  BluetoothAdapterWatch* adapter_watch = mp_bluetoothAdapterWatch;
  connect( &m_core, &Core::bluetoothAlwaysOnRequested, adapter_watch, [ adapter_watch ]( bool always_on )
  {
    if( always_on )
      adapter_watch->start();
  } );
  connect( &m_core, &Core::bluetoothAlwaysOnRequested, mp_bluetoothManager, &BluetoothManager::setAlwaysOn );
  connect( &m_core, &Core::bluetoothContactDialRequested, mp_bluetoothManager, &BluetoothManager::dialContact );
  connect( &m_core, &Core::bluetoothAnswerableKeysChanged, mp_bluetoothManager, &BluetoothManager::setAnswerableKeys );
  connect( &m_core, &Core::bluetoothAnswersStrangersChanged, mp_bluetoothManager, &BluetoothManager::setAnswersStrangers );
  const bool answers_strangers = m_core.bluetoothRecognisedBy() == BluetoothRecognisedBy::Everyone;
  QMetaObject::invokeMethod( mp_bluetoothManager, [ manager = mp_bluetoothManager, answers_strangers ]() { manager->setAnswersStrangers( answers_strangers ); }, Qt::QueuedConnection );
  connect( mp_bluetoothManager, &BluetoothManager::helloStampAdmitted, &m_core, &Core::onBluetoothHelloStampAdmitted );
  connect( &m_core, &Core::bluetoothWallClockSynced, mp_bluetoothManager, &BluetoothManager::setTrustedWallClock );
  connect( &m_core, &Core::meshRelaysVenuesChanged, mp_bluetoothManager, &BluetoothManager::setRelaysVenues );
  const bool relays_venues = m_core.showsBusinessesAnnouncements();
  QMetaObject::invokeMethod( mp_bluetoothManager, [ manager = mp_bluetoothManager, relays_venues ]() { manager->setRelaysVenues( relays_venues ); }, Qt::QueuedConnection );
  // The mesh: the manager floods and hands over every envelope new to it, Core opens a contact's and seals what goes back.
  connect( mp_bluetoothManager, &BluetoothManager::meshEnvelopeReceived, &m_core, &Core::onMeshEnvelopeReceived );
  connect( &m_core, &Core::meshEnvelopeSendRequested, mp_bluetoothManager, &BluetoothManager::sendMeshEnvelope );
  connect( mp_bluetoothManager, &BluetoothManager::contactDialFailed, &m_core, &Core::onBluetoothContactDialFailed );
}

void ServiceHost::answerChatHistory( const QUuid& request_id, const std::function<QList<ChatMessage>( DatabaseInterface* )>& load_page )
{
  if( !mp_databaseTaskRunner )
    return; // fired while the database thread isn't running -- the caller's own wait simply times out, see ConsoleServer::handleGetChatHistory()

  DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
  QMetaObject::invokeMethod( task_runner, [ this, task_runner, request_id, load_page ]()
  {
    // Runs on the database thread from here on.
    QList<ChatMessage> messages;
    QList<FileTransferRecord> transfers;
    task_runner->executeTask( [ &messages, &transfers, &load_page ]( DatabaseInterface* db )
    {
      messages = load_page( db );
      for( const ChatMessage& message : std::as_const( messages ) )
      {
        if( message.hasAttachment() )
          transfers.append( db->loadFileTransfersByMessageId( message.messageUuid() ) );
      }
    } );
    // Transfers first -- see Core::chatHistoryFileTransfersLoaded()'s own doc comment.
    QMetaObject::invokeMethod( &m_core, &Core::chatHistoryFileTransfersLoaded, Qt::QueuedConnection, request_id, transfers );
    QMetaObject::invokeMethod( &m_core, &Core::chatHistoryLoaded, Qt::QueuedConnection, request_id, messages );
  }, Qt::QueuedConnection );
}

void ServiceHost::startChatSearch( const QUuid& request_id, const ChatHistorySearchInput& input )
{
  // One at a time: the one running stops at its next row, and its answers stop here.
  for( QFutureWatcher<QList<QUuid>>* running : std::as_const( m_chatSearches ) )
    running->cancel();
  m_currentChatSearchId = request_id;

  if( !mp_databaseTaskRunner || !m_savedDataLoaded )
  {
    // No database to read (none, or one this start did not open): the search ends at once, so the caller stops waiting.
    QMetaObject::invokeMethod( this, [ this, request_id ]()
    {
      if( request_id != m_currentChatSearchId )
        return;
      m_currentChatSearchId = QUuid();
      emit m_core.chatSearchFinished( request_id );
    }, Qt::QueuedConnection );
    return;
  }

  auto* watcher = new HandedFutureWatcher<QList<QUuid>>( this );
  ChatHistorySearchInput task_input = input;
  task_input.resultsHanded = watcher->handed(); // the job's way back, each batch and the end
  m_chatSearches.insert( request_id, watcher );
  connect( watcher, &QFutureWatcherBase::resultReadyAt, this, [ this, watcher, request_id ]( int index )
  {
    watcher->handed().acquire();
    if( request_id == m_currentChatSearchId && !watcher->isCanceled() )
      emit m_core.chatSearchFound( request_id, watcher->resultAt( index ) );
  } );
  connect( watcher, &QFutureWatcherBase::finished, this, [ this, watcher, request_id ]()
  {
    watcher->handed().acquire();
    m_chatSearches.remove( request_id );
    watcher->deleteLater();
    if( request_id != m_currentChatSearchId || watcher->isCanceled() )
      return;
    m_currentChatSearchId = QUuid();
    emit m_core.chatSearchFinished( request_id );
  } );
  using Promise = QPromise<QList<QUuid>>;
  watcher->setFuture( QtConcurrent::run( ThreadHandOff::wrapTask<Promise>( [ task_input ]( Promise& promise ) { ChatHistorySearch::search( promise, task_input ); } ) ) );
}

void ServiceHost::wireBackupExport()
{
  // Posted, never blocking: the export's end comes back through done(),
  // and a blocking call would deadlock a stop() that waits on this thread.
  m_backupExport.setDatabaseCopy( [ this ]( const QString& main_target, const QString& cache_target, std::function<void( bool, bool )> done )
  {
    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    if( task_runner == Q_NULLPTR )
    {
      done( false, false );
      return;
    }
    QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ task_runner, main_target, cache_target, done ]()
    {
      // Runs on the database thread: the two copies at one moment.
      bool cache_copied = false;
      const bool copied = task_runner->snapshotInto( main_target, cache_target, &cache_copied );
      done( copied, cache_copied );
    } ), Qt::QueuedConnection );
  } );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // **Deliberately posted from this thread only**: the export calls this from
  // its own end of the databases' copy, here, and the NetworkManager (the
  // LegacyManager's parent) is deleted only here, by stopNetworkThread() --
  // so a copy already queued runs before a restart's BlockingQueued stop on
  // the same FIFO queue, and done() is always called. Posting it from another
  // thread, or deleting the manager elsewhere, would let a restart drop it
  // and leave the export waiting for ever.
  m_backupExport.setLegacyCopy( [ this ]( const QString& target, std::function<void( bool )> done )
  {
    LegacyManager* legacy_manager = mp_networkManager ? mp_networkManager->legacyManager() : Q_NULLPTR;
    if( legacy_manager == Q_NULLPTR )
    {
      done( false ); // no bridge running: nothing in it the 5.x peers would not tell again
      return;
    }
    QMetaObject::invokeMethod( legacy_manager, ThreadHandOff::wrap( [ legacy_manager, target, done ]()
    {
      // Runs on the network thread: the 5.x directory, kilobytes.
      done( legacy_manager->snapshotDirectoryInto( target ) );
    } ), Qt::QueuedConnection );
  } );
#endif
}

QStringList ServiceHost::liveDatabasePaths() const
{
  if( m_databasePath.isEmpty() || m_databasePath == QStringLiteral( ":memory:" ) )
    return {};
  QStringList paths{ m_databasePath, QFileInfo( m_databasePath ).absolutePath() + QStringLiteral( "/beecache.db" ) };
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( !m_legacyDatabasePath.isEmpty() && m_legacyDatabasePath != QStringLiteral( ":memory:" ) )
    paths << m_legacyDatabasePath;
#endif
  return paths;
}

void ServiceHost::stopChatSearches()
{
  m_currentChatSearchId = QUuid();
  const QHash<QUuid, QFutureWatcher<QList<QUuid>>*> watchers = std::exchange( m_chatSearches, {} );
  for( QFutureWatcher<QList<QUuid>>* watcher : watchers )
  {
    watcher->disconnect( this );
    watcher->cancel();
    watcher->waitForFinished(); // a job reads the file: none may outlive the close or a rename aside
    delete watcher;
  }
  if( !watchers.isEmpty() )
    qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "stopped" << watchers.size() << "chat search(es) before closing the database";
}

void ServiceHost::wireCoreAndDatabase()
{
  // Direct connection (both m_core and `this` live on the main thread):
  // the findUser() lookup below must happen here, synchronously, on
  // Core's own thread -- UserManager isn't safe to touch from the
  // database thread. Only the resulting, already-copied User value
  // crosses the thread boundary, through the write lane
  // (DatabaseTaskRunner::postWrite(), callable from this thread): every
  // write of this class goes there in posting order, committed together,
  // and every read is a task that drains the lane first.
  const auto save_user = [ this ]( VNumber user_id )
  {
    const User user = m_core.userManager().findUser( user_id );
    if( !user.isValid() || user.isLocal() )
      return;

    if( !mp_databaseTaskRunner )
      return; // userUpdated() fired while the database thread isn't running

    // **One task per user while it waits, not one per signal**
    // (PendingUserSaves): a newer userUpdated only replaces the state
    // the waiting task will write. An avatar-only change still re-saves
    // profile/preferences too, since userUpdated() is deliberately one
    // generic signal, not one per aggregate (see its own class comment).
    const quint64 ticket = mp_pendingUserSaves->offer( user );
    if( ticket == 0 )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    std::shared_ptr<PendingUserSaves> pending_saves = mp_pendingUserSaves;
    task_runner->postWrite( [ pending_saves, user_id, ticket ]( DatabaseInterface* db )
    {
      if( const std::optional<User> latest = pending_saves->take( user_id, ticket ) )
        db->saveUser( *latest );
    } );
  };
  connect( &m_core, &Core::userUpdated, this, save_user );
  connect( &m_core, &Core::userSaveRequested, this, save_user ); // the same row, nothing to show

  // Same direct-connection shape as userUpdated() above, minus the
  // findUser() lookup -- there is nothing left to look up once the user is
  // already gone from m_core.userManager(), see Core::removeInactiveUsers().
  connect( &m_core, &Core::userRemoved, this, [ this ]( VNumber user_id )
  {
    if( !mp_databaseTaskRunner )
      return; // userRemoved() fired while the database thread isn't running

    mp_pendingUserSaves->drop( user_id ); // its waiting save, if any, must not write the row back
    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ user_id ]( DatabaseInterface* db ) { db->removeUser( user_id ); } );
  } );

  connect( &m_core, &Core::groupUpdated, this, [ this ]( VNumber group_id )
  {
    const Group group = m_core.groupManager().findGroup( group_id );
    if( !group.isValid() || group.groupType() != Group::CustomGroup )
      return;

    if( !mp_databaseTaskRunner )
      return; // groupUpdated() fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ group ]( DatabaseInterface* db ) { db->saveGroup( group ); } );
  } );

  // Same fire-and-forget shape as userUpdated()/groupUpdated() above, minus
  // any findX() lookup -- Core::onPeerConnected() already builds the full
  // KnownAddress value itself before emitting.
  connect( &m_core, &Core::knownAddressPersistRequested, this, [ this ]( const KnownAddress& known_address )
  {
    if( !mp_databaseTaskRunner )
      return; // knownAddressPersistRequested() fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    const KnownAddressRetention retention = knownAddressRetentionOf( m_core.dialConfig() );
    const QDateTime now = m_core.clockGuard().nowUtc();
    task_runner->postWrite( [ known_address, retention, now ]( DatabaseInterface* db ) { db->saveKnownAddress( known_address, retention, now ); } );
  } );

  // Same fire-and-forget shape as knownAddressPersistRequested() above.
  connect( &m_core, &Core::knownAddressesDeleteRequested, this, [ this ]( const QList<KnownAddress>& rows )
  {
    if( mp_databaseTaskRunner )
      mp_databaseTaskRunner->postWrite( [ rows ]( DatabaseInterface* db ) { db->deleteKnownAddresses( rows ); } );
  } );

  // Same fire-and-forget shape as knownAddressPersistRequested() above.
  connect( &m_core, &Core::blockedUserPersistRequested, this, [ this ]( const BlockedUser& blocked_user )
  {
    if( !mp_databaseTaskRunner )
      return; // blockedUserPersistRequested() fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ blocked_user ]( DatabaseInterface* db ) { db->saveBlockedUser( blocked_user ); } );
  } );

  // Same fire-and-forget shape: the invitations we accepted and whose
  // group has not arrived yet.
  connect( &m_core, &Core::groupAcceptancePersistRequested, this, [ this ]( const GroupAcceptance& acceptance )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ acceptance ]( DatabaseInterface* db ) { db->saveGroupAcceptance( acceptance ); } );
  } );

  connect( &m_core, &Core::groupAcceptanceRemovalRequested, this, [ this ]( const QUuid& group_uuid )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ group_uuid ]( DatabaseInterface* db ) { db->removeGroupAcceptance( group_uuid ); } );
  } );

  // Same shape: the composer's unsent text of each chat, debounced by Core.
  connect( &m_core, &Core::chatDraftPersistRequested, this, [ this ]( const ChatDraft& draft )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ draft ]( DatabaseInterface* db ) { db->saveChatDraft( draft ); } );
  } );

  connect( &m_core, &Core::chatDraftRemovalRequested, this, [ this ]( VNumber chat_id )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ chat_id ]( DatabaseInterface* db ) { db->deleteChatDraft( chat_id ); } );
  } );

  // Same shape: the user's preset messages, each change written as it is made.
  connect( &m_core.presetMessages(), &PresetMessageList::presetMessageSaveRequested, this, [ this ]( const PresetMessage& preset, int position )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ preset, position ]( DatabaseInterface* db ) { db->savePresetMessage( preset, position ); } );
  } );

  connect( &m_core.presetMessages(), &PresetMessageList::presetMessageRemovalRequested, this, [ this ]( VNumber id )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ id ]( DatabaseInterface* db ) { db->removePresetMessage( id ); } );
  } );

  connect( &m_core.presetMessages(), &PresetMessageList::presetMessageOrderSaveRequested, this, [ this ]( const QList<VNumber>& ids )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ ids ]( DatabaseInterface* db ) { db->savePresetMessageOrder( ids ); } );
  } );

  // Same shape: a plugin's Durable messages awaiting their receipt.
  connect( &m_core.pluginHost(), &PluginHost::outboxEntrySaveRequested, this, [ this ]( const PluginOutboxEntry& entry )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ entry ]( DatabaseInterface* db ) { db->savePluginOutboxEntry( entry ); } );
  } );

  connect( &m_core.pluginHost(), &PluginHost::outboxEntryRemovalRequested, this, [ this ]( const QUuid& session_uuid, const QUuid& recipient_uuid, quint32 sequence )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ session_uuid, recipient_uuid, sequence ]( DatabaseInterface* db ) { db->removePluginOutboxEntry( session_uuid, recipient_uuid, sequence ); } );
  } );

  // And the record of every persistent plugin session.
  connect( &m_core.pluginHost(), &PluginHost::sessionSaveRequested, this, [ this ]( const PluginSession& session )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ session ]( DatabaseInterface* db ) { db->savePluginSession( session ); } );
  } );

  connect( &m_core.pluginHost(), &PluginHost::sessionRemovalRequested, this, [ this ]( const QUuid& session_uuid )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ session_uuid ]( DatabaseInterface* db ) { db->removePluginSession( session_uuid ); } );
  } );

  connect( &m_core, &Core::blockedUserRemovalRequested, this, [ this ]( const QUuid& user_uuid )
  {
    if( !mp_databaseTaskRunner )
      return; // blockedUserRemovalRequested() fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ user_uuid ]( DatabaseInterface* db ) { db->removeBlockedUser( user_uuid ); } );
  } );

  // Unlike userUpdated()/groupUpdated() above, no findX() lookup is
  // needed here: chatMessageAdded() already carries the value directly,
  // since there is no in-memory chat-message repository to look back up
  // (see DatabaseInterface::loadChatMessages()'s own already-paginated
  // signature). A new message only -- its later changes are operations of
  // their own, below. Still fire-and-forget (no blocking round trip), but
  // reports a deferred outcome back -- see
  // Core::onChatMessagePersistenceDeferred()'s own doc comment for why
  // this is the missing half of the low-disk-space handling, which only
  // ever covered the *received*-message round trip below.
  //
  // isPersistent() is checked here, not inside Core itself, for the same
  // reason every other database write in this file lives in ServiceHost
  // rather than Core: a locally-synthesized, never-saved notification
  // (see ChatMessage::isPersistent()'s own doc comment) still needs to
  // reach chatMessageAdded()'s other consumers (ChatMessageListModel, an
  // unread-count bump, ...) exactly like any other message -- only the
  // database write itself is skipped.
  connect( &m_core, &Core::chatMessageAdded, this, [ this ]( const ChatMessage& message )
  {
    if( !message.isPersistent() )
      return;

    if( !mp_databaseTaskRunner )
      return; // chatMessageAdded() fired while the database thread isn't running

    const int queued_active_day = m_core.activeDayCalendar().today(); // the day its recipients start waiting, read here on the main thread
    auto outcome = std::make_shared<ChatMessageSaveOutcome>();
    mp_databaseTaskRunner->postWrite( [ outcome, message, queued_active_day ]( DatabaseInterface* db ) { *outcome = db->saveChatMessage( message, queued_active_day ); },
                                      [ this, outcome, message ]( bool committed )
    {
      if( committed && outcome->deferred )
        QMetaObject::invokeMethod( &m_core, ThreadHandOff::wrap( [ this, message ]() { m_core.onChatMessagePersistenceDeferred( message ); } ), Qt::QueuedConnection );
    } );
  } );

  // Same fire-and-forget shape as chatMessageAdded() just above -- no
  // in-memory FileTransferRecord repository to look up, no disk-space
  // deferral (see DatabaseInterface::saveFileTransfer()'s own doc comment
  // for why this table doesn't need it the way chat messages do).
  connect( &m_core, &Core::fileTransferRecordChanged, this, [ this ]( const FileTransferRecord& record )
  {
    if( !mp_databaseTaskRunner )
      return; // fileTransferRecordChanged() fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ record ]( DatabaseInterface* db ) { db->saveFileTransfer( record ); } );
  } );

  // The narrow, state-only counterpart to fileTransferRecordChanged() just
  // above -- see DatabaseInterface::updateFileTransferState()'s own doc
  // comment for why a reactive handler with no resident copy of a row's
  // other fields must use this instead of a full upsert.
  connect( &m_core, &Core::fileTransferStateChanged, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state, FileTransferHold held_by )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ message_id, peer_uuid, direction, state, held_by ]( DatabaseInterface* db )
    {
      db->updateFileTransferState( message_id, peer_uuid, direction, state, held_by );
    } );
  } );

  // Why the peer rejected one of our offers, recorded beside the Rejected
  // state just above, so a restart still says why (queued after it).
  connect( &m_core, &Core::fileTransferRejected, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ message_id, peer_uuid, reason ]( DatabaseInterface* db )
    {
      db->updateFileTransferRejectReason( message_id, peer_uuid, FileTransferRecord::Direction::Send, reason );
    } );
  } );

  // A Send row whose original is not the file offered keeps why (beside its
  // Failed, queued just before): the bubble's "Send the changed file".
  connect( &m_core, &Core::fileTransferSourceEnded, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason )
  {
    if( !mp_databaseTaskRunner )
      return;

    mp_databaseTaskRunner->postWrite( [ message_id, peer_uuid, reason ]( DatabaseInterface* db )
    {
      db->updateFileTransferRejectReason( message_id, peer_uuid, FileTransferRecord::Direction::Send, reason );
    } );
  } );

  // The sender can no longer send a file this side was downloading: the
  // Receive row keeps why (beside its Failed, queued just before), then
  // Core reads the row back to remove a partial file no retry will finish.
  connect( &m_core, &Core::fileTransferUnavailable, this, [ this ]( const QUuid& message_id, const QUuid& peer_uuid )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, peer_uuid ]()
    {
      // Runs on the database thread from here on.
      FileTransferRecord record;
      task_runner->executeTask( [ &record, message_id, peer_uuid ]( DatabaseInterface* db )
      {
        db->updateFileTransferRejectReason( message_id, peer_uuid, FileTransferRecord::Direction::Receive, FileTransferControlPayload::Reason::NoLongerAvailable );
        record = db->loadFileTransfer( message_id, peer_uuid, FileTransferRecord::Direction::Receive );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferUnavailableRowLoaded, Qt::QueuedConnection, record );
    }, Qt::QueuedConnection );
  } );

  // The narrow, checkpoint-only counterpart to fileTransferRecordChanged() --
  // same reasoning as fileTransferStateChanged() above.
  connect( &m_core, &Core::fileTransferCheckpointChanged, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_checkpoint )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ message_id, peer_uuid, direction, bytes_checkpoint ]( DatabaseInterface* db )
    {
      db->updateFileTransferCheckpoint( message_id, peer_uuid, direction, bytes_checkpoint );
    } );
  } );

#if !defined( QT_NO_DEBUG )
  // Testing only (Core::dieAfterReceiveCheckpointForTest()): a plain task,
  // never a write of the lane -- a task drains the lane first, so the
  // checkpoint posted before it is committed, and the process ends right
  // after that. Absent from a release build, where nothing can arm it.
  connect( &m_core, &Core::terminationAfterDatabaseRequestedForTest, this, [ this ]( FileSizeType bytes_checkpoint )
  {
    if( !mp_databaseTaskRunner )
    {
      qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "cannot die after checkpoint" << bytes_checkpoint << "as armed: no database thread to save it behind";
      return;
    }

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ task_runner, bytes_checkpoint ]()
    {
      task_runner->executeTask( [ bytes_checkpoint ]( DatabaseInterface* )
      {
        // Deliberately a raw stderr write, not a logging category: it must
        // reach the harness's stderr file before the process ends, whatever
        // the category filter or the log file's buffering (the test harness
        // parses it).
        std::fprintf( stderr, "die_after_receive_checkpoint: terminating after checkpoint %lld saved\n", static_cast<long long>( bytes_checkpoint ) );
        std::fflush( stderr );
        terminateAbruptlyForTest();
      } );
    }, Qt::QueuedConnection );
  } );
#endif

  // The read half of streaming actually starting (Core::streamActiveSendTransfers()'s
  // own precondition): a Send-side row's localPath/fileSize aren't kept
  // resident once finishSendingFile() first persists them, so an incoming
  // FileTransferRequest needs this round trip before any bytes can flow.
  connect( &m_core, &Core::fileTransferLookupRequested, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, VNumber requester_id, FileSizeType requested_offset )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, peer_uuid, direction, requester_id, requested_offset ]()
    {
      // Runs on the database thread from here on.
      FileTransferRecord record;
      task_runner->executeTask( [ &record, message_id, peer_uuid, direction ]( DatabaseInterface* db )
      {
        record = db->loadFileTransfer( message_id, peer_uuid, direction );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferSendLookupCompleted, Qt::QueuedConnection, record, requester_id, requested_offset );
    }, Qt::QueuedConnection );
  } );

  // A retry: the requester's own Send row, and whether its message is
  // still here or was deleted for everyone (Core::onFileTransferRetryRequestLookupCompleted()).
  connect( &m_core, &Core::fileTransferRetryRequestLookupRequested, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, VNumber requester_id, FileSizeType requested_offset )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, peer_uuid, requester_id, requested_offset ]()
    {
      // Runs on the database thread from here on.
      FileTransferRecord record;
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &record, &messages, message_id, peer_uuid ]( DatabaseInterface* db )
      {
        record = db->loadFileTransfer( message_id, peer_uuid, FileTransferRecord::Direction::Send );
        messages = db->loadChatMessagesByUuids( { message_id } );
      } );
      const bool message_known = !messages.isEmpty();
      const bool message_deleted = message_known && messages.first().isDeleted();
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferRetryRequestLookupCompleted, Qt::QueuedConnection,
        message_id, requester_id, requested_offset, record, message_known, message_deleted );
    }, Qt::QueuedConnection );
  } );

  // retryFileTransfer()'s read: every row of the message, its Receive one retried.
  connect( &m_core, &Core::fileTransferRetryLookupRequested, this, [ this ]( const QUuid& message_id )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id ]()
    {
      // Runs on the database thread from here on.
      QList<FileTransferRecord> records;
      task_runner->executeTask( [ &records, message_id ]( DatabaseInterface* db ) { records = db->loadFileTransfersByMessageId( message_id ); } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferRetryLookupCompleted, Qt::QueuedConnection, message_id, records );
    }, Qt::QueuedConnection );
  } );

  // The read half of the receive-side dedup check
  // (Core::processIncomingAttachment()) -- same request/slot-reply
  // shape as chatReadMarkRequested()/readCursorCheckRequested() above,
  // since Core has real work left to do with the result, not just
  // relaying it to a UI listener.
  connect( &m_core, &Core::fileTransferDedupCheckRequested, this, [ this ]( const QUuid& message_id, const QByteArray& content_hash, const QUuid& sender_uuid )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, content_hash, sender_uuid ]()
    {
      // Runs on the database thread from here on.
      FileTransferRecord existing_completed_record;
      task_runner->executeTask( [ &existing_completed_record, content_hash, sender_uuid ]( DatabaseInterface* db )
      {
        existing_completed_record = db->findCompletedFileTransferByContentHash( content_hash, sender_uuid );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferDedupCheckCompleted, Qt::QueuedConnection, message_id, existing_completed_record );
    }, Qt::QueuedConnection );
  } );

  // The sender's own counterpart: whether the content about to be offered is
  // still on its way in this chat (Core::onFileTransferSendDuplicateCheckCompleted()).
  connect( &m_core, &Core::fileTransferSendDuplicateCheckRequested, this, [ this ]( const QUuid& message_id, const QByteArray& content_hash, VNumber chat_id )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, content_hash, chat_id ]()
    {
      // Runs on the database thread from here on.
      QList<FileTransferRecord> unfinished_send_records;
      task_runner->executeTask( [ &unfinished_send_records, content_hash, chat_id ]( DatabaseInterface* db )
      {
        unfinished_send_records = db->findUnfinishedSendFileTransfersInChatByContentHash( content_hash, chat_id );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferSendDuplicateCheckCompleted, Qt::QueuedConnection, message_id, unfinished_send_records );
    }, Qt::QueuedConnection );
  } );

  // The read half of resumeFileTransfer() and
  // onFileTransferActiveRowsForPeerLoaded() -- pausing discards everything
  // but peer/direction, so resuming needs the full row back before it can
  // truncate/reopen/re-request.
  connect( &m_core, &Core::fileTransferResumeRequested, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, peer_uuid, direction ]()
    {
      // Runs on the database thread from here on.
      FileTransferRecord record;
      task_runner->executeTask( [ &record, message_id, peer_uuid, direction ]( DatabaseInterface* db )
      {
        record = db->loadFileTransfer( message_id, peer_uuid, direction );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferResumeLookupCompleted, Qt::QueuedConnection, record );
    }, Qt::QueuedConnection );
  } );

  // The read half of cancelFileTransfer()'s paused-transfer branch -- same
  // shape as fileTransferResumeRequested() just above, needed only because
  // pausing discarded localPath (for a Receive-side row's partial-file
  // deletion).
  connect( &m_core, &Core::fileTransferCancelRequested, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, peer_uuid, direction ]()
    {
      // Runs on the database thread from here on.
      FileTransferRecord record;
      task_runner->executeTask( [ &record, message_id, peer_uuid, direction ]( DatabaseInterface* db )
      {
        record = db->loadFileTransfer( message_id, peer_uuid, direction );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferCancelLookupCompleted, Qt::QueuedConnection, record );
    }, Qt::QueuedConnection );
  } );

  // cancelFileTransfer()'s branch for an offer of ours no map holds (bug
  // 95): every row of the message, the recipients' rows among them.
  connect( &m_core, &Core::fileTransferSendOfferCancelRequested, this, [ this ]( const QUuid& message_id, const QUuid& peer_uuid )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, peer_uuid ]()
    {
      // Runs on the database thread from here on.
      QList<FileTransferRecord> records;
      task_runner->executeTask( [ &records, message_id ]( DatabaseInterface* db )
      {
        records = db->loadFileTransfersByMessageId( message_id );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferSendOfferCancelLookupCompleted, Qt::QueuedConnection, message_id, peer_uuid, records );
    }, Qt::QueuedConnection );
  } );

  // The terminal half of a cancel. **The row stays, marked Canceled**: a
  // history loaded after a restart must read the transfer as canceled,
  // never as a fresh offer. The message's own deletion removes it later,
  // as it does a Completed or Rejected row.
  connect( &m_core, &Core::fileTransferRecordRemoved, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    task_runner->postWrite( [ message_id, peer_uuid, direction ]( DatabaseInterface* db )
    {
      db->updateFileTransferState( message_id, peer_uuid, direction, FileTransferState::Canceled );
    } );
  } );

  // The reconnect-triggered auto-resume scan: loadActiveFileTransfers() has
  // no peer-scoped variant of its own, so filtering to peer_uuid happens
  // here rather than adding one just for this single caller.
  connect( &m_core, &Core::fileTransferActiveRowsForPeerRequested, this, [ this ]( VNumber peer_id, const QUuid& peer_uuid )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, peer_id, peer_uuid ]()
    {
      // Runs on the database thread from here on.
      QList<FileTransferRecord> records_for_peer;
      task_runner->executeTask( [ &records_for_peer, peer_uuid ]( DatabaseInterface* db )
      {
        const QList<FileTransferRecord> all_active = db->loadActiveFileTransfers();
        for( const FileTransferRecord& record : all_active )
        {
          if( record.peerUuid == peer_uuid )
            records_for_peer.append( record );
        }
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferActiveRowsForPeerLoaded, Qt::QueuedConnection, peer_id, records_for_peer );
    }, Qt::QueuedConnection );
  } );

  // The rows a peer's final acks (Send) or stray chunks (Receive) were
  // about, many in one task (Core::onFileTransferRowsLookupCompleted()).
  connect( &m_core, &Core::fileTransferRowsLookupRequested, this,
    [ this ]( VNumber peer_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, const QList<QUuid>& message_ids )
  {
    // Always answered, with nothing when there is no database: the ids
    // stay in flight until then, and the batcher bounds them per peer.
    if( !mp_databaseTaskRunner )
    {
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferRowsLookupCompleted, Qt::QueuedConnection, peer_id, direction, message_ids,
                                 QList<FileTransferRecord>() );
      return;
    }

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, peer_id, peer_uuid, direction, message_ids ]()
    {
      // Runs on the database thread from here on.
      QList<FileTransferRecord> records;
      task_runner->executeTask( [ &records, peer_uuid, direction, &message_ids ]( DatabaseInterface* db )
      {
        for( const QUuid& message_id : message_ids )
        {
          const FileTransferRecord record = db->loadFileTransfer( message_id, peer_uuid, direction );
          if( record.state != FileTransferState::None )
            records.append( record );
        }
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferRowsLookupCompleted, Qt::QueuedConnection, peer_id, direction, message_ids, records );
    }, Qt::QueuedConnection );
  } );

  // The downloads whose final ack goes to a peer again (Core::resendFinalFileChunkAcksTo()).
  connect( &m_core, &Core::fileTransferCompletedDownloadsRequested, this, [ this ]( VNumber peer_id, const QUuid& peer_uuid, int max_age_days )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ this, task_runner, peer_id, peer_uuid, max_age_days ]()
    {
      // Runs on the database thread from here on.
      QList<FileTransferRecord> records;
      task_runner->executeTask( [ &records, peer_uuid, max_age_days ]( DatabaseInterface* db ) { records = db->loadCompletedDownloadsFrom( peer_uuid, max_age_days ); } );
      Core* core = &m_core;
      QMetaObject::invokeMethod( core, ThreadHandOff::wrap( [ core, peer_id, records ]() { core->onFileTransferCompletedDownloadsLoaded( peer_id, records ); } ),
                                 Qt::QueuedConnection );
    } ), Qt::QueuedConnection );
  } );

  // Backs the console's list_file_transfers/get_file_transfer commands --
  // same "pure read, no decision for Core to make" shape as
  // chatHistoryRequested below, so the database-thread lambda invokes
  // Core::fileTransferListLoaded() directly.
  connect( &m_core, &Core::fileTransferListRequested, this,
    [ this ]( const QUuid& request_id, const QUuid& message_id_filter )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running -- the caller's own wait simply times out, see ConsoleServer::waitForFileTransfers()

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QElapsedTimer posted;
    posted.start();
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, request_id, message_id_filter, posted ]()
    {
      // Runs on the database thread from here on.
      const qint64 queued_msecs = posted.elapsed();
      QList<FileTransferRecord> records;
      task_runner->executeTask( [ &records, message_id_filter ]( DatabaseInterface* db )
      {
        records = message_id_filter.isNull() ? db->loadActiveFileTransfers() : db->loadFileTransfersByMessageId( message_id_filter );
      } );
      if( posted.elapsed() > c_slowDatabaseAnswerMsecs )
        qCDebug( lcDatabase ) << qPrintable( objectName() ) << "the file transfer list waited" << queued_msecs << "ms in the database thread's queue and was answered after" << posted.elapsed() << "ms";
      QMetaObject::invokeMethod( &m_core, &Core::fileTransferListLoaded, Qt::QueuedConnection, request_id, records );
    }, Qt::QueuedConnection );
  } );

  // The offer-expiry sweep -- same pure-read, invoke-the-signal-directly
  // shape as fileTransferListRequested just above.
  connect( &m_core, &Core::fileTransferOfferSweepRequested, this, [ this ]( int today_active_day, int ttl_active_days )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running -- simply tries again on the next throttled tick

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, today_active_day, ttl_active_days ]()
    {
      // Runs on the database thread from here on.
      QList<FileTransferRecord> expired_records;
      task_runner->executeTask( [ &expired_records, today_active_day, ttl_active_days ]( DatabaseInterface* db )
      {
        // Stamp first, then read: a row written before the column existed
        // starts counting today instead of expiring at once on a date
        // nobody may trust.
        db->stampUnstampedOfferedFileTransfers( today_active_day );
        expired_records = db->loadExpiredOfferedFileTransfers( today_active_day, ttl_active_days );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onFileTransferOfferSweepLoaded, Qt::QueuedConnection, expired_records );
    }, Qt::QueuedConnection );
  } );

  // Persist-on-completion: encrypts plaintext_bytes into beecache.db's
  // voice_message_vault, on the same database thread as every other
  // executeTask()/executeCacheTask() call above -- DatabaseCache itself
  // never leaves that thread, only its own connection name does
  // (DatabaseTaskRunner::m_cacheDatabase).
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A 5.x's voice note, whole in memory: made Opus on the thread pool, or
  // handed back as it came when it is no WAV this side reads.
  connect( &m_core, &Core::legacyVoiceConversionRequested, this, [ this ]( const QUuid& message_id, const QByteArray& wav )
  {
    const QPointer<Core> core = &m_core;
    const std::shared_ptr<const LegacyVoiceConverterInterface> converter = mp_legacyVoiceConverter;
    // **Deliberately one at a time**: a 5.x's note is taken without a click, and several at once would each hold
    // their WAV and their Opus together.
    mp_legacyVoicePool->start( [ core, converter, message_id, wav ]()
    {
      QByteArray waveform;
      qint64 duration_ms = 0;
      QByteArray note;
      try
      {
        note = converter ? converter->fromLegacyWav( wav, &waveform, &duration_ms ) : QByteArray();
      }
      catch( const std::bad_alloc& )
      {
        // The last guard: a pool's job that throws ends the process. The note is kept as it came.
        qCWarning( lcServiceHost ) << "ServiceHost: no memory to convert the 5.x's voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) )
                            << "-- kept as it came";
        note.clear();
        waveform.clear();
      }
      const bool converted = !note.isEmpty();
      if( core )
        QMetaObject::invokeMethod( core, &Core::onLegacyVoiceConverted, Qt::QueuedConnection, message_id, converted ? note : wav, converted, waveform, duration_ms );
    } );
  } );
  // A voice note toward a 5.x: the WAV's size and SHA-256 for the offer,
  // made from the vault on the thread pool and dropped at once.
  connect( &m_core, &Core::legacyVoiceFactsRequested, this, [ this ]( const QUuid& message_id, const QByteArray& content_hash )
  {
    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    const QPointer<Core> core = &m_core;
    const std::shared_ptr<const LegacyVoiceConverterInterface> converter = mp_legacyVoiceConverter;
    if( !task_runner || !converter )
    {
      QMetaObject::invokeMethod( core, &Core::onLegacyVoiceFactsReady, Qt::QueuedConnection, message_id, qint64( 0 ), QByteArray() );
      return;
    }
    const std::shared_ptr<QThreadPool> pool = mp_legacyVoicePool;
    QMetaObject::invokeMethod( task_runner, [ task_runner, core, converter, message_id, content_hash, pool ]()
    {
      QByteArray note;
      task_runner->executeCacheTask( [ &note, &content_hash ]( DatabaseCache* cache_db ) { note = cache_db->loadPlayableVoice( content_hash ); } );
      pool->start( [ core, converter, message_id, note = std::move( note ) ]()
      {
        // A note longer than a 5.x shows goes as an ordinary file: told by a size of -1, nothing decoded.
        if( !note.isEmpty() && converter->isTooLongForALegacyVoiceNote( note ) )
        {
          if( core )
            QMetaObject::invokeMethod( core, &Core::onLegacyVoiceFactsReady, Qt::QueuedConnection, message_id, Core::c_legacyVoiceTooLong, QByteArray() );
          return;
        }
        const QByteArray wav = legacyWavOf( converter.get(), note, message_id );
        const QByteArray wav_sha256 = wav.isEmpty() ? QByteArray() : QCryptographicHash::hash( wav, QCryptographicHash::Sha256 );
        if( core )
          QMetaObject::invokeMethod( core, &Core::onLegacyVoiceFactsReady, Qt::QueuedConnection, message_id, static_cast<qint64>( wav.size() ), wav_sha256 );
      } );
    }, Qt::QueuedConnection );
  } );
#endif

  connect( &m_core, &Core::voiceMessageCachePersistRequested, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, const QByteArray& content_hash,
      const QString& file_name, FileSizeType file_size, const QString& temp_path_to_remove_on_success, const QByteArray& plaintext_bytes )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, peer_uuid, direction, content_hash, file_name, file_size,
      temp_path_to_remove_on_success, plaintext_bytes ]()
    {
      // Runs on the database thread from here on. A sent note was vaulted
      // when it was offered: the same hash is the same bytes, so a key read
      // spares the encryption and the write.
      bool ok = false;
      task_runner->executeCacheTask( [ &ok, &content_hash, &plaintext_bytes ]( DatabaseCache* cache_db )
      {
        ok = cache_db->hasVaultEntry( content_hash ) || cache_db->saveVaultEntry( content_hash, plaintext_bytes, VaultKind::Voice );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onVoiceMessageCachePersistCompleted, Qt::QueuedConnection,
        message_id, peer_uuid, direction, content_hash, file_name, file_size, temp_path_to_remove_on_success, ok );
    }, Qt::QueuedConnection );
  } );

  // A reduced or converted picture's copy, settled everywhere: out of the
  // vault, its pages given back. The rows are asked first, on the same
  // queue as the state that settled them.
  connect( &m_core, &Core::createdCopyReleaseCheckRequested, this, [ this ]( const QUuid& message_id, const QList<QUuid>& settled_peer_uuids )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    const QString host_name = objectName(); // read here, never from the database thread
    QMetaObject::invokeMethod( task_runner, [ task_runner, host_name, message_id, settled_peer_uuids ]()
    {
      QByteArray content_hash;
      task_runner->executeTask( [ &content_hash, &message_id, &settled_peer_uuids ]( DatabaseInterface* db )
      {
        content_hash = db->settledCreatedCopyHash( message_id, settled_peer_uuids );
      } );
      if( content_hash.isEmpty() )
        return;
      task_runner->executeCacheTask( [ &content_hash, &host_name ]( DatabaseCache* cache_db )
      {
        DeleteMeasure measure = cache_db->beginDelete( DeleteTaskLog::Kind::VoiceNote );
        if( !cache_db->removeVaultEntry( content_hash ) )
          return;
        qCDebug( lcServiceHost ) << qPrintable( host_name ) << "a reduced or converted copy left the vault: every recipient settled" << content_hash.toHex().left( 16 );
        (void)measure.finish( 1 );
      } );
    }, Qt::QueuedConnection );
  } );

  // A file BeeBEEP made, put in the vault before it is offered
  // (Core::createdFileVaultStoreRequested()): the same hash is the same
  // bytes, so a row already there is kept, without encrypting again.
  connect( &m_core, &Core::createdFileVaultStoreRequested, this, [ this ]( const QUuid& message_id, const QByteArray& content_hash, const QByteArray& plaintext_bytes, VaultKind kind )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_id, content_hash, plaintext_bytes, kind ]()
    {
      bool ok = false;
      task_runner->executeCacheTask( [ &ok, &content_hash, &plaintext_bytes, kind ]( DatabaseCache* cache_db )
      {
        ok = cache_db->hasVaultEntry( content_hash ) || cache_db->saveVaultEntry( content_hash, plaintext_bytes, kind );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onCreatedFileVaultStoreCompleted, Qt::QueuedConnection, message_id, ok );
    }, Qt::QueuedConnection );
  } );

  // A picture attachment's thumbnail, made by the interface: written once
  // per hash, fire-and-forget.
  connect( &m_core, &Core::attachmentThumbnailStoreRequested, this, [ this ]( const QByteArray& content_hash, const QByteArray& thumbnail_bytes )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    const QString host_name = objectName(); // read here, never from the database thread
    QMetaObject::invokeMethod( task_runner, [ task_runner, host_name, content_hash, thumbnail_bytes ]()
    {
      bool ok = false;
      task_runner->executeCacheTask( [ &ok, &content_hash, &thumbnail_bytes ]( DatabaseCache* cache_db )
      {
        ok = cache_db->hasAttachmentThumbnail( content_hash ) || cache_db->saveAttachmentThumbnail( content_hash, thumbnail_bytes );
      } );
      if( !ok )
        qCWarning( lcServiceHost ) << qPrintable( host_name ) << "unable to store the thumbnail of attachment" << content_hash.toHex();
    }, Qt::QueuedConnection );
  } );

  // Its read half: Core::requestAttachmentThumbnail()'s round trip.
  connect( &m_core, &Core::attachmentThumbnailFetchRequested, this, [ this ]( const QByteArray& content_hash )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, content_hash ]()
    {
      // Runs on the database thread from here on.
      QByteArray thumbnail_bytes;
      task_runner->executeCacheTask( [ &thumbnail_bytes, &content_hash ]( DatabaseCache* cache_db )
      {
        thumbnail_bytes = cache_db->loadAttachmentThumbnail( content_hash );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onAttachmentThumbnailFetchCompleted, Qt::QueuedConnection,
        content_hash, thumbnail_bytes, !thumbnail_bytes.isNull() );
    }, Qt::QueuedConnection );
  } );

  // A forwarded attachment's message and rows (Core::findAttachmentForwardSource(), Core::forwardVaultAttachment()).
  connect( &m_core, &Core::attachmentLookupRequested, this, [ this ]( const QUuid& source_message_uuid )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, source_message_uuid ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      QList<FileTransferRecord> records;
      task_runner->executeTask( [ &messages, &records, source_message_uuid ]( DatabaseInterface* db )
      {
        messages = db->loadChatMessagesByUuids( { source_message_uuid } );
        records = db->loadFileTransfersByMessageId( source_message_uuid );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onAttachmentLookupCompleted, Qt::QueuedConnection, source_message_uuid, messages, records );
    }, Qt::QueuedConnection );
  } );

  // The read half of a voice note found again to serve a retry
  // (Core::recoverSendBytes()): the playback's own query, its own answer.
  connect( &m_core, &Core::vaultFetchRequested, this, [ this ]( const QByteArray& content_hash )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, content_hash ]()
    {
      // Runs on the database thread from here on.
      QByteArray plaintext_bytes;
      task_runner->executeCacheTask( [ &plaintext_bytes, &content_hash ]( DatabaseCache* cache_db )
      {
        plaintext_bytes = cache_db->loadPlayableVoice( content_hash );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onVaultFetchCompleted, Qt::QueuedConnection,
        content_hash, plaintext_bytes, !plaintext_bytes.isNull() );
    }, Qt::QueuedConnection );
  } );

  // The read half of requestVoiceMessagePlaybackBytes() --
  // VoicePlaybackController's own fetch-for-playback round trip.
  connect( &m_core, &Core::voiceMessagePlaybackFetchRequested, this, [ this ]( const QByteArray& content_hash )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, content_hash ]()
    {
      // Runs on the database thread from here on.
      QByteArray plaintext_bytes;
      task_runner->executeCacheTask( [ &plaintext_bytes, &content_hash ]( DatabaseCache* cache_db )
      {
        plaintext_bytes = cache_db->loadPlayableVoice( content_hash ); // a voice note, or an archive's voice message
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onVoiceMessagePlaybackFetchCompleted, Qt::QueuedConnection,
        content_hash, plaintext_bytes, !plaintext_bytes.isNull() );
    }, Qt::QueuedConnection );
  } );

  // The save-then-acknowledge half for an *incoming* ChatMessage (see
  // Core::onChatMessageReceived()/onChatMessageSaved()): unlike the
  // three connections above, this one reports back -- **only once the
  // transaction holding the save is committed**, so a DeliveryAck never
  // leaves for a message that is not durable. A failed commit answers a
  // failure: no ack, the sender tries again.
  connect( &m_core, &Core::chatMessageSaveRequested, this, [ this ]( const ChatMessage& message, bool keep_existing_row )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running -- the message stays tracked in Core's own m_inbox forever, unacknowledged; same accepted no-retry/expiry limitation already flagged for m_pendingDeliveryAcks

    const int queued_active_day = m_core.activeDayCalendar().today();
    auto outcome = std::make_shared<ChatMessageSaveOutcome>();
    mp_databaseTaskRunner->postWrite( [ outcome, message, keep_existing_row, queued_active_day ]( DatabaseInterface* db )
    {
      *outcome = keep_existing_row ? db->saveChatMessageIfAbsent( message ) : db->saveChatMessage( message, queued_active_day );
    },
    [ this, outcome, message_uuid = message.messageUuid() ]( bool committed )
    {
      QMetaObject::invokeMethod( &m_core, ThreadHandOff::wrap( [ this, message_uuid, saved = committed ? *outcome : ChatMessageSaveOutcome() ]()
      {
        m_core.onChatMessageSaved( message_uuid, saved );
      } ), Qt::QueuedConnection );
    } );
  } );

  // A pure read, unlike the four connections above -- Core has nothing to
  // decide with the result, so the database thread's lambda invokes
  // Core::chatHistoryLoaded() directly (a signal is an ordinary invokable
  // method once compiled) instead of going through a slot first, see that
  // signal's own doc comment.
  connect( &m_core, &Core::chatHistoryRequested, this,
    [ this ]( const QUuid& request_id, VNumber chat_id, VNumber oldest_message_id, int limit )
  {
    answerChatHistory( request_id, [ chat_id, oldest_message_id, limit ]( DatabaseInterface* db )
    {
      return db->loadChatMessages( chat_id, oldest_message_id, limit );
    } );
  } );

  // The page that reaches a search's match: counted, then loaded, in the
  // same database task -- one round trip whatever the distance.
  connect( &m_core, &Core::chatHistoryUntilRequested, this,
    [ this ]( const QUuid& request_id, VNumber chat_id, VNumber oldest_message_id, const QUuid& message_uuid )
  {
    answerChatHistory( request_id, [ chat_id, oldest_message_id, message_uuid ]( DatabaseInterface* db )
    {
      const qint64 count = db->countChatMessagesBetween( chat_id, oldest_message_id, message_uuid );
      if( count < 0 )
        return QList<ChatMessage>(); // gone meanwhile: the caller says so
      return db->loadChatMessages( chat_id, oldest_message_id, static_cast<int>( count ) + c_searchContextRows );
    } );
  } );

  // The search of a chat's history: a job in Qt's thread pool on a
  // read-only connection of its own, never the database thread's task.
  connect( &m_core, &Core::chatSearchRequested, this,
    [ this ]( const QUuid& request_id, VNumber chat_id, const ChatTextSearch& search, const VNumberSet& sender_ids, VNumber before_message_id )
  {
    ChatHistorySearchInput input;
    input.databasePath = m_databasePath;
    input.password = m_databasePassword;
    input.chatId = chat_id;
    input.search = search;
    input.senderIds = sender_ids;
    input.beforeMessageId = before_message_id;
    startChatSearch( request_id, input );
  } );
  connect( &m_core, &Core::chatSearchCancelRequested, this, [ this ]( const QUuid& request_id )
  {
    if( request_id == m_currentChatSearchId )
      m_currentChatSearchId = QUuid();
    if( QFutureWatcher<QList<QUuid>>* watcher = m_chatSearches.value( request_id ) )
      watcher->cancel();
  } );

  // The two markings of the local read: the database marks them and
  // answers which ones, then Core announces and acknowledges -- see
  // Core::onChatMessagesMarkedRead()'s own doc comment.
  connect( &m_core, &Core::chatReadMarkRequested, this, [ this ]( VNumber chat_id, const QDateTime& at )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    auto marks = std::make_shared<QList<ChatMessageReadMark>>();
    mp_databaseTaskRunner->postWrite( [ marks, chat_id, at ]( DatabaseInterface* db ) { *marks = db->markChatRead( chat_id, at ); },
                                      [ this, marks, chat_id, at ]( bool committed )
    {
      // Nothing announced, no receipt sent, for a mark that is not durable.
      QMetaObject::invokeMethod( &m_core, ThreadHandOff::wrap( [ this, chat_id, marked = committed ? *marks : QList<ChatMessageReadMark>(), at ]()
      {
        m_core.onChatMessagesMarkedRead( chat_id, marked, at );
      } ), Qt::QueuedConnection );
    } );
  } );

  connect( &m_core, &Core::messageReadMarkRequested, this, [ this ]( VNumber chat_id, const QUuid& message_uuid, const QDateTime& at )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    auto marks = std::make_shared<QList<ChatMessageReadMark>>();
    mp_databaseTaskRunner->postWrite( [ marks, message_uuid, at ]( DatabaseInterface* db ) { *marks = db->markMessagesRead( { message_uuid }, at ); },
                                      [ this, marks, chat_id, message_uuid, at ]( bool committed )
    {
      QMetaObject::invokeMethod( &m_core, ThreadHandOff::wrap( [ this, chat_id, message_uuid, marked = committed ? *marks : QList<ChatMessageReadMark>(), at ]()
      {
        m_core.onMessageMarkedRead( chat_id, message_uuid, marked, at );
      } ), Qt::QueuedConnection );
    } );
  } );

  // The lane's numbers, live: its next drain reads the batching; the
  // synchronous switch is a task of its own.
  connect( &m_core, &Core::databaseConfigChanged, this, [ this ]( const DatabaseConfig& database_config )
  {
    if( !mp_databaseTaskRunner )
      return; // start() reads them

    mp_databaseTaskRunner->setWriteBatching( database_config.databaseBatchWrites != 0, database_config.databaseBatchMaxWrites );
    mp_databaseTaskRunner->setSlowTaskLogMsecs( database_config.databaseSlowTaskLogMsecs );
    mp_databaseTaskRunner->setDeleteLogMsecs( database_config.deleteLogMsecs );
    const bool synchronous_normal = database_config.databaseSynchronousNormal != 0;
    const int hold_own_max = database_config.lowDiskHoldOwnMax;
    const int hold_per_sender = database_config.lowDiskHoldPerSender;
    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ task_runner, synchronous_normal, hold_own_max, hold_per_sender ]()
    {
      task_runner->executeTask( [ synchronous_normal, hold_own_max, hold_per_sender ]( DatabaseInterface* db )
      {
        db->setSynchronousNormal( synchronous_normal );
        db->setLowDiskHoldBounds( hold_own_max, hold_per_sender );
      } );
    }, Qt::QueuedConnection );
  } );

  // "Always delete data securely", live: both files' connections at once,
  // on the database thread (the PRAGMA is per connection).
  connect( &m_core, &Core::secureDeleteChanged, this, [ this ]( bool on )
  {
    if( !mp_databaseTaskRunner )
      return; // start() reads it

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ task_runner, on ]()
    {
      task_runner->executeTask( [ on ]( DatabaseInterface* db ) { db->setSecureDelete( on ); } );
      task_runner->executeCacheTask( [ on ]( DatabaseCache* cache_db ) { cache_db->setSecureDelete( on ); } );
    }, Qt::QueuedConnection );
  } );

  // Every change to a stored message is its own operation, never the
  // message rewritten: one write each, fire-and-forget, in the order Core
  // emitted them (the write lane keeps its posting order).
  const auto write = [ this ]( const std::function<void( DatabaseInterface* )>& operation )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    mp_databaseTaskRunner->postWrite( operation );
  };

  connect( &m_core, &Core::chatMessageReceiptChanged, this,
    [ write ]( VNumber chat_id, const QUuid& message_uuid, VNumber recipient_id, ChatMessage::ReceiptState state, const QDateTime& at,
               ChatMessageReceiptReason reason, const ChatMessageReceiptSummary& )
  {
    // A Read is announced only once the database applied it
    // (DatabaseInterface::markReadBy()): nothing left to write.
    if( state == ChatMessage::ReceiptState::Read )
      return;
    // Nor a copy given up for waiting too long: the database failed it
    // itself (DatabaseInterface::expireWaitingCopies()).
    if( reason == ChatMessageReceiptReason::WaitedTooLong )
      return;
    write( [ chat_id, message_uuid, recipient_id, state, at ]( DatabaseInterface* db ) { db->setReceiptState( message_uuid, chat_id, recipient_id, state, at ); } );
  } );

  connect( &m_core, &Core::chatMessageRecipientsWithdrawn, this,
    [ write ]( VNumber, const QUuid& message_uuid, const VNumberSet& recipient_ids, ChatMessageWithdrawalReason )
  {
    write( [ message_uuid, recipient_ids ]( DatabaseInterface* db ) { db->withdrawRecipients( message_uuid, recipient_ids ); } );
  } );

  connect( &m_core, &Core::chatMessageReactionChanged, this,
    [ write ]( VNumber, const QUuid& message_uuid, VNumber, VNumber reactor_id, const QString& emoji, bool is_removal, const QDateTime& at )
  {
    write( [ message_uuid, reactor_id, emoji, is_removal, at ]( DatabaseInterface* db )
    {
      if( is_removal )
        db->removeReaction( message_uuid, reactor_id );
      else
        db->setReaction( message_uuid, reactor_id, emoji, at );
    } );
  } );

  // The owed sets carry today's active day, read here on the main thread:
  // a new act's recipients start waiting on it (expireOwedActs()).
  connect( &m_core, &Core::chatMessageReactionPendingChanged, this,
    [ this, write ]( VNumber, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool is_removal, bool starts_waiting )
  {
    const int today_active_day = m_core.activeDayCalendar().today();
    write( [ message_uuid, recipient_ids, is_removal, today_active_day, starts_waiting ]( DatabaseInterface* db )
    {
      db->setReactionPending( message_uuid, recipient_ids, is_removal, today_active_day, starts_waiting );
    } );
  } );

  connect( &m_core, &Core::chatMessageStarredChanged, this, [ write ]( VNumber, const QUuid& message_uuid, bool starred )
  {
    write( [ message_uuid, starred ]( DatabaseInterface* db ) { db->setStarred( message_uuid, starred ); } );
  } );

  connect( &m_core, &Core::chatMessageVoicePlayed, this, [ write ]( VNumber, const QUuid& message_uuid )
  {
    write( [ message_uuid ]( DatabaseInterface* db ) { db->setVoicePlayed( message_uuid ); } );
  } );

  connect( &m_core, &Core::chatMessageVoiceConverted, this, [ write ]( const QUuid& message_uuid, const ChatMessageAttachment& converted )
  {
    write( [ message_uuid, converted ]( DatabaseInterface* db ) { db->setConvertedVoice( message_uuid, converted ); } );
  } );

  connect( &m_core, &Core::chatMessageCallLengthWritten, this, [ write ]( VNumber, const QUuid& message_uuid, qint64 msecs )
  {
    write( [ message_uuid, msecs ]( DatabaseInterface* db ) { db->setCallLength( message_uuid, msecs ); } );
  } );

  // The sender's changes to a message already sent: an edit, a deletion
  // for everyone (the words gone from the file, the freed pages given back
  // by the same task; the file_transfers rows of its attachment too, so a
  // later request for the file finds nothing to serve), and the change
  // outbox -- each its own write, in Core's order.
  connect( &m_core, &Core::chatMessageEdited, this,
    [ write ]( VNumber, const QUuid& message_uuid, const QString& text, const QList<ChatMention>& mentions, bool mentions_me, const QDateTime& edited_at,
               const QDateTime& change_shown_at )
  {
    write( [ message_uuid, text, mentions, mentions_me, edited_at, change_shown_at ]( DatabaseInterface* db )
    {
      db->editMessageText( message_uuid, text, mentions, mentions_me, edited_at, change_shown_at );
      static_cast<void>( db->reclaimFreedPages( 0 ) ); // the earlier words: with secure delete on, out of the WAL too
    } );
  } );

  connect( &m_core, &Core::chatMessageDeleted, this, [ write ]( VNumber, const QUuid& message_uuid, VNumber, const QDateTime& deleted_at, const QDateTime& change_shown_at )
  {
    write( [ message_uuid, deleted_at, change_shown_at ]( DatabaseInterface* db )
    {
      static_cast<void>( db->markDeletedForEveryone( message_uuid, deleted_at, change_shown_at ) );
      for( const FileTransferRecord& transfer : db->loadFileTransfersByMessageId( message_uuid ) )
        static_cast<void>( db->removeFileTransfer( transfer.messageId, transfer.peerUuid, transfer.direction ) );
      static_cast<void>( db->reclaimFreedPages( 0 ) );
    } );
  } );

  connect( &m_core, &Core::chatMessageChangePendingChanged, this,
    [ this, write ]( VNumber, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool starts_waiting )
  {
    const int today_active_day = m_core.activeDayCalendar().today();
    write( [ message_uuid, recipient_ids, today_active_day, starts_waiting ]( DatabaseInterface* db )
    {
      db->setChangePending( message_uuid, recipient_ids, today_active_day, starts_waiting );
    } );
  } );

  // The two reaction look-ups, the exact same single-uuid
  // loadChatMessagesByUuids() round-trip as messageReadMarkRequested()
  // just above -- Core holds no chat history, so both the local user's
  // own reaction and an incoming one first need the message's persisted
  // copy to apply to.
  connect( &m_core, &Core::reactionSendLookupRequested, this, [ this ]( const QUuid& message_uuid, const QString& emoji )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_uuid, emoji ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &messages, &message_uuid ]( DatabaseInterface* db )
      {
        messages = db->loadChatMessagesByUuids( { message_uuid } );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onReactionSendLookupCompleted, Qt::QueuedConnection, message_uuid, emoji, messages );
    }, Qt::QueuedConnection );
  } );

  connect( &m_core, &Core::reactionApplyLookupRequested, this, [ this ]( VNumber sender_user_id, VNumber chat_id, const QUuid& message_uuid, const QString& emoji, const QDateTime& timestamp )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, sender_user_id, chat_id, message_uuid, emoji, timestamp ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &messages, &message_uuid ]( DatabaseInterface* db )
      {
        messages = db->loadChatMessagesByUuids( { message_uuid } );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onReactionApplyLookupCompleted, Qt::QueuedConnection, sender_user_id, chat_id, message_uuid, emoji, timestamp, messages );
    }, Qt::QueuedConnection );
  } );

  // The three change look-ups, the reactions' single-uuid round trip: an
  // own edit or deletion is judged against the stored message, a received
  // one is applied to it; "Send again" below takes the same road.
  connect( &m_core, &Core::ownEditLookupRequested, this, [ this ]( const QUuid& message_uuid, const QString& text, const QList<QUuid>& mention_hints )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_uuid, text, mention_hints ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &messages, &message_uuid ]( DatabaseInterface* db ) { messages = db->loadChatMessagesByUuids( { message_uuid } ); } );
      QMetaObject::invokeMethod( &m_core, &Core::onOwnEditLookupCompleted, Qt::QueuedConnection, message_uuid, text, mention_hints, messages );
    }, Qt::QueuedConnection );
  } );

  connect( &m_core, &Core::ownDeleteLookupRequested, this, [ this ]( const QUuid& message_uuid )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_uuid ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &messages, &message_uuid ]( DatabaseInterface* db ) { messages = db->loadChatMessagesByUuids( { message_uuid } ); } );
      QMetaObject::invokeMethod( &m_core, &Core::onOwnDeleteLookupCompleted, Qt::QueuedConnection, message_uuid, messages );
    }, Qt::QueuedConnection );
  } );

  // "Send again" on an own message not delivered: its copies come from the stored message.
  connect( &m_core, &Core::ownResendLookupRequested, this, [ this ]( const QUuid& message_uuid )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_uuid ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &messages, &message_uuid ]( DatabaseInterface* db ) { messages = db->loadChatMessagesByUuids( { message_uuid } ); } );
      QMetaObject::invokeMethod( &m_core, &Core::onOwnResendLookupCompleted, Qt::QueuedConnection, message_uuid, messages );
    }, Qt::QueuedConnection );
  } );

  connect( &m_core, &Core::receivedChangeLookupRequested, this, [ this ]( VNumber sender_user_id, VNumber chat_id, const QUuid& message_uuid, const Message& message )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running: unacknowledged, the sender retries

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, sender_user_id, chat_id, message_uuid, message ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &messages, &message_uuid ]( DatabaseInterface* db ) { messages = db->loadChatMessagesByUuids( { message_uuid } ); } );
      QMetaObject::invokeMethod( &m_core, &Core::onReceivedChangeLookupCompleted, Qt::QueuedConnection, sender_user_id, chat_id, message, messages );
    }, Qt::QueuedConnection );
  } );

  // A poll: the votes and the closing written as their own operations, the
  // three look-ups the same single-uuid round trip as the reactions'.
  connect( &m_core, &Core::chatPollVoteChanged, this,
    [ write ]( VNumber, const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at )
  {
    write( [ message_uuid, voter_id, answers, at ]( DatabaseInterface* db ) { db->setPollVote( message_uuid, voter_id, answers, at ); } );
  } );

  connect( &m_core, &Core::chatPollVotePendingChanged, this,
    [ this, write ]( VNumber, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool starts_waiting )
  {
    const int today_active_day = m_core.activeDayCalendar().today();
    write( [ message_uuid, recipient_ids, today_active_day, starts_waiting ]( DatabaseInterface* db )
    {
      db->setPollVotePending( message_uuid, recipient_ids, today_active_day, starts_waiting );
    } );
  } );

  connect( &m_core, &Core::chatPollClosed, this,
    [ write ]( VNumber, const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes,
               const QList<ChatPollElector>& absentees, bool record_known )
  {
    write( [ message_uuid, closed_at, final_votes, absentees, record_known ]( DatabaseInterface* db )
    {
      db->closePoll( message_uuid, closed_at, final_votes, absentees, record_known );
    } );
  } );

  connect( &m_core, &Core::pollVoteLookupRequested, this, [ this ]( const QUuid& message_uuid, const QList<quint8>& answers )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_uuid, answers ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &messages, &message_uuid ]( DatabaseInterface* db ) { messages = db->loadChatMessagesByUuids( { message_uuid } ); } );
      QMetaObject::invokeMethod( &m_core, &Core::onPollVoteLookupCompleted, Qt::QueuedConnection, message_uuid, answers, messages );
    }, Qt::QueuedConnection );
  } );

  connect( &m_core, &Core::ownPollCloseLookupRequested, this, [ this ]( const QUuid& message_uuid )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, message_uuid ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      task_runner->executeTask( [ &messages, &message_uuid ]( DatabaseInterface* db ) { messages = db->loadChatMessagesByUuids( { message_uuid } ); } );
      QMetaObject::invokeMethod( &m_core, &Core::onOwnPollCloseLookupCompleted, Qt::QueuedConnection, message_uuid, messages );
    }, Qt::QueuedConnection );
  } );

  connect( &m_core, &Core::receivedPollVoteLookupRequested, this, [ this ]( VNumber sender_user_id, VNumber chat_id, const QUuid& message_uuid, const Message& message )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running: unacknowledged, the voter retries

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    // Who may have made the poll: a deleted one is found by its mark, which needs its author.
    QList<QUuid> possible_authors;
    const Group group = m_core.groupManager().findGroup( chat_id );
    const QList<VNumber> author_ids = group.isValid() && group.groupType() == Group::CustomGroup ? group.usersId().toList() : QList<VNumber>{ chat_id };
    for( VNumber author_id : author_ids )
    {
      const User author = author_id == ID_LOCAL_USER ? User() : m_core.userManager().findUser( author_id );
      if( author.isValid() )
        possible_authors.append( author.privateUuid() );
    }
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, sender_user_id, chat_id, message_uuid, message, possible_authors ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      bool deleted_here = false;
      task_runner->executeTask( [ &messages, &deleted_here, &message_uuid, &possible_authors ]( DatabaseInterface* db )
      {
        messages = db->loadChatMessagesByUuids( { message_uuid } );
        deleted_here = messages.isEmpty() && db->wasDeletedHere( message_uuid, possible_authors );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onReceivedPollVoteLookupCompleted, Qt::QueuedConnection, sender_user_id, chat_id, message, messages, deleted_here );
    }, Qt::QueuedConnection );
  } );

  // A reply in the room carries the quoted uuid alone; its quotation is
  // built from our own copy. **Always answered**, an empty list included:
  // the reply is saved and acknowledged only once the answer is back.
  connect( &m_core, &Core::quotedMessageLookupRequested, this, [ this ]( const ChatMessage& reply )
  {
    if( !mp_databaseTaskRunner )
    {
      QMetaObject::invokeMethod( &m_core, &Core::onQuotedMessageLookupCompleted, Qt::QueuedConnection, reply, QList<ChatMessage>() );
      return;
    }

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, reply ]()
    {
      // Runs on the database thread from here on.
      QList<ChatMessage> messages;
      const QUuid quoted_uuid = reply.replyToMessageUuid();
      task_runner->executeTask( [ &messages, &quoted_uuid ]( DatabaseInterface* db )
      {
        messages = db->loadChatMessagesByUuids( { quoted_uuid } );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onQuotedMessageLookupCompleted, Qt::QueuedConnection, reply, messages );
    }, Qt::QueuedConnection );
  } );

  // "Delete for me": Core::deleteMessageForMe() outright, fire-and-forget,
  // same shape as blockedUserRemovalRequested() just above --
  // ChatMessageListModel has already removed its own resident row before
  // this ever fires, so no callback into Core is needed either.
  //
  // The delete cascade, on top of the plain removeChatMessage() this
  // handler always did: this message's own file_transfers rows
  // (loadFileTransfersByMessageId(), querying beebeep.db, which stays
  // exactly where it always was) are gone the moment the ChatMessage
  // itself is -- an ordinary attachment's bytes already live outside any
  // database (harmless to leave that row behind), but a voice message's
  // bytes live in beecache.db's vault, keyed by content_hash, which
  // nothing else ever reclaims otherwise (the vault's auto_vacuum
  // groundwork would have nothing to ever act on). A picture's thumbnail
  // lives there too and goes the same way: "delete for me" leaves no copy
  // of the picture in the cache.
  // hasAnyFileTransferReferencingContentHash() is checked only *after*
  // this message's own rows are already removed -- otherwise it would
  // trivially see its own not-yet-deleted row and conclude the hash is
  // still referenced.
  connect( &m_core, &Core::messageDeleteRequested, this, [ this ]( const QUuid& message_uuid )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    const int today_active_day = m_core.activeDayCalendar().today();
    Core* core = &m_core;
    QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ task_runner, core, message_uuid, today_active_day ]()
    {
      // Runs on the database thread from here on.
      QList<FileTransferRecord> transfers;
      QSet<QByteArray> voice_content_hashes_to_maybe_evict;
      QSet<QByteArray> attachment_content_hashes_to_maybe_evict;
      task_runner->executeTask( [ &transfers, &voice_content_hashes_to_maybe_evict, &attachment_content_hashes_to_maybe_evict, message_uuid, today_active_day ]( DatabaseInterface* db )
      {
        DeleteMeasure measure = db->beginDelete( DeleteTaskLog::Kind::Message );
        transfers = db->loadFileTransfersByMessageId( message_uuid );
        for( const FileTransferRecord& transfer : std::as_const( transfers ) )
        {
          db->removeFileTransfer( transfer.messageId, transfer.peerUuid, transfer.direction );
          if( transfer.isVoiceMessage() )
            voice_content_hashes_to_maybe_evict.insert( transfer.contentHash );
          else
            attachment_content_hashes_to_maybe_evict.insert( transfer.contentHash );
        }
        db->removeChatMessage( message_uuid, today_active_day );
        (void)measure.finish( 1 ); // the message's pages and its child rows', given back by the task that freed them
      } );

      evictUnreferencedContent( task_runner, voice_content_hashes_to_maybe_evict, attachment_content_hashes_to_maybe_evict );
      if( !transfers.isEmpty() )
        QMetaObject::invokeMethod( core, ThreadHandOff::wrap( [ core, transfers ]() { core->onTransfersRemoved( transfers ); } ), Qt::QueuedConnection );
    } ), Qt::QueuedConnection );
  } );

  // A contact's old identity linked to her new one (Core::linkContact()),
  // or a chat associated with a contact (Core::associateChat()): the old
  // private chat's rows join the new chat, in one transaction. On the
  // database thread ahead of any history the models ask for after
  // chatMerged(), so what they read is the merged chat. The archives of
  // 5.x history linked to the old user go with them: an archive is linked
  // by its user's uuid, and would stay on a chat now empty, hidden with
  // its user.
  connect( &m_core, &Core::chatMergeRequested, this, [ this ]( VNumber from_chat_id, VNumber to_chat_id )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    // A private chat's id is its user's.
    const User from_user = m_core.userManager().findUser( from_chat_id );
    const User to_user = m_core.userManager().findUser( to_chat_id );
    if( from_user.isValid() && to_user.isValid() )
      m_chatArchiveService.relinkUser( from_user.privateUuid(), to_user.privateUuid() );

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, [ task_runner, from_chat_id, to_chat_id ]()
    {
      task_runner->executeTask( [ from_chat_id, to_chat_id ]( DatabaseInterface* db )
      {
        bool ok = false;
        const int moved = db->moveChatMessages( from_chat_id, to_chat_id, &ok );
        if( !ok )
          qCWarning( lcServiceHost ) << "ServiceHost: the messages of chat" << from_chat_id << "could not join chat" << to_chat_id;
        else
          qCDebug( lcServiceHost ) << "ServiceHost:" << moved << "message(s) of chat" << from_chat_id << "joined chat" << to_chat_id;
      } );
    }, Qt::QueuedConnection );
  } );

  // "Delete conversation": Core::clearChat(), the same cascade as "delete
  // for me" above for every message of the chat at once -- its rows in one
  // statement, then each removed message's file_transfers rows, then the
  // vault's copies nothing refers to any more. Core hears back which
  // messages went (onChatMessagesRemoved()): a transfer still running for
  // one of them is only known there.
  connect( &m_core, &Core::chatClearRequested, this, [ this ]( VNumber chat_id )
  {
    if( !mp_databaseTaskRunner )
      return; // fired while the database thread isn't running

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    Core* core = &m_core;
    const int today_active_day = m_core.activeDayCalendar().today();
    QMetaObject::invokeMethod( task_runner, [ task_runner, core, chat_id, today_active_day ]()
    {
      // Runs on the database thread from here on.
      QList<QUuid> removed;
      QList<FileTransferRecord> transfers;
      QSet<QByteArray> voice_content_hashes_to_maybe_evict;
      QSet<QByteArray> attachment_content_hashes_to_maybe_evict;
      task_runner->executeTask( [ &removed, &transfers, &voice_content_hashes_to_maybe_evict, &attachment_content_hashes_to_maybe_evict, chat_id, today_active_day ]( DatabaseInterface* db )
      {
        DeleteMeasure measure = db->beginDelete( DeleteTaskLog::Kind::Conversation );
        // The chat's transfers are read first, in one query: the delete forgets which messages were the chat's.
        transfers = db->loadFileTransfersOfChat( chat_id );
        bool ok = false;
        removed = db->removeChatMessages( chat_id, &ok, today_active_day );
        if( !ok )
          transfers.clear(); // nothing went
        else
        {
          for( const FileTransferRecord& transfer : std::as_const( transfers ) )
          {
            db->removeFileTransfer( transfer.messageId, transfer.peerUuid, transfer.direction );
            if( transfer.isVoiceMessage() )
              voice_content_hashes_to_maybe_evict.insert( transfer.contentHash );
            else
              attachment_content_hashes_to_maybe_evict.insert( transfer.contentHash );
          }
        }
        (void)measure.finish( removed.size() ); // the chat's pages, given back by the task that freed them
      } );

      evictUnreferencedContent( task_runner, voice_content_hashes_to_maybe_evict, attachment_content_hashes_to_maybe_evict );
      QMetaObject::invokeMethod( core, ThreadHandOff::wrap( [ core, chat_id, removed, transfers ]()
      {
        core->onChatMessagesRemoved( chat_id, removed ); // what still runs is cancelled first
        core->onTransfersRemoved( transfers );
      } ), Qt::QueuedConnection );
    }, Qt::QueuedConnection );
  } );

  // The messages past the time their chat keeps them: one batch, one task;
  // Core asks for the next once it has put its memory right.
  connect( &m_core, &Core::dueMessagesSweepRequested, this, [ this ]( quint64 sweep_id, const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages )
  {
    if( !mp_databaseTaskRunner )
      return; // the start asks for its own once the database is open
    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    Core* core = &m_core;
    QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ task_runner, core, sweep_id, sweep, from, max_messages ]()
    {
      // Runs on the database thread from here on.
      const MessageRetentionBatch batch = removeDueMessages( task_runner, sweep, from, max_messages );
      QMetaObject::invokeMethod( core, ThreadHandOff::wrap( [ core, sweep_id, batch ]() { core->onDueMessagesSwept( sweep_id, batch ); } ), Qt::QueuedConnection );
    } ), Qt::QueuedConnection );
  } );
  connect( &m_core, &Core::dueMessagesSweepEnded, this, [ this ]()
  {
    if( mp_databaseTaskRunner )
      QMetaObject::invokeMethod( mp_databaseTaskRunner, [ task_runner = mp_databaseTaskRunner ]() { giveBackAfterSweep( task_runner ); }, Qt::QueuedConnection );
  } );
  connect( &m_core, &Core::dueMessagesCountRequested, this, [ this ]( const QUuid& request_id, const MessageRetentionSweep& sweep, int max_messages )
  {
    countDueMessages( request_id, sweep, MessageRetentionCursor(), max_messages, 0 );
  } );

  // The reconnect read-cursor check: our newest messages still waiting for
  // the peer's read, found from the recipients' rows alone -- see
  // Core::onReadCursorCheckCompleted()'s own doc comment.
  connect( &m_core, &Core::readCursorCheckRequested, this, [ this ]( VNumber peer_id, VNumber chat_id )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ this, task_runner, peer_id, chat_id ]()
    {
      // Runs on the database thread from here on.
      QList<QUuid> awaiting_uuids;
      task_runner->executeTask( [ &awaiting_uuids, peer_id, chat_id ]( DatabaseInterface* db )
      {
        awaiting_uuids = db->loadOwnMessageUuidsAwaitingReadBy( chat_id, peer_id, c_readCursorMessagesMax );
      } );
      Core* core = &m_core;
      QMetaObject::invokeMethod( core, ThreadHandOff::wrap( [ core, peer_id, chat_id, awaiting_uuids ]() { core->onReadCursorCheckCompleted( peer_id, chat_id, awaiting_uuids ); } ),
                                 Qt::QueuedConnection );
    } ), Qt::QueuedConnection );
  } );

  // A new active day too: the marks of the messages deleted here past
  // their term are forgotten. Nobody waits for an answer.
  connect( &m_core, &Core::deletedMessageMarksExpiryRequested, this, [ this ]( int today_active_day, int term_active_days )
  {
    if( mp_databaseTaskRunner )
      mp_databaseTaskRunner->postWrite( [ today_active_day, term_active_days ]( DatabaseInterface* db ) { static_cast<void>( db->expireDeletedMessageMarks( today_active_day, term_active_days ) ); } );
  } );

  // A new active day: the copies waiting past their term are given up by
  // the database, which answers which ones -- see
  // Core::onWaitingCopiesExpired()'s own doc comment.
  connect( &m_core, &Core::waitingCopiesExpiryRequested, this, [ this ]( int today_active_day, int term_active_days )
  {
    if( !mp_databaseTaskRunner )
      return;

    auto expired = std::make_shared<QList<ChatMessageReceiptUpdate>>();
    auto given_up = std::make_shared<QList<GivenUpOwedAct>>();
    mp_databaseTaskRunner->postWrite( [ expired, given_up, today_active_day, term_active_days ]( DatabaseInterface* db )
    {
      *expired = db->expireWaitingCopies( today_active_day, term_active_days );
      *given_up = db->expireOwedActs( today_active_day, term_active_days );
    },
    [ this, expired, given_up ]( bool committed )
    {
      if( !committed )
        return;
      QMetaObject::invokeMethod( &m_core, ThreadHandOff::wrap( [ this, expired_copies = *expired ]() { m_core.onWaitingCopiesExpired( expired_copies ); } ),
                                 Qt::QueuedConnection );
      QMetaObject::invokeMethod( &m_core, ThreadHandOff::wrap( [ this, given_up_acts = *given_up ]() { m_core.onOwedActsGivenUp( given_up_acts ); } ),
                                 Qt::QueuedConnection );
    } );
  } );

  // A peer's read acknowledgment: applied by the database, which knows
  // which of our messages still wait for this reader -- after a restart
  // too -- and answered with each one changed, for Core to announce. See
  // Core::onChatMessageReadReceived()'s own doc comment.
  connect( &m_core, &Core::readAcknowledgmentReceived, this,
    [ this ]( VNumber chat_id, VNumber recipient_id, const QList<QUuid>& message_uuids, const QDateTime& at )
  {
    if( !mp_databaseTaskRunner )
      return;

    auto updates = std::make_shared<QList<ChatMessageReceiptUpdate>>();
    mp_databaseTaskRunner->postWrite( [ updates, chat_id, recipient_id, message_uuids, at ]( DatabaseInterface* db )
    {
      *updates = db->markReadBy( chat_id, recipient_id, message_uuids, at );
    },
    [ this, updates, chat_id, recipient_id, at ]( bool committed )
    {
      if( committed )
        QMetaObject::invokeMethod( &m_core, ThreadHandOff::wrap( [ this, chat_id, recipient_id, read_by = *updates, at ]()
        {
          m_core.onMessagesReadBy( chat_id, recipient_id, read_by, at );
        } ), Qt::QueuedConnection );
    } );
  } );

  // The database-backed answer to an incoming ChatMessageReadRequest --
  // there is no cheap in-memory cursor to answer from, see
  // Core::onChatMessageReadRequestReceived()'s own doc comment.
  connect( &m_core, &Core::readStateCheckRequested, this,
    [ this ]( VNumber sender_user_id, VNumber chat_id, const QList<QUuid>& message_uuids )
  {
    if( !mp_databaseTaskRunner )
      return;

    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    const QUuid asker_uuid = m_core.userManager().findUser( sender_user_id ).privateUuid();
    QMetaObject::invokeMethod( task_runner, [ this, task_runner, sender_user_id, chat_id, message_uuids, asker_uuid ]()
    {
      // Runs on the database thread from here on.
      QList<QUuid> read_uuids;
      task_runner->executeTask( [ &read_uuids, &message_uuids, &asker_uuid ]( DatabaseInterface* db )
      {
        read_uuids = db->loadReadMessageUuids( message_uuids, asker_uuid );
      } );
      QMetaObject::invokeMethod( &m_core, &Core::onReadStateCheckCompleted, Qt::QueuedConnection, sender_user_id, chat_id,
                                 static_cast<int>( message_uuids.size() ), read_uuids );
    }, Qt::QueuedConnection );
  } );
}

void ServiceHost::onNetworkStarted( bool started_successfully, NetworkStartProblem problem, quint64 generation )
{
  if( generation != m_networkStartGeneration )
  {
    // A start posted before a stop or a restart (a retry already fired): its network is gone, and its answer is not the new one's.
    qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "ignores the answer of a network start before the last stop";
    return;
  }
  m_core.reportNetworkStartProblem( problem, m_broadcastPort ); // before networkReady(): whoever reacts to it reads the cause
  if( started_successfully )
  {
    // Core already knows the actually-bound port by the time this runs:
    // NetworkManager::listeningStarted() (wired, AutoConnection, to
    // Core::onNetworkListeningStarted() in wireCoreAndNetworkManager()) is
    // emitted, and therefore queued to Core's own thread, from inside
    // start() itself -- strictly before this method's own QMetaObject::
    // invokeMethod() call (posted right after start() returns) reaches the
    // front of the same main-thread event queue.
    qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "network services started successfully";
  }
  else if( problem == NetworkStartProblem::PasswordKeysMemory && mp_networkManager != Q_NULLPTR )
  {
    // **Armed once per failed start**: the timer fires one start, whose own
    // result comes back here -- a second arming while one waits cannot
    // happen. The wait is read now: a Live change applies to the next one.
    const int retry_msecs = m_core.dialConfig().networkKeysRetryMsecs;
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "network services did not start: not enough free memory for the network password's keys -- trying again in"
                               << retry_msecs << "ms";
    m_networkKeysRetryTimer.start( retry_msecs );
  }
  else
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "network services failed to start";
  }

  emit networkReady( started_successfully );
}

void ServiceHost::onPendingWritesFlushed( const DatabaseFlushResult& result )
{
  if( result.justEnteredDegradedMode )
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "entering low-disk-space degraded mode -- new writes will be held in memory until space recovers";
  }
  else if( result.justRecovered )
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "recovered from low-disk-space degraded mode -- pending writes flushed";
    m_core.raiseSystemNotification( TranslatableText( "ServiceHost", QT_TRANSLATE_NOOP( "ServiceHost", "Disk space recovered: everything held in memory has been saved." ) ) );
  }

  // The state, not the transition: the UI's banner and the console follow it.
  m_core.reportLowDiskSpace( result.writesHeld );

  // Deliberately Core::onDeferredChatMessageFlushed(), not onChatMessageSaved() --
  // see that method's own doc comment for why a flushed message's own
  // reported state (which may have picked up a local Read mutation while
  // still only in memory) must be treated as authoritative here, rather
  // than trusting whatever Core's own m_inbox still remembers.
  for( const ChatMessage& message : result.flushedChatMessages )
    QMetaObject::invokeMethod( &m_core, &Core::onDeferredChatMessageFlushed, Qt::QueuedConnection, message );
}

void ServiceHost::countDueMessages( const QUuid& request_id, const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages, qint64 counted )
{
  if( !mp_databaseTaskRunner )
  {
    emit m_core.dueMessagesCounted( request_id, -1 );
    return;
  }
  DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
  QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ this, task_runner, request_id, sweep, from, max_messages, counted ]()
  {
    // Runs on the database thread from here on; a batch at a time, so a page asked for meanwhile passes.
    MessageRetentionBatch batch;
    batch.ok = false;
    task_runner->executeTask( [ &batch, &sweep, &from, max_messages ]( DatabaseInterface* db ) { batch = db->judgeDueMessages( sweep, from, max_messages ); } );
    const qint64 counted_now = counted + batch.expiredCount();
    QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this, request_id, sweep, next = batch.next, ok = batch.ok, is_last = batch.isLast, max_messages, counted_now ]()
    {
      if( ok && !is_last )
        countDueMessages( request_id, sweep, next, max_messages, counted_now );
      else
        emit m_core.dueMessagesCounted( request_id, ok ? counted_now : -1 );
    } ), Qt::QueuedConnection );
  } ), Qt::QueuedConnection );
}

void ServiceHost::stop( StopReason reason )
{
  if( !m_active )
    return;

  qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "stopping: network thread first, then database"
                           << ( reason == StopReason::UserQuit ? "(a quit the person asked for)" : "(the session's end: nothing but the close)" );

  m_tickManager.stopTicks();
  m_chatArchiveService.setTaskRunner( Q_NULLPTR ); // no new request may reach a runner about to go
  stopChatSearches();
  m_backupExport.stopAndWait(); // before the threads its copies are posted to

  if( mp_fileTransferIOThread )
  {
    // Core keeps owning this worker for its own entire lifetime (unlike
    // NetworkManager/DatabaseTaskRunner, never deleted here), so it must be
    // relocated back to this (the main) thread rather than destroyed, in
    // case start() is ever called again on the same ServiceHost.
    // QObject::moveToThread() must be called *from* the object's own
    // current thread, not the target one -- so this runs on
    // mp_fileTransferIOThread itself, before quit()/wait() below stop that
    // thread's event loop (the same BlockingQueuedConnection precedent
    // mp_networkManager's own stop() uses just below, for the same "must
    // run there while it's still alive" reason).
    FileTransferIOWorker* worker = &m_core.fileTransferIOWorker();
    QThread* main_thread = QThread::currentThread();
    m_fileTransferIOThreadStarted.acquire();
    QMetaObject::invokeMethod( worker, ThreadHandOff::wrap( [ worker, main_thread ]() { worker->moveToThread( main_thread ); } ), Qt::BlockingQueuedConnection );

    mp_fileTransferIOThread->quit();
    mp_fileTransferIOThread->wait();
  }
  delete mp_fileTransferIOThread;
  mp_fileTransferIOThread = Q_NULLPTR;

  // Before the links close: who is online now was last seen now, written with the rest.
  m_core.stampLastSeenAtStop();
  stopNetworkThread();
  m_bluetoothMayRun = false;
  stopBluetoothThread();

  // A draft typed in the last second has not asked for its row yet: asked
  // now, queued on the database thread ahead of the final flush below.
  m_core.flushChatDrafts();
  // Likewise the highest relay replay counters raised in this last turn:
  // a restart must refuse what was opened just before it.
  m_core.flushRelayReplayHighest();

  if( mp_databaseTaskRunner )
  {
    DatabaseTaskRunner* task_runner = mp_databaseTaskRunner;
    m_databaseThreadStarted.acquire();

    // Best-effort final attempt to persist anything still only held in
    // memory before the database closes -- the process is already tearing
    // down, so the result is discarded (nothing left to notify anyone
    // about); anything that still can't be written here is simply lost,
    // the same accepted "in-memory, reopen-losable" tradeoff already
    // documented on DatabaseMain's own pending containers.
    QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ task_runner ]()
    {
      task_runner->executeTask( []( DatabaseInterface* db ) { db->reevaluateDiskSpaceAndFlushPendingWrites(); } );
    } ), Qt::BlockingQueuedConnection );

    // Likewise only for a quit the person asked for: the messages kept
    // until BeeBEEP closes, before the pages they free are given back.
    if( reason == StopReason::UserQuit )
    {
      const MessageRetentionSweep kept_until_close = m_core.messageRetentionSweep( MessageRetention::Moment::Closed );
      const int batch_rows = m_core.databaseConfig().keepMessagesBatchRows;
      const int budget_msecs = m_core.databaseConfig().keepMessagesAtQuitMsecs;
      QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ task_runner, kept_until_close, batch_rows, budget_msecs ]()
      {
        removeMessagesKeptUntilClose( task_runner, kept_until_close, batch_rows, budget_msecs );
      } ), Qt::BlockingQueuedConnection );
    }

    // The freed pages of both files, given back within one bounded budget
    // -- only for a quit the person asked for, so that BeeBEEP never
    // appears as what blocks a shutdown; a long reclaim finishes over the
    // next closes.
    if( reason == StopReason::UserQuit )
    {
      QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ task_runner ]()
      {
        task_runner->executeTask( []( DatabaseInterface* db ) { (void)db->reclaimFreedPages( c_vacuumAtCloseMaxMs ); } );
        task_runner->executeCacheTask( []( DatabaseCache* cache_db ) { (void)cache_db->reclaimFreedPages( c_vacuumAtCloseMaxMs ); } );
      } ), Qt::BlockingQueuedConnection );
    }

    // A checkpoint a busy reader kept owed, settled before the close (the
    // search's connection may still be open, so the close alone may not).
    QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ task_runner ]()
    {
      task_runner->executeTask( []( DatabaseInterface* db ) { db->settleOwedCheckpoint(); } );
      task_runner->executeCacheTask( []( DatabaseCache* cache_db ) { cache_db->settleOwedCheckpoint(); } );
    } ), Qt::BlockingQueuedConnection );

    QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ task_runner ]()
    {
      task_runner->logDeleteSummary(); // at every stop, a session's end included: one line, no I/O
      task_runner->executeLifecycleTask( []( DatabaseInterface* db ) { db->close(); } );
      task_runner->executeCacheTask( []( DatabaseCache* cache_db ) { cache_db->close(); } );
    } ), Qt::BlockingQueuedConnection );
  }
  if( mp_databaseThread )
  {
    mp_databaseThread->quit();
    mp_databaseThread->wait();
  }
  delete mp_databaseTaskRunner;
  mp_databaseTaskRunner = Q_NULLPTR;
  delete mp_databaseThread;
  mp_databaseThread = Q_NULLPTR;

  m_databasePath.clear();
  m_databasePassword.clear();
  m_savedDataLoaded = false;
  m_active = false;
}

void ServiceHost::stopNetworkThread()
{
  m_networkKeysRetryTimer.stop(); // a stop, or a restart for the password changed or turned off: no start of the old one
  ++m_networkStartGeneration; // and no answer of the old one: a start already posted still runs, its answer is dropped
  m_core.setNetworkStarted( false );
  if( mp_networkManager )
  {
    // **Deliberately moved back to this thread before the delete below**:
    // NetworkManager's value members (m_server, m_bonjour, ...) are
    // parented to it, so destroying each one sends NetworkManager a
    // synchronous ChildRemoved event -- from this thread, to an object
    // still owned by mp_networkThread, which a debug Qt build asserts on.
    // Same "moveToThread() from the object's own thread" precedent as the
    // file-transfer I/O worker in stop().
    NetworkManager* network_manager = mp_networkManager;
    QThread* host_thread = QThread::currentThread();
    m_networkThreadStarted.acquire();
    QMetaObject::invokeMethod( network_manager, ThreadHandOff::wrap( [ network_manager, host_thread ]()
    {
      network_manager->stop();
      network_manager->moveToThread( host_thread );
    } ), Qt::BlockingQueuedConnection );
  }
  if( mp_networkThread )
  {
    mp_networkThread->quit();
    mp_networkThread->wait();
  }
  delete mp_networkManager;
  mp_networkManager = Q_NULLPTR;
  delete mp_networkThread;
  mp_networkThread = Q_NULLPTR;
}

void ServiceHost::stopBluetoothThread()
{
  m_core.setBluetoothServicesStarted( false ); // nothing on the air to decide for until a manager is wired again
  // **Deliberately deleted on its own thread, past its loop, within a
  // budget**: destroyed from here after its thread ended, the manager's
  // children (the advertiser's and the discoverer's controllers) would send
  // their parents a ChildRemoved event from a thread that does not own
  // them, which a debug Qt build asserts on; deleted by an event, it would
  // go under its own startSearching() on Windows, where Qt turns the event
  // loop while it waits for the adapter. A Bluetooth stack that never
  // answers is left behind, its thread with it, rather than holding up the
  // stop.
  bool ended = true;
  if( mp_bluetoothManager )
  {
    BluetoothManager* bluetooth_manager = mp_bluetoothManager;
    m_bluetoothThreadStarted.acquire();
    ended = CoreThreadWait::endThreadWithin( *bluetooth_manager, [ bluetooth_manager ]()
    {
      bluetooth_manager->stopSearching();
      delete bluetooth_manager; // cascades to the advertiser and the discoverer, parented to it
      qCDebug( lcServiceHost ) << "the Bluetooth manager is stopped and deleted, on its own thread";
    }, c_bluetoothStopBudgetMsecs, "Bluetooth stop" );
  }
  mp_bluetoothManager = Q_NULLPTR;
  mp_bluetoothAdvertiser = Q_NULLPTR;
  mp_bluetoothDiscoverer = Q_NULLPTR;
  if( !mp_bluetoothThread )
    return;
  if( !ended )
  {
    qCWarning( lcServiceHost ) << qPrintable( objectName() ) << "the Bluetooth thread did not stop within its" << c_bluetoothStopBudgetMsecs
                               << "ms budget -- left running, never destroyed";
    mp_bluetoothThread->setParent( Q_NULLPTR ); // a running QThread destroyed with this object would abort the process
  }
  else
    delete mp_bluetoothThread;
  mp_bluetoothThread = Q_NULLPTR;
}

void ServiceHost::endBluetoothWhileRunning()
{
  if( !mp_bluetoothManager )
    return;
  BluetoothManager* bluetooth_manager = mp_bluetoothManager;
  m_bluetoothThreadStarted.acquire();
  // Posted before the thread's end is, so it runs in its loop, where a goodbye can still be written.
  QMetaObject::invokeMethod( bluetooth_manager, ThreadHandOff::wrap( [ bluetooth_manager ]() { bluetooth_manager->closeAllLinks(); } ), Qt::QueuedConnection );
  stopBluetoothThread();
  // **Posted too, never called now**: what the manager said while it ended, a peer's link up among it, waits in this thread's queue.
  QMetaObject::invokeMethod( &m_core, &Core::forgetBluetoothPeople, Qt::QueuedConnection );
}

void ServiceHost::restartNetworkAndBluetooth()
{
  if( !m_active )
    return; // nothing running yet (e.g. still on the first-run review) -- the next real start() will pick up the current config anyway
  if( !mp_linkStaticKey )
    return; // no identity, so no network to restart (onDatabaseOpened())

  qCDebug( lcServiceHost ) << qPrintable( objectName() ) << "restarting network+Bluetooth (config change) -- database/file-transfer/tick stay up throughout";

  // Graceful first: every currently-connected peer gets a proper close and
  // Core hears peerDisconnected() for each of them (see this method's own
  // doc comment for why -- disconnectAllPeers(), never the raw
  // NetworkManager::stop() stopNetworkThread() calls next, which assumes
  // nobody is listening any more).
  if( mp_networkManager )
  {
    NetworkManager* network_manager = mp_networkManager;
    QMetaObject::invokeMethod( network_manager, ThreadHandOff::wrap( [ network_manager ]() { network_manager->disconnectAllPeers(); } ),
                               Qt::BlockingQueuedConnection );
  }

  // Network is torn down and rebuilt on its own first, Bluetooth only
  // after -- deliberately not stop-both-then-start-both. BluetoothManager::stopSearching()
  // can genuinely take a while (a real backend, e.g. D-Bus on Linux, not
  // just an in-process object), and network peers reconnecting is the
  // more time-sensitive half of this restart; interleaving them the other
  // way would make every network peer's own reconnect wait on however long
  // Bluetooth's teardown happens to take, for no reason -- the two
  // transports are otherwise fully independent (separate threads, separate
  // wireCoreAndNetworkManager()/wireCoreAndBluetoothManager() wiring).
  stopNetworkThread();
  startNetworkThread();

  endBluetoothWhileRunning();
  startBluetoothThread();
}
