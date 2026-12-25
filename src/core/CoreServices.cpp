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

#include "CoreServices.h"
#include "BuildKind.h"
#include "RcParameterLayer.h"
#include "RcPolicy.h"
#include "SetAside.h"
#include "EncryptedFileSecretStore.h"
#include "SecretBytes.h"
#include "SecretPortability.h"
#include "SettingsPortability.h"
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyInstallationImporter.h"
#endif
#include "DefaultFolderIdentityKeeper.h"
#include "E2EIdentityStore.h"
#include "CorePublisher.h"
#include "DatabaseMain.h"
#include "DatabasePasswordStore.h"
#include "DirectoryNamesAsker.h"
#include "GuiStallWatchdog.h"
#include "LastWriterStamp.h"
#include "LocalIdentityStore.h"
#include "LocalUserStore.h"
#include "Log.h"
#include "LogText.h"
#include "ThreadHandOff.h"
#include "PluginHost.h"
#include "TextRules.h"
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
#include "LegacyBridgeSettings.h"
#endif

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSysInfo>
#include <QThread>
#include <QTimer>

#include <algorithm>

CoreServices::CoreServices( QSettings& settings, SecretStoreInterface& secret_store, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_secretStore( secret_store ),
   m_consoleFolderSetting( settings )
{
  setObjectName( "CoreServices" );
}

CoreServices::~CoreServices()
{
  mp_directoryNamesAsker.reset(); // an answer still to come writes nothing from here on, and nobody waits for it
  // First: it counts into Core's statistics, and nothing it reports is read any more.
  stopGuiStallWatchdog();
  // The process ends in order: each program hears why before its end-of-file.
  // Nobody is left to read the counts falling to zero. A quit the person
  // asked for (a session the system ends went through stopForSessionEnd(),
  // so no server is left here): the farewells share one bounded wait.
  if( mp_consoleServer )
  {
    mp_consoleServer->blockSignals( true );
    mp_consoleServer->closeAll( ConsoleCloseReason::Quitting, ConsoleServer::FarewellWait::WaitAtMost );
  }
  // The last instant this installation ran at, the next start's own floor --
  // a session the system ends already wrote it in stopForSessionEnd().
  if( mp_core && !m_quitAskedBySystem )
  {
    mp_core->noteClockSeen();
    mp_core->keepUnusedCompactMessageIds(); // a batch cut short wastes no id: only a crash skips ahead
    m_settings.sync();
  }
  // The threads stop here, by name: a quit the person asked for lets the
  // close give the files' freed pages back, a system's end does not. Then
  // both unique_ptrs tear down in reverse declaration order, before
  // m_tickManager, which ServiceHost references; mp_core has no thread.
  if( mp_serviceHost )
    mp_serviceHost->stop( m_quitAskedBySystem ? ServiceHost::StopReason::SessionEnd : ServiceHost::StopReason::UserQuit );
  if( mp_corePublisher ) // destroyed before the publisher: never left pointing at it
  {
    mp_corePublisher->setChatArchiveService( nullptr );
    mp_corePublisher->setServiceHost( nullptr );
  }
}

void CoreServices::noteQuitAskedBySystem() noexcept
{
  m_quitAskedBySystem = true;
}

SecretStoreInterface& CoreServices::secretStore()
{
  return m_secretStore;
}

QUuid CoreServices::localPrivateUuid()
{
  return localIdentity().uuid;
}

void CoreServices::setDefaultFolderIdentityKeeper( DefaultFolderIdentityKeeper* keeper ) noexcept
{
  mp_identityKeeper = keeper;
}

void CoreServices::setLegacyInstallationProbe( const std::function<LegacyIdentityFacts( const LocalIdentity::OsAccountInfo& )>& probe )
{
  m_legacyInstallationProbe = probe;
}

void CoreServices::setSystemNames( const std::function<LocalIdentity::OsAccountInfo()>& account, const std::function<DirectoryNames()>& directory_names )
{
  m_systemAccount = account;
  m_directoryNames = directory_names;
}

void CoreServices::askDirectoryNames()
{
  mp_directoryNamesAsker = std::make_unique<DirectoryNamesAsker>( m_directoryNames );
  connect( mp_directoryNamesAsker.get(), &DirectoryNamesAsker::answered, this, [ this ]( const DirectoryNames& names )
  {
    mp_core->takeDirectoryNames( names );
    const QString given = mp_core->displayNameRule().directoryName();
    if( !given.isEmpty() && !dataFolderReadOnly() )
      LocalUserStore::saveDirectoryName( m_settings, mp_core->displayNameRule().accountName(), given );
    emit directoryNamesTaken();
  } );
  mp_directoryNamesAsker->start();
}

void CoreServices::setDefaultDisplayName( const QString& name )
{
  m_defaultDisplayName = name;
}

void CoreServices::setIdentityDerivation( const std::function<QUuid( const QString&, const QString& )>& derive )
{
  m_identityDerivation = derive;
}

namespace
{

/** @brief What the BeeBEEP 5 installation of account on this machine says: its peers know this person by the account, or, where others have it too, by the installation. */
LegacyIdentityFacts legacyIdentityFactsOf( const LocalIdentity::OsAccountInfo& account )
{
  LegacyIdentityFacts facts;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( account.accountName.trimmed().isEmpty() )
    return facts;
  LegacyInstallationLocations locations = LegacyInstallationImporter::defaultLocations();
  locations.accountName = account.accountName;
  const LegacySettingsSource source = LegacyInstallationImporter::findSettings( locations );
  if( !source.isFound() )
    return facts;
  facts.isInstalled = true;
  bool read_ok = false;
  const LegacyInstallation installation = LegacyInstallationImporter::read( source, locations, &read_ok );
  if( read_ok )
    LegacyInstallationImporter::readIdentityFacts( installation, account, facts );
#else
  Q_UNUSED( account )
#endif
  return facts;
}

} // anonymous namespace

const LocalIdentityResolution& CoreServices::localIdentity()
{
  if( m_localIdentity )
    return *m_localIdentity;

  std::function<QUuid( const QString&, const QString& )> derive = m_identityDerivation
    ? m_identityDerivation : std::function<QUuid( const QString&, const QString& )>( &LocalIdentity::deriveFromAccountAndDomain );
  const LocalIdentity::OsAccountInfo detected = LocalIdentity::detectOsAccount();
  // The account names a person only in a verified domain, or for BeeBEEP 5's peers (an installation of this account);
  // a front end with a derivation of its own (the relay) keeps it.
  const LegacyIdentityFacts legacy_facts = m_identityDerivation ? LegacyIdentityFacts()
                                                                 : m_legacyInstallationProbe ? m_legacyInstallationProbe( detected ) : legacyIdentityFactsOf( detected );
  const bool derive_from_account = m_identityDerivation || detected.domainVerified || legacy_facts.isInstalled;
  // **A colleague has this very account**: the account's uuid could be theirs, so this person's is their own 5.x installation's --
  // unless a database already waits under the account's.
  if( legacy_facts.isOwnAccountShared && !legacy_facts.userHash.isEmpty() && !detected.domainVerified
      && !DatabasePasswordStore::holdsPassword( secretStore(), derive( detected.accountName, detected.domainName ) ) )
  {
    derive = [ user_hash = legacy_facts.userHash ]( const QString&, const QString& ) { return LocalIdentity::deriveFromLegacyHash( user_hash ); };
  }
  const MasterSecretPayload* kept = mp_identityKeeper && mp_identityKeeper->entry().hasIdentity() ? &mp_identityKeeper->entry() : nullptr;
  m_localIdentity = LocalIdentityStore::resolve( m_settings, detected, derive, [ this ]( const QUuid& uuid )
  {
    return DatabasePasswordStore::holdsPassword( secretStore(), uuid );
  }, derive_from_account, kept ? kept->identityUuid : QUuid(), !dataFolderReadOnly() );
  if( m_localIdentity->source == LocalIdentityResolution::Source::Kept && kept )
  {
    // The folder was lost, the keyring kept who this is: the same keys come back, so nobody sees a key change.
    if( !E2EIdentityStore::restore( secretStore(), kept->identityUuid, kept->e2ePrivateKey, kept->e2ePublicKey ) )
      qCWarning( lcApp ) << qPrintable( objectName() ) << "local identity: the keyring's keys could not be put back -- new keys this start";
  }

  if( !m_identityDerivation )
    noteLegacyInstallation( legacy_facts );

  switch( m_localIdentity->source )
  {
  case LocalIdentityResolution::Source::Stored:
    qCDebug( lcApp ) << qPrintable( objectName() ) << "local identity: the stored uuid";
    break;
  case LocalIdentityResolution::Source::Derived:
    qCDebug( lcApp ) << qPrintable( objectName() ) << ( legacy_facts.isOwnAccountShared ? "local identity: derived from the OS account, which others have too (their 5.x tells)" : "local identity: derived from the OS account" )
                     << ( m_localIdentity->holdsDatabasePassword ? "-- the database's owner," : "-- no database password under it yet," )
                     << "stored once a database opens under it";
    break;
  case LocalIdentityResolution::Source::Generated:
    qCDebug( lcApp ) << qPrintable( objectName() ) << "local identity: nothing to derive -- a fresh random uuid, stored";
    break;
  case LocalIdentityResolution::Source::Kept:
    qCDebug( lcApp ) << qPrintable( objectName() ) << "local identity: the one the OS keyring kept for this folder, stored";
    break;
  case LocalIdentityResolution::Source::Overridden:
    break;
  }
  return *m_localIdentity;
}

void CoreServices::noteLegacyInstallation( const LegacyIdentityFacts& facts )
{
  const std::optional<QString> kept_hash = LocalIdentityStore::legacyUserHash( m_settings );
  m_legacyOwnUserHash = facts.userHash.isEmpty() ? kept_hash.value_or( QString() ) : facts.userHash;
  if( dataFolderReadOnly() )
    return;

  // The first start after a version that knew 5.x people by the account: the import it made left out whoever shared one.
  if( !kept_hash && m_localIdentity->source == LocalIdentityResolution::Source::Stored && !m_localIdentity->seed.accountName.isEmpty() && facts.hasSharedAccounts )
  {
    qCInfo( lcApp ) << qPrintable( objectName() ) << "the 5.x installation here has people who share an account name: its import is offered once more";
    LocalUserStore::setLegacyImportToOffer( m_settings, true );
  }
  if( !kept_hash || *kept_hash != m_legacyOwnUserHash )
    LocalIdentityStore::setLegacyUserHash( m_settings, m_legacyOwnUserHash );
}

void CoreServices::setBuildEpochSecs( qint64 build_epoch_secs )
{
  m_buildEpochSecs = build_epoch_secs;
}

void CoreServices::setInjectedSecretStoreIsFile( bool is_file ) noexcept
{
  m_injectedSecretStoreIsFile = is_file;
}

void CoreServices::setInjectedDataRefused( DatabaseOpenFailure why ) noexcept
{
  m_injectedDataRefused = why;
}

void CoreServices::setInjectedDataFolderReadOnly( bool read_only ) noexcept
{
  m_injectedDataFolderReadOnly = read_only;
}

void CoreServices::setWelcomeShown( bool shown ) noexcept
{
  m_welcomeShown = shown;
}

bool CoreServices::startBackupExport( const QString& target_path, QString&& password )
{
  if( !mp_serviceHost )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "startBackupExport() called before startServices()";
    SecretBytes::wipe( password ); // handed over by move: this holder's characters are the only ones
    password.clear();
    return false;
  }
  BackupExport::Request request;
  request.targetPath = target_path;
  request.password = std::move( password );
  request.dataFolder = QFileInfo( m_settings.fileName() ).absolutePath();
  request.liveDatabases = mp_serviceHost->liveDatabasePaths();
  request.avatarPath = LocalUserStore::avatarFilePath( m_settings );
  request.createdUtcSeconds = QDateTime::currentSecsSinceEpoch();
  request.applicationVersion = m_appVersionOverride.isEmpty() ? QCoreApplication::applicationVersion() : m_appVersionOverride;
  request.dataFolderReadOnly = dataFolderReadOnly() || request.liveDatabases.isEmpty();
  return mp_serviceHost->backupExport().start( std::move( request ) );
}

