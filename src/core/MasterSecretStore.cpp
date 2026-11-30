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

#include "MasterSecretStore.h"
#include "SetAside.h"
#include "KeychainMasterSecret.h"
#include "Log.h"
#include "LogText.h"
#include "MasterSecretPayload.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>

MasterSecretStore::MasterSecretStore( SecretStoreInterface& keyring, SecretStoreInterface& settings, SecurityManager& security_manager )
  : m_keyring( keyring ), m_settings( settings ), m_securityManager( security_manager )
{
}

bool MasterSecretStore::open( const QString& data_folder, Folder folder, bool accept_new_keys )
{
  const bool default_folder = folder == Folder::Default;
  const QString store_path = data_folder + QStringLiteral( "/beebeep.secrets" );
  const QString master_key = QLatin1String( KeychainMasterSecret::c_key );
  // Set aside, never deleted: whoever finds the master secret again can still read it. On the answer "Start with new
  // keys" the databases it sealed go with it, in the same entry, all or none: a new password could never open them.
  const auto set_aside = [ &data_folder, accept_new_keys ]( const char* why )
  {
    QStringList group{ QStringLiteral( "beebeep.secrets" ) };
    if( accept_new_keys )
      group += SetAside::databaseFiles();
    const std::optional<QString> entry = SetAside::move( data_folder, accept_new_keys ? SetAsideReason::NewKeys : SetAsideReason::SecretsUnreadable, group,
                                                         QDateTime::currentDateTime() );
    qCWarning( lcApp ) << "BeeBEEP: beebeep.secrets" << why << "--" << ( entry.has_value() ? "set aside in" : "could not be set aside" )
                       << qPrintable( entry.value_or( QString() ) ) << ( entry.has_value() ? "and a new one made" : "" );
    return entry.has_value();
  };

  // A store a later BeeBEEP sealed: nothing here may set it aside, nor make a master for it. A store that refuses every
  // operation, as a refusing keyring leaves, so nothing is minted this run.
  if( EncryptedFileSecretStore::isNewerBuild( store_path ) )
  {
    qCWarning( lcApp ) << "BeeBEEP: beebeep.secrets was written by a newer version of BeeBEEP -- left as it is; no secret can be read this run";
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, QByteArray(), m_securityManager );
    mp_store = mp_fileStore.get();
    m_secretsNewer = true;
    return true;
  }
  // A store whose header is no BeeBEEP's: the same, told as a file that cannot be opened -- never set aside, no master made.
  if( EncryptedFileSecretStore::isDamaged( store_path ) )
  {
    qCWarning( lcApp ) << "BeeBEEP: beebeep.secrets has a damaged header -- left as it is; no secret can be read this run";
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, QByteArray(), m_securityManager );
    mp_store = mp_fileStore.get();
    m_secretsDamaged = true;
    return true;
  }

  // A master secret an earlier run kept in the settings file, when there was no keyring.
  QByteArray master_in_settings;
  const bool settings_read_master = m_settings.read( master_key, master_in_settings ) == SecretStoreInterface::Result::Ok;
  const bool settings_hold_master = settings_read_master && master_in_settings.size() == KeychainMasterSecret::c_size;
  // One of another size is a later build's, or damaged: never a key, never written over, and the store it may unlock
  // never set aside for want of a master.
  const bool settings_hold_other = settings_read_master && !settings_hold_master;

  QByteArray master_secret;
  MasterSecretPayload keyring_entry; // the one read of the keyring entry: the master, and the default folder's identity if kept
  SecretStoreInterface* master_store = &m_keyring;
  KeychainMasterSecret::Outcome outcome = KeychainMasterSecret::Outcome::Missing;
  if( folder == Folder::Portable )
  {
    // **A portable copy never asks the keyring**: its master is kept with its data, so the folder opens wherever it is
    // carried and leaves nothing on the computer it ran on -- read, made or moved, never the keyring's.
    qCDebug( lcApp ) << "BeeBEEP: a portable copy -- its master secret is kept in its own settings file, beside its data; the OS keyring is not used";
    master_store = &m_settings;
    outcome = KeychainMasterSecret::resolve( m_settings, QFileInfo::exists( store_path ), master_secret );
  }
  else
  {
    outcome = KeychainMasterSecret::resolve( m_keyring, QFileInfo::exists( store_path ) || settings_hold_master, master_secret, &keyring_entry );
  }
  // Neither the move into the keyring nor the no-keyring road for a portable copy: the settings file is its place.
  if( folder != Folder::Portable && outcome == KeychainMasterSecret::Outcome::Missing && settings_hold_master )
  {
    // A keyring now, none then: the master moves into it, and its cleartext copy goes once it is safely there.
    master_secret = master_in_settings;
    outcome = KeychainMasterSecret::Outcome::Read;
    keyring_entry = MasterSecretPayload();
    keyring_entry.master = master_secret;
    if( m_keyring.write( master_key, master_secret ) == SecretStoreInterface::Result::Ok )
    {
      m_settings.remove( master_key );
      qCDebug( lcApp ) << "BeeBEEP: the master secret moved from the settings file into the OS keyring";
    }
    else
    {
      // **Still the settings file's**: a keyring that refuses the write (its prompt cancelled, a locked one) keeps
      // nothing, so the master is read from where it is and the next start asks the keyring again.
      master_store = &m_settings;
      qCDebug( lcApp ) << "BeeBEEP: the OS keyring refused the master secret -- it stays in the settings file";
    }
  }
  else if( folder != Folder::Portable && outcome == KeychainMasterSecret::Outcome::Unavailable )
  {
    // No keyring at all (a Linux server, a desktop without Secret Service): the settings file, owner-only, holds the
    // master secret -- and only it; --secret-file keeps it anywhere else.
    qCWarning( lcApp ) << "BeeBEEP: no OS keyring -- the master secret is kept in the settings file, readable by this user only;"
                       << "--secret-file=<path> keeps it elsewhere";
    master_store = &m_settings;
    outcome = KeychainMasterSecret::resolve( m_settings, QFileInfo::exists( store_path ), master_secret );
  }

  if( outcome == KeychainMasterSecret::Outcome::Missing && settings_hold_other )
  {
    qCWarning( lcApp ) << "BeeBEEP: the settings file holds" << master_in_settings.size() << "bytes BeeBEEP cannot read as a master secret -- left as it is";
    outcome = KeychainMasterSecret::Outcome::Unreadable;
  }

  // **The person answers first** (a definite answer only: the keyring, or the settings file where there is none, says
  // it holds no master): no set-aside, no master minted, a store that refuses everything -- "Start with new keys"
  // (accept_new_keys) does what follows. A keyring that refuses or is locked never reaches here (Denied, below).
  if( outcome == KeychainMasterSecret::Outcome::Missing && !accept_new_keys )
  {
    qCWarning( lcApp ) << "BeeBEEP: beebeep.secrets does not open with this computer's key (no master secret here) -- nothing was changed";
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, QByteArray(), m_securityManager );
    mp_store = mp_fileStore.get();
    m_keyMissing = true;
    return true;
  }
  if( outcome == KeychainMasterSecret::Outcome::Missing )
  {
    if( !set_aside( "has no master secret" ) )
    {
      qCCritical( lcApp ) << "BeeBEEP: beebeep.secrets could not be set aside -- exiting without touching the database";
      return false;
    }
    outcome = KeychainMasterSecret::resolve( *master_store, false, master_secret, &keyring_entry );
  }

  switch( outcome )
  {
  case KeychainMasterSecret::Outcome::Read:
  case KeychainMasterSecret::Outcome::Created:
    break;
  case KeychainMasterSecret::Outcome::Denied:
    // A store never loaded refuses every operation: no secret is minted over the ones the keyring holds.
    qCWarning( lcApp ) << "BeeBEEP: the OS keyring refused the master secret -- no secret can be read this run";
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, QByteArray(), m_securityManager );
    mp_store = mp_fileStore.get();
    return true;
  case KeychainMasterSecret::Outcome::Unreadable:
    // A master BeeBEEP cannot read, the keyring's or the settings file's: the store it may unlock is left as it is, and
    // a store that refuses every operation keeps anything from being minted over it.
    qCWarning( lcApp ) << "BeeBEEP: the master secret is kept in a form this build cannot read -- no secret can be read this run";
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, QByteArray(), m_securityManager );
    mp_store = mp_fileStore.get();
    m_masterUnreadable = true;
    return true;
  case KeychainMasterSecret::Outcome::Missing:
  case KeychainMasterSecret::Outcome::Unavailable:
    // **Deliberately no secret kept anywhere else**, one per entry or in the clear: a store that refuses every
    // operation, as a refusing keyring leaves, so nothing is minted this run.
    if( folder == Folder::Portable )
      qCWarning( lcApp ) << "BeeBEEP: the master secret could not be kept in this folder's settings file -- no secret can be read this run";
    else
      qCWarning( lcApp ) << "BeeBEEP: no master secret could be kept, in the OS keyring nor in the settings file -- no secret can be read this run;"
                         << "--secret-file=<path> keeps it elsewhere";
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, QByteArray(), m_securityManager );
    mp_store = mp_fileStore.get();
    return true;
  }

  // The platform's default folder with its master in the OS keyring: its identity is kept there too, beside the master.
  if( master_store == &m_keyring && default_folder )
    mp_identityKeeper = std::make_unique<DefaultFolderIdentityKeeper>( m_keyring, keyring_entry );

  mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, master_secret, m_securityManager );
  EncryptedFileSecretStore::LoadResult load_result = mp_fileStore->load();
  if( load_result == EncryptedFileSecretStore::LoadResult::WrongSecret && !accept_new_keys )
  {
    // The same: another computer's master, or a new one where the old was lost -- the person answers first.
    qCWarning( lcApp ) << "BeeBEEP: beebeep.secrets does not open with this computer's key -- nothing was changed";
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, QByteArray(), m_securityManager );
    mp_store = mp_fileStore.get();
    m_keyMissing = true;
    return true;
  }
  if( load_result == EncryptedFileSecretStore::LoadResult::WrongSecret )
  {
    if( !set_aside( "does not decrypt with the master secret" ) )
    {
      qCCritical( lcApp ) << "BeeBEEP: beebeep.secrets could not be set aside -- exiting without touching the database";
      return false;
    }
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, master_secret, m_securityManager );
    load_result = mp_fileStore->load();
  }
  if( load_result == EncryptedFileSecretStore::LoadResult::NewerBuild || load_result == EncryptedFileSecretStore::LoadResult::Damaged ) // replaced meanwhile: as above
  {
    mp_fileStore = std::make_unique<EncryptedFileSecretStore>( store_path, QByteArray(), m_securityManager );
    mp_store = mp_fileStore.get();
    ( load_result == EncryptedFileSecretStore::LoadResult::NewerBuild ? m_secretsNewer : m_secretsDamaged ) = true;
    return true;
  }
  if( load_result != EncryptedFileSecretStore::LoadResult::Loaded && load_result != EncryptedFileSecretStore::LoadResult::Created )
  {
    qCCritical( lcApp ) << "BeeBEEP: beebeep.secrets could not be read -- exiting without touching the database";
    return false;
  }

  qCDebug( lcApp ) << "BeeBEEP: secrets come from beebeep.secrets, unlocked by the master secret"
                   << ( master_store == &m_settings ? "in the settings file" : "in the OS keyring" )
                   << ( outcome == KeychainMasterSecret::Outcome::Created ? "(created now)" : "" );
  mp_store = mp_fileStore.get();
  m_isFile = true;
  m_isMasterInSettingsFile = master_store == &m_settings;
  return true;
}

SecretStoreInterface* MasterSecretStore::store() noexcept
{
  return mp_store;
}

bool MasterSecretStore::isFile() const noexcept
{
  return m_isFile;
}

std::unique_ptr<DefaultFolderIdentityKeeper> MasterSecretStore::takeIdentityKeeper()
{
  return std::move( mp_identityKeeper );
}