bool CoreServices::dataFolderReadOnly() const noexcept
{
  return m_injectedDataFolderReadOnly || m_injectedDataRefused != DatabaseOpenFailure::None;
}

void CoreServices::startServices( quint16 listen_port, const QUuid& identity_override, const QString& display_name_override,
                                  const QList<NetworkAddress>& initial_blocked_addresses, bool skip_first_run_review )
{
  if( mp_core )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "startServices() called more than once";
    return;
  }

  mp_core = std::make_unique<Core>( m_vnumberManager );
  mp_corePublisher = std::make_unique<CorePublisher>( *mp_core );
  mp_corePublisher->setServices( this );
  mp_core->localNetworks().setProbe( &m_localNetworkProbe );
  mp_core->setPowerSaveProbe( &m_powerSaveProbe );
  const QString program_path = QDir::toNativeSeparators( QCoreApplication::applicationFilePath() );
  if( m_presetFirewallProbe.hasPreset() )
    mp_core->firewallWatcher().setProbe( &m_presetFirewallProbe, program_path );
#ifdef Q_OS_WIN
  else
    mp_core->firewallWatcher().setProbe( &m_firewallProbe, program_path );
#endif
  // One resolution for the whole process, Core and ServiceHost alike.
  if( !identity_override.isNull() )
  {
    LocalIdentityResolution overridden;
    overridden.uuid = identity_override;
    overridden.source = LocalIdentityResolution::Source::Overridden;
    m_localIdentity = overridden;
  }
  const LocalIdentityResolution local_identity = localIdentity();

  mp_core->setCirclesPolicy( m_circlesPolicy ); // before the local user is loaded: applied over the user's own values
  QStringList public_announcements_warnings;
  mp_core->setPublicAnnouncementsPolicy( RcPolicy::publicAnnouncementsPolicy( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setSecureDeletePolicy( RcPolicy::alwaysDeleteSecurely( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setVoiceMessagesPolicy( RcPolicy::voiceMessages( m_rcFilePath, &public_announcements_warnings ) );
  QStringList keep_messages_warnings;
  const std::optional<MessageRetention::Rule> keep_messages = RcPolicy::keepMessages( m_rcFilePath, &keep_messages_warnings );
  for( QString& warning : keep_messages_warnings )
    warning = QStringLiteral( "%1: %2" ).arg( LogText::ownPath( m_rcFilePath ), warning );
  mp_core->setKeepMessagesPolicy( keep_messages, keep_messages_warnings.join( QLatin1Char( ' ' ) ) );
  mp_core->setBeepSendPolicy( RcPolicy::beepSend( m_rcFilePath, &public_announcements_warnings ) );
  DisplayNameRule display_name_rule = RcPolicy::displayNameRule( m_rcFilePath, &public_announcements_warnings );
  const LocalIdentity::OsAccountInfo system_account = m_systemAccount();
  display_name_rule.setAccountName( system_account.accountName );
  display_name_rule.setInVerifiedDomain( system_account.domainVerified );
  if( display_name_rule.asksDirectory() )
    display_name_rule.setLastDirectoryName( LocalUserStore::lastDirectoryName( m_settings, display_name_rule.accountName() ) );
  else if( !dataFolderReadOnly() )
    LocalUserStore::forgetDirectoryName( m_settings );
  mp_core->setDisplayNameRule( display_name_rule );
  mp_core->setDefaultDisplayName( m_defaultDisplayName );
  mp_core->setKeyChangesWaitByPolicy( RcPolicy::keyChangesWaitForThePerson( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setPasswordHoldersAreContactsByPolicy( RcPolicy::passwordHoldersAreContacts( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setOfficeLockedByPolicy( RcPolicy::officeLocked( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setAwayAfterMinutesDefault( RcPolicy::awayAfterMinutesDefault( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setBeepSoundDefault( RcPolicy::beepSoundDefault( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setWindowAlertDefault( RcPolicy::flashWindowDefault( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setWindowShownOnMessageDefault( RcPolicy::showWindowDefault( m_rcFilePath, &public_announcements_warnings ) );
  mp_core->setNewMessagesBarDefault( RcPolicy::newMessagesBarDefault( m_rcFilePath, &public_announcements_warnings ) );
  for( const QString& warning : std::as_const( public_announcements_warnings ) )
    qCWarning( lcApp ) << qPrintable( objectName() ) << qPrintable( QStringLiteral( "%1: %2" ).arg( LogText::ownPath( m_rcFilePath ), warning ) );
  mp_core->setListedHostsPolicy( m_listedHostsPolicy );
  mp_core->setHostsFileLines( m_userHostsFileLines, m_administratorHostsFileLines );
  mp_core->setPolicyFilePaths( m_rcFilePath, m_hostsFilePaths );
  mp_core->setFileTransferPolicy( RcPolicy::fileTransferPolicy( m_rcFilePath ) );
  mp_core->turnBluetoothOff( m_bluetoothTurnedOff ); // None turns nothing off
  mp_core->setLocalNodeClass( m_nodeClass );
  mp_core->setLocalOperatingSystem( QSysInfo::productType() );
  mp_core->setLocalReadableImageTypes( m_readableImageTypes );
  mp_core->setInterfaceLanguage( m_interfaceLanguage );
  mp_core->setHoldsPeersUntilJudged( true ); // nothing of a peer is shown before its circles are judged
  mp_core->setMinimumPasswordProtection( m_minimumPasswordProtection );
  // A store that writes a file in the data folder: a refused save is the folder's (Core::reportDatabasePasswordUnsaved()).
  mp_core->setSecretStoreIsFile( m_injectedSecretStoreIsFile );
  mp_core->setDataFolderReadOnly( dataFolderReadOnly() ); // before the local user is loaded: nothing written into the data folder this run
  mp_core->initializeLocalUser( m_settings, secretStore(), local_identity.uuid,
                                m_appVersionOverride.isEmpty() ? QCoreApplication::applicationVersion() : m_appVersionOverride,
                                m_buildEpochSecs );
  mp_core->setLocalIdentitySeed( local_identity.seed );
  // The default folder's identity into the keyring, beside the master: a lost folder brings it back with its keys.
  // Not a derived one (it follows the account) nor an override (this run only).
  if( mp_identityKeeper && mp_core->e2eIdentity() && local_identity.source != LocalIdentityResolution::Source::Derived
      && local_identity.source != LocalIdentityResolution::Source::Overridden )
    mp_identityKeeper->keep( local_identity.uuid, mp_core->e2eIdentity()->rootSecret(), mp_core->e2eIdentity()->publicKey() );

  // Before ServiceHost exists: its first network start reads it, and so
  // the first Announce is already sealed (Core::setNetworkPasswordOverride()).
  if( !m_networkPasswordOverride.isEmpty() )
    mp_core->setNetworkPasswordOverride( m_networkPasswordOverride );

  // After initializeLocalUser() has read beebeep6.ini, so the command line
  // wins over the file -- and before anything connects. The administrator's
  // rc on top, its names locked against set_parameter (RcParameterLayer).
  const RcParameterLayer layer = RcParameterLayer::plan( RcPolicy::namedParameters( m_rcFilePath ), m_namedParameters, BuildKind::c_isDebug );
  for( const QString& warning : layer.warnings )
    qCWarning( lcApp ) << qPrintable( objectName() ) << qPrintable( warning );
  for( const auto& [name, value] : layer.toApply )
  {
    QString error;
    if( !mp_core->setNamedParameter( name, value, &error ) )
      qCWarning( lcApp ) << qPrintable( objectName() ) << "ignoring" << qPrintable( name + QLatin1Char( '=' ) + value ) << "--" << qPrintable( error );
  }
  mp_core->lockParameters( layer.locked );

  // Checked *after* cleaning, not before: --display-name="   " (or a value
  // made only of characters cleanName() strips) is non-empty as typed and
  // empty once cleaned, and applying that would wipe a perfectly good
  // saved name -- Core::initializeLocalUser() would then have to rescue it
  // with a uuid-derived stand-in. Ignoring the option instead keeps the
  // name the user already has.
  const QString cleaned_display_name_override = TextRules::cleanName( display_name_override );
  if( display_name_override.isEmpty() != cleaned_display_name_override.isEmpty() )
    qCWarning( lcApp ) << qPrintable( objectName() ) << "ignoring --display-name: nothing visible is left of it once cleaned";

  mp_core->useCommandLineDisplayName( cleaned_display_name_override );
  if( mp_core->displayNameRule().asksDirectory() )
    askDirectoryNames();

  Core* core = mp_core.get();
  connect( core, &Core::userConnected, this, [ this, core ]( VNumber user_id )
  {
    const User user = core->userManager().findUser( user_id );
    qCDebug( lcApp ) << qPrintable( objectName() ) << "peer connected -- id" << user.id() << "uuid" << qPrintable( user.privateUuid().toString( QUuid::WithoutBraces ) );
  } );
  connect( core, &Core::userDisconnected, this, [ this ]( VNumber user_id )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "peer disconnected -- id" << user_id;
  } );
  connect( core, &Core::userUpdated, this, [ this ]( VNumber user_id )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "user updated -- id" << user_id;
  } );
  connect( core, &Core::notificationRaised, this, [ this ]( const Notification& notification )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "notification --" << qPrintable( LogText::quoted( notification.text().english() ) );
  } );

  // Before ServiceHost ever starts a network thread: the counters need the
  // heartbeat's own interval to tell a late tick from a normal one.
  mp_core->networkStats().setTickIntervalMsecs( m_tickManager.intervalMsecs() );

  mp_serviceHost = std::make_unique<ServiceHost>( *mp_core, m_securityManager, secretStore(), m_vnumberManager, m_tickManager,
                                                  local_identity.uuid, std::make_shared<DatabaseMain>() );
  mp_corePublisher->setServiceHost( mp_serviceHost.get() );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  mp_serviceHost->setLegacyVoiceConverter( mp_legacyVoiceConverter );
#endif
  mp_corePublisher->setChatArchiveService( &mp_serviceHost->chatArchiveService() );
  mp_serviceHost->setDiscoveryEnabled( m_discoveryEnabled );
  BackupExport* backup_export = &mp_serviceHost->backupExport();
  mp_core->setBackupExportStarter( [ this ]( const QString& target_path, QString&& password ) { return startBackupExport( target_path, std::move( password ) ); },
                                   [ backup_export ]() { backup_export->cancel(); } );
  connect( backup_export, &BackupExport::progress, mp_core.get(), &Core::reportBackupExportProgress );
  connect( backup_export, &BackupExport::finished, mp_core.get(), &Core::reportBackupExportFinished );
  // Read on this thread when the export's copies are back, never before: the copies are the moment.
  mp_serviceHost->backupExport().setTakeKeys( [ this ]( QVariantMap* settings, QMap<QString, QByteArray>* secrets )
  {
    const EncryptedFileSecretStore* file_store = dynamic_cast<const EncryptedFileSecretStore*>( &m_secretStore );
    if( file_store == nullptr || file_store->entries( *secrets ) != SecretStoreInterface::Result::Ok )
    {
      qCWarning( lcApp ) << qPrintable( objectName() ) << "cannot list the secrets for a backup: the store is not a loaded beebeep.secrets";
      return false;
    }
    const int left_out = SecretPortability::keepTravelling( *secrets );
    if( left_out > 0 )
      qCDebug( lcApp ) << qPrintable( objectName() ) << "leaves" << left_out << "secret(s) of this computer out of the backup";
    *settings = SettingsPortability::travelling( m_settings );
    return true;
  } );
  mp_serviceHost->setDataRefused( m_injectedDataRefused );
  mp_serviceHost->setHostsToContact( m_hostsToContact );
  mp_serviceHost->setListedHostsPolicy( m_listedHostsPolicy );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  mp_serviceHost->setLegacyBridgeEnabled( LegacyBridgeSettings::isEnabled( m_settings ) );
  mp_serviceHost->setLegacyOwnUserHash( m_legacyOwnUserHash );
  // A toggle from the settings screen: Core emits this right before the
  // networkRestartRequested() that rebuilds NetworkManager with or without the bridge.
  connect( mp_core.get(), &Core::legacyBridgeEnabledChanged, mp_serviceHost.get(), &ServiceHost::setLegacyBridgeEnabled );
#endif

  connect( mp_serviceHost.get(), &ServiceHost::databaseReady, this, [ this ]( bool opened_successfully, DatabaseOpenFailure open_failure )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "database" << ( opened_successfully ? "opened successfully" : "failed to open" )
                     << "failure" << static_cast<int>( open_failure );
    // A database opened under it: the uuid owns this data folder, and is never derived again.
    const bool after_retry = m_databaseRetryPending;
    m_databaseRetryPending = false;
    if( opened_successfully && m_localIdentity && LocalIdentityStore::confirm( m_settings, *m_localIdentity ) )
    {
      qCDebug( lcApp ) << qPrintable( objectName() ) << "local identity stored:" << qPrintable( m_localIdentity->uuid.toString( QUuid::WithoutBraces ) );
      m_localIdentity->source = LocalIdentityResolution::Source::Stored;
      // A folder whose uuid was not stored yet, reachable again on "Try again".
      if( after_retry )
        qCWarning( lcApp ) << qPrintable( objectName() ) << "a retried open opened the database under a uuid not stored yet --"
                           << "the history is kept, but this installation's identity is now"
                           << qPrintable( m_localIdentity->uuid.toString( QUuid::WithoutBraces ) )
                           << "for good, and an E2E key held under a previous uuid is not carried over";
    }
    mp_core->reportDatabaseAvailability( !opened_successfully, open_failure );
  } );
  connect( mp_serviceHost.get(), &ServiceHost::networkReady, this, [ this ]( bool started_successfully )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "network services" << ( started_successfully ? "started successfully" : "failed to start" );
  } );

  // Core::retryDatabaseOpen()/startFreshDatabase() are the only ways
  // either signal below fires, both after a databaseReady(false, true) the UI
  // already reacted to. Neither handler re-checks that: stop()+start() while
  // healthy is harmless, just redundant.
  connect( mp_core.get(), &Core::databaseRetryRequested, this, [ this ]()
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "retrying database open";
    m_databaseRetryPending = true;
    mp_serviceHost->stop();
    startServiceHost();
  } );
  connect( mp_core.get(), &Core::databaseNewKeysRequested, this, [ this ]()
  {
    mp_serviceHost->stop();
    // The secrets and the databases they sealed, one group, all or none: a database alone aside would be the wrong half.
    const QString folder = QFileInfo( m_settings.fileName() ).absolutePath();
    const QStringList group = QStringList{ QStringLiteral( "beebeep.secrets" ) } + SetAside::databaseFiles();
    const bool nothing_to_move = std::none_of( group.cbegin(), group.cend(), [ &folder ]( const QString& name ) { return QFile::exists( folder + QLatin1Char( '/' ) + name ); } );
    const std::optional<QString> entry = nothing_to_move ? std::nullopt : SetAside::move( folder, SetAsideReason::NewKeys, group, QDateTime::currentDateTime() );
    const bool done = nothing_to_move || entry.has_value();
    qCWarning( lcApp ) << qPrintable( objectName() ) << "start with new keys:" << ( done ? "beebeep.secrets and the databases set aside in" : "beebeep.secrets could not be set aside -- nothing was changed;" )
                       << qPrintable( entry.value_or( QString() ) ) << "-- the next start makes new keys";
    emit mp_core->databaseNewKeysSetAside( done );
  } );
  connect( mp_core.get(), &Core::databaseStartFreshRequested, this, [ this ]()
  {
    mp_serviceHost->stop();

    // Set aside, never deleted -- recoverable later if the password is ever
    // remembered. **Deliberately beecache.db with it**, in the same entry: it
    // is sealed by the same password and holds the voice notes and the
    // thumbnails, which the fresh database's first sweep would delete as
    // named by no transfer. Each file's journal goes with it.
    if( !SetAside::move( QFileInfo( m_settings.fileName() ).absolutePath(), SetAsideReason::StartFresh, SetAside::databaseFiles(), QDateTime::currentDateTime() )
          .has_value() )
      qCWarning( lcApp ) << qPrintable( objectName() ) << "start fresh: the databases could not be set aside -- a fresh one will likely fail too";

    qCDebug( lcApp ) << qPrintable( objectName() ) << "starting a fresh database";
    startServiceHost();
  } );
  connect( mp_core.get(), &Core::networkRestartRequested, this, [ this ]()
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "live-restarting network+Bluetooth services (config change)";
    mp_serviceHost->restartNetworkAndBluetooth();
  } );

  m_listenPort = listen_port;
  m_initialBlockedAddresses = initial_blocked_addresses;
  mp_core->setInitialBlockedAddresses( initial_blocked_addresses );

  if( m_injectedDataRefused == DatabaseOpenFailure::RestorePending )
  {
    // **A backup waits for its password: the services never start this run**: no database thread, no network, no
    // Bluetooth -- the identity is about to change. Core is told at once, so the window shows the restore screen
    // whatever the profile's state (a new computer has none yet); the run ends by starting again.
    qCDebug( lcApp ) << qPrintable( objectName() ) << "a backup waits for its password: the services stay down";
    mp_core->reportDatabaseAvailability( true, DatabaseOpenFailure::RestorePending );
  }
  else if( skip_first_run_review || mp_core->isLocalProfileConfigured() )
  {
    startServiceHost();
  }
  else if( !m_welcomeShown && confirmFirstRunAlone() )
  {
    startServiceHost();
  }
  else
  {
    // Genuine first run: defer opening the database/starting the network
    // until Core::confirmLocalProfile() confirms it (the first-run screen
    // is shown until then) -- see Core::localProfileConfirmed(). Whatever
    // the settings' flag says by then: once is enough, hence
    // SingleShotConnection, and a start while active does nothing anyway.
    connect( mp_core.get(), &Core::localProfileConfirmed, this,
      [ this ]() { startServiceHost(); }, Qt::SingleShotConnection );
  }
}

bool CoreServices::confirmFirstRunAlone()
{
  const User local_user = mp_core->userManager().localUser();
  const QString name = local_user.profile().displayName();
  if( dataFolderReadOnly() || TextRules::validateName( name ) != TextRules::NameProblem::None || name == TextRules::fallbackName( local_user.privateUuid() ) )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "the rc's [Window] ShowWelcome is false, but the first start asks all the same:"
                       << ( dataFolderReadOnly() ? "nothing is written into the data folder this run" : "there is no name to use" );
    return false;
  }

  qCInfo( lcApp ) << qPrintable( objectName() ) << "first start with no question ([Window] ShowWelcome=false in the rc): the profile is confirmed as"
                  << qPrintable( LogText::quoted( name ) );
  LocalUserStore::setLegacyImportToOffer( m_settings, true );
  mp_core->confirmLocalProfile();
  m_isFirstRunConfirmedAlone = true;
  return true;
}

void CoreServices::startServiceHost()
{
  const QString database_path = QFileInfo( m_settings.fileName() ).absolutePath() + QStringLiteral( "/beebeep.db" );
  mp_serviceHost->start( database_path, m_listenPort, NetworkDefaults::c_broadcastPort, m_initialBlockedAddresses );
}

void CoreServices::setNamedParameters( const QStringList& parameters )
{
  m_namedParameters = parameters;
}

void CoreServices::setNetworkPasswordOverride( const QByteArray& password )
{
  m_networkPasswordOverride = password;
}

void CoreServices::setAppVersionOverride( const QString& app_version )
{
  m_appVersionOverride = app_version;
}

void CoreServices::setMinimumPasswordProtection( std::optional<SmartPasswordProtection::Level> minimum ) noexcept
{
  m_minimumPasswordProtection = minimum;
}

void CoreServices::setFirewallFactsPreset( const QString& preset_name )
{
  m_presetFirewallProbe.setPreset( preset_name );
}

void CoreServices::setDiscoveryEnabled( bool enabled ) noexcept
{
  m_discoveryEnabled = enabled;
  if( mp_serviceHost )
    mp_serviceHost->setDiscoveryEnabled( enabled );
}

void CoreServices::setHostsToContact( const QList<HostToContact>& hosts )
{
  m_hostsToContact = hosts;
  if( mp_serviceHost )
    mp_serviceHost->setHostsToContact( hosts );
}

void CoreServices::setHostsFileLines( const QList<HostToContact>& user_hosts, const QList<HostToContact>& administrator_hosts )
{
  m_administratorHostsFileLines = administrator_hosts;
  m_userHostsFileLines = user_hosts;
  m_userHostsFileLines.removeIf( [ &administrator_hosts ]( const HostToContact& host )
  {
    return std::ranges::any_of( administrator_hosts, [ &host ]( const HostToContact& listed ) { return listed.isSameAs( host ); } );
  } );
  if( mp_core )
    mp_core->setHostsFileLines( m_userHostsFileLines, m_administratorHostsFileLines );
  setHostsToContact( m_administratorHostsFileLines + m_userHostsFileLines );
}

void CoreServices::setPolicyFilePaths( const QString& rc_file_path, const QStringList& hosts_file_paths )
{
  m_rcFilePath = rc_file_path;
  m_hostsFilePaths = hosts_file_paths;
  if( mp_core )
    mp_core->setPolicyFilePaths( rc_file_path, hosts_file_paths );
}

void CoreServices::setListedHostsPolicy( const ListedHostsPolicy& policy )
{
  m_listedHostsPolicy = policy;
  if( mp_core )
    mp_core->setListedHostsPolicy( policy );
  if( mp_serviceHost )
    mp_serviceHost->setListedHostsPolicy( policy );
}

void CoreServices::setCirclesPolicy( const CirclesPolicy& policy )
{
  m_circlesPolicy = policy;
  if( mp_core )
    mp_core->setCirclesPolicy( policy );
}

void CoreServices::setBluetoothTurnedOff( BluetoothSearchProblem why ) noexcept
{
  m_bluetoothTurnedOff = why;
}

void CoreServices::setNodeClass( NodeClass node_class )
{
  m_nodeClass = node_class;
  if( mp_core )
    mp_core->setLocalNodeClass( node_class );
}

void CoreServices::setReadableImageTypes( const QStringList& mime_types )
{
  m_readableImageTypes = mime_types;
  if( mp_core )
    mp_core->setLocalReadableImageTypes( mime_types );
}

void CoreServices::setInterfaceLanguage( const QString& translation_language )
{
  m_interfaceLanguage = translation_language;
  if( mp_core )
    mp_core->setInterfaceLanguage( translation_language );
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void CoreServices::setLegacyVoiceConverter( std::shared_ptr<const LegacyVoiceConverterInterface> converter )
{
  mp_legacyVoiceConverter = std::move( converter );
  if( mp_serviceHost )
    mp_serviceHost->setLegacyVoiceConverter( mp_legacyVoiceConverter );
}
#endif

bool CoreServices::startConsoleServer( const QString& name, const ConsoleServerConfig& config, QString* error )
{
  if( !mp_core )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "startConsoleServer() called before startServices()";
    if( error != nullptr )
      *error = QStringLiteral( "the console cannot start before the services" );
    return false;
  }

  // Built first: on Windows a client reads "busy" from take() to the listen, so nothing else runs between them.
  auto server = std::make_unique<ConsoleServer>( *mp_core, config, this );
  QString place_error;
  auto place = std::make_unique<ConsoleSocketPlace>();
  if( !place->take( name, &place_error ) )
  {
    if( error != nullptr )
      *error = place_error;
    return false;
  }
  if( !server->listen( place->path() ) )
  {
    if( error != nullptr )
      *error = QStringLiteral( "the console cannot listen on \"%1\": %2" ).arg( place->path(), server->errorString() );
    return false;
  }
  place->releaseFirstInstance();
  mp_consoleServer = std::move( server );
  mp_consoleSocketPlace = std::move( place );
  // Every start, the first and the one Settings switches on: the server is new each time.
  if( mp_serviceHost )
    mp_consoleServer->setChatArchiveService( &mp_serviceHost->chatArchiveService() );
  mp_consoleServer->setGuiStallWatchdog( mp_guiStallWatchdog );
  mp_consoleServer->setGui( mp_consoleGui, mp_consoleGuiContext );
  if( m_consoleAvatarPreparer )
    mp_consoleServer->setAvatarPreparer( m_consoleAvatarPreparer );
  connect( mp_consoleServer.get(), &ConsoleServer::connectedCountChanged, this, &CoreServices::consoleFactsChanged );
  connect( mp_consoleServer.get(), &ConsoleServer::highestConnectedScopeChanged, this, &CoreServices::consoleFactsChanged );
  qCDebug( lcApp ) << qPrintable( objectName() ) << "console started on" << mp_consoleServer->fullServerName();
  emit consoleServerChanged();
  emit consoleFactsChanged();
  return true;
}

void CoreServices::stopConsoleServer( ConsoleCloseReason reason, ConsoleServer::FarewellWait wait )
{
  if( !mp_consoleServer )
    return;

  qCDebug( lcApp ) << qPrintable( objectName() ) << "stopping the console on" << mp_consoleServer->fullServerName()
                   << "with" << mp_consoleServer->connectedCount() << "program(s) connected";
  mp_consoleServer->closeAll( reason, wait );
  // No new program, and the socket file gone, before the lock beside it.
  mp_consoleServer->close();
  if( mp_consoleServer->isRunningCommand() || mp_consoleServer->hasPendingFarewells() )
  {
    // Under a handler's nested event loop, or a farewell still on its way: destroyed after both, from the event loop.
    qCDebug( lcApp ) << qPrintable( objectName() ) << "keeps the stopped console until its running command returns and its farewells are read";
    mp_retiringConsoleServer = std::move( mp_consoleServer );
    const auto retire_when_idle = [ this ]()
    {
      if( mp_retiringConsoleServer && !mp_retiringConsoleServer->isRunningCommand() && !mp_retiringConsoleServer->hasPendingFarewells() )
        QTimer::singleShot( 0, this, [ this ]() { mp_retiringConsoleServer.reset(); } );
    };
    connect( mp_retiringConsoleServer.get(), &ConsoleServer::commandsFinished, this, retire_when_idle );
    connect( mp_retiringConsoleServer.get(), &ConsoleServer::farewellsFinished, this, retire_when_idle );
  }
  mp_consoleServer.reset();
  mp_consoleSocketPlace.reset();
  emit consoleServerChanged();
  emit consoleFactsChanged();
}

void CoreServices::setConsoleGui( ConsoleGuiInterface* gui, QObject* context )
{
  mp_consoleGui = gui;
  mp_consoleGuiContext = context;
  if( mp_consoleServer )
    mp_consoleServer->setGui( gui, context );
  // A stopped console still answering its last commands must not reach a window that is going.
  if( mp_retiringConsoleServer )
    mp_retiringConsoleServer->setGui( gui, context );
}

void CoreServices::setConsoleAvatarPreparer( std::function<QByteArray( const QString& file_path )> preparer )
{
  m_consoleAvatarPreparer = std::move( preparer );
  if( mp_consoleServer )
    mp_consoleServer->setAvatarPreparer( m_consoleAvatarPreparer );
}

void CoreServices::reportSessionActivity( bool active, const QString& reason )
{
  if( mp_consoleServer )
    mp_consoleServer->reportSessionActivity( active, reason );
}

void CoreServices::startGuiStallWatchdog( QObject& watched )
{
  if( !mp_core || mp_guiStallWatchdogThread )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "startGuiStallWatchdog():" << ( mp_core ? "already started" : "called before startServices()" );
    return;
  }

  mp_guiStallWatchdogThread = std::make_unique<QThread>();
  mp_guiStallWatchdogThread->setObjectName( QStringLiteral( "GuiStallWatchdogThread" ) );
  mp_guiStallWatchdog = new GuiStallWatchdog( watched, mp_core->networkStats() );
  mp_guiStallWatchdog->setConfig( mp_core->diagnosticsConfig() );
  mp_guiStallWatchdog->moveToThread( mp_guiStallWatchdogThread.get() );
  connect( mp_guiStallWatchdogThread.get(), &QThread::finished, mp_guiStallWatchdog, &QObject::deleteLater );
  // Queued by placement: the watchdog lives on its own thread.
  connect( mp_core.get(), &Core::diagnosticsConfigChanged, mp_guiStallWatchdog, &GuiStallWatchdog::setConfig );
  mp_guiStallWatchdogThread->start();
  QMetaObject::invokeMethod( mp_guiStallWatchdog, ThreadHandOff::wrap( [ watchdog = mp_guiStallWatchdog ]() { watchdog->start(); } ), Qt::QueuedConnection );
  if( mp_consoleServer )
    mp_consoleServer->setGuiStallWatchdog( mp_guiStallWatchdog );
}

void CoreServices::stopGuiStallWatchdog()
{
  if( !mp_guiStallWatchdogThread )
    return;

  // The watchdog never waits on this thread, so this wait always ends; its timer stops on its own thread, in its destructor.
  mp_guiStallWatchdogThread->quit();
  mp_guiStallWatchdogThread->wait();
  mp_guiStallWatchdog = nullptr;
  mp_guiStallWatchdogThread.reset();
}

void CoreServices::pause()
{
  if( mp_guiStallWatchdog )
    QMetaObject::invokeMethod( mp_guiStallWatchdog, ThreadHandOff::wrap( [ watchdog = mp_guiStallWatchdog ]() { watchdog->stop(); } ), Qt::QueuedConnection );

  if( !m_tickManager.isActive() )
    return;

  qCDebug( lcApp ) << qPrintable( objectName() ) << "pausing the shared heartbeat";
  m_tickManager.stopTicks();
}

void CoreServices::resume()
{
  if( mp_guiStallWatchdog )
    QMetaObject::invokeMethod( mp_guiStallWatchdog, ThreadHandOff::wrap( [ watchdog = mp_guiStallWatchdog ]() { watchdog->start(); } ), Qt::QueuedConnection );

  if( m_tickManager.isActive() )
    return;

  qCDebug( lcApp ) << qPrintable( objectName() ) << "resuming the shared heartbeat";
  m_tickManager.startTicks();
}

void CoreServices::onBroughtBackToFront()
{
  resume();
  if( mp_core )
    mp_core->onBroughtBackToFront();
}

void CoreServices::stopForSessionEnd()
{
  mp_directoryNamesAsker.reset(); // see the destructor
  if( !mp_serviceHost )
  {
    m_settings.sync(); // a genuine first run still on its first-run screen: nothing else open yet
    return;
  }

  qCDebug( lcApp ) << qPrintable( objectName() ) << "stopping the services now: the OS session is ending";
  // The system's end, not the person's: the farewell is written and the connections cut, nothing waited for.
  stopConsoleServer( ConsoleCloseReason::Quitting, ConsoleServer::FarewellWait::NoWait );
  pause();
  if( mp_core )
  {
    mp_core->noteClockSeen(); // the last instant this installation ran at: the next start's own floor
    mp_core->keepUnusedCompactMessageIds();
  }
  m_quitAskedBySystem = true;
  mp_serviceHost->stop( ServiceHost::StopReason::SessionEnd );
  m_settings.sync();
}

void CoreServices::onSystemSuspending( const std::function<void()>& bye_written )
{
  pause();
  // Only a running network writes the Bye, and only it calls bye_written back.
  const bool network_answers = mp_serviceHost && mp_serviceHost->isNetworkRunning();
  if( mp_core )
    mp_core->onSystemSuspending( network_answers ? bye_written : std::function<void()>() );
  if( !network_answers && bye_written )
    bye_written();
}

void CoreServices::onSystemResumed()
{
  resume();
  if( mp_core )
    mp_core->onSystemResumed();
}

void CoreServices::onWakeObserved( const QString& source )
{
  if( !mp_core || !mp_core->isSystemSuspended() )
    return;
  qCDebug( lcApp ) << qPrintable( objectName() ) << qPrintable( source ) << "woke BeeBEEP while the system's own resume never came -- resuming now";
  onSystemResumed();
}

void CoreServices::endPluginSession( const QUuid& session_id )
{
  if( mp_core && !mp_core->pluginHost().endSession( session_id, PluginSessionControlPayload::Reason::Ended ) )
    qCDebug( lcApp ) << qPrintable( objectName() ) << "the Hang up names session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) ) << "-- not running, nothing to end";
}

void CoreServices::onBackgroundWake()
{
  resume();
  if( mp_core )
    mp_core->onBackgroundWake();
}
