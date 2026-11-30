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

#include "EncryptedFileSecretStore.h"
#include "Log.h"
#include "LogText.h"
#include "SecretBytes.h"

#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QSaveFile>

#include <algorithm>

namespace
{

/** Store format revision. Bumped whenever the serialized layout changes. */
constexpr quint8 c_storeFormatVersion = 1;

/**
 * Wipes every value of previous that current no longer holds: the secrets a save replaced, before their memory goes
 * back. A value both still share is left alone, and one held elsewhere too is left to that holder (SecretBytes::wipe()).
 */
void wipeReplaced( QMap<QString, QByteArray>& previous, const QMap<QString, QByteArray>& current )
{
  for( auto it = previous.begin(); it != previous.end(); ++it )
  {
    const auto now = current.constFind( it.key() );
    if( now == current.cend() || now.value().constData() != it.value().constData() )
      SecretBytes::wipe( it.value() );
  }
}

} // anonymous namespace

EncryptedFileSecretStore::EncryptedFileSecretStore( const QString& store_file_path, const QByteArray& master_secret, const SecurityManager& security_manager )
 : m_storeFilePath( store_file_path ),
   m_masterSecret( master_secret ),
   m_securityManager( security_manager ),
   m_formatVersion( c_storeFormatVersion )
{
}

EncryptedFileSecretStore::LoadResult EncryptedFileSecretStore::load()
{
  m_loaded = false;
  m_secrets.clear();
  m_formatVersion = c_storeFormatVersion;
  m_trailingBytes.clear();

  QFile store_file( m_storeFilePath );
  if( !store_file.exists() )
  {
    // A first run: an empty store nobody has written yet, not an error.
    m_loaded = true;
    return LoadResult::Created;
  }

  if( !store_file.open( QIODevice::ReadOnly ) )
  {
    qCWarning( lcApp ) << "EncryptedFileSecretStore cannot read" << qPrintable( LogText::ownPath( m_storeFilePath ) );
    return LoadResult::IoError;
  }

  const QByteArray encrypted = store_file.readAll();
  store_file.close();

  // Before any key: a later BeeBEEP's store is not "the wrong secret".
  if( SecurityManager::classifyPasswordBlob( encrypted ) == SecurityManager::PasswordBlobFormat::Newer )
  {
    qCWarning( lcApp ) << "EncryptedFileSecretStore:" << qPrintable( LogText::ownPath( m_storeFilePath ) ) << "was written by a newer version of BeeBEEP -- left as it is";
    return LoadResult::NewerBuild;
  }
  if( !encrypted.isEmpty() && SecurityManager::classifyPasswordBlob( encrypted ) == SecurityManager::PasswordBlobFormat::Foreign )
  {
    qCWarning( lcApp ) << "EncryptedFileSecretStore:" << qPrintable( LogText::ownPath( m_storeFilePath ) ) << "has a damaged header (" << encrypted.size() << "bytes) -- left as it is";
    return LoadResult::Damaged;
  }

  const QByteArray plaintext = m_securityManager.decryptBuffer( encrypted, m_masterSecret );
  if( plaintext.isNull() )
  {
    qCWarning( lcApp ) << "EncryptedFileSecretStore could not decrypt" << qPrintable( LogText::ownPath( m_storeFilePath ) ) << "with the given master secret";
    return LoadResult::WrongSecret;
  }

  QDataStream stream( plaintext );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < 1 )
  {
    qCWarning( lcApp ) << "EncryptedFileSecretStore does not understand the format of" << qPrintable( LogText::ownPath( m_storeFilePath ) );
    return LoadResult::IoError;
  }

  QMap<QString, QByteArray> secrets;
  stream >> secrets;
  if( stream.status() != QDataStream::Ok )
  {
    // Decrypted (so the master secret is right) but truncated or corrupt:
    // deliberately not Created, which would mint fresh secrets over the
    // existing database.
    qCWarning( lcApp ) << "EncryptedFileSecretStore could not parse" << qPrintable( LogText::ownPath( m_storeFilePath ) );
    return LoadResult::IoError;
  }

  m_secrets = secrets;
  m_formatVersion = std::max( version, c_storeFormatVersion );
  m_trailingBytes = plaintext.mid( stream.device()->pos() ); // a later version's fields, kept as they came
  m_loaded = true;
  qCDebug( lcApp ) << "EncryptedFileSecretStore loaded" << m_secrets.size() << "secret(s) from" << qPrintable( LogText::ownPath( m_storeFilePath ) );
  // A store an earlier build sealed with PBKDF2 is sealed again with
  // Argon2id at once, not at its next change: no file stays on the weaker
  // derivation. A failed rewrite leaves the readable one in place.
  if( !SecurityManager::isArgon2idBlob( encrypted ) )
  {
    if( save() )
      qCDebug( lcApp ) << "EncryptedFileSecretStore sealed" << qPrintable( LogText::ownPath( m_storeFilePath ) ) << "again with Argon2id";
    else
      qCWarning( lcApp ) << "EncryptedFileSecretStore could not seal" << qPrintable( LogText::ownPath( m_storeFilePath ) ) << "again with Argon2id -- kept as it was";
  }
  return LoadResult::Loaded;
}

bool EncryptedFileSecretStore::isNewerBuild( const QString& store_file_path )
{
  QFile store_file( store_file_path );
  if( !store_file.open( QIODevice::ReadOnly ) )
    return false; // absent or unreadable: load() says which
  return SecurityManager::classifyPasswordBlob( store_file.read( SecurityManager::c_overhead ) ) == SecurityManager::PasswordBlobFormat::Newer;
}

bool EncryptedFileSecretStore::isDamaged( const QString& store_file_path )
{
  QFile store_file( store_file_path );
  if( !store_file.open( QIODevice::ReadOnly ) || store_file.size() == 0 )
    return false; // absent, unreadable or empty: load() says which
  return SecurityManager::classifyPasswordBlob( store_file.read( SecurityManager::c_overhead ) ) == SecurityManager::PasswordBlobFormat::Foreign;
}

SecretStoreInterface::Result EncryptedFileSecretStore::entries( QMap<QString, QByteArray>& out_entries ) const
{
  if( !m_loaded )
    return Result::AccessDenied;
  out_entries = m_secrets;
  return Result::Ok;
}

SecretStoreInterface::Result EncryptedFileSecretStore::read( const QString& key, QByteArray& out_value ) const
{
  if( !m_loaded )
    return Result::AccessDenied;

  const auto it = m_secrets.constFind( key );
  if( it == m_secrets.constEnd() )
    return Result::NotFound;

  out_value = it.value();
  return Result::Ok;
}

SecretStoreInterface::Result EncryptedFileSecretStore::write( const QString& key, const QByteArray& value )
{
  if( !m_loaded )
    return Result::AccessDenied;

  QMap<QString, QByteArray> previous_secrets = m_secrets;
  m_secrets.insert( key, value );
  if( !save() )
  {
    m_secrets = previous_secrets;
    return Result::AccessDenied;
  }

  wipeReplaced( previous_secrets, m_secrets );
  return Result::Ok;
}

SecretStoreInterface::Result EncryptedFileSecretStore::writeAll( const QMap<QString, QByteArray>& secrets )
{
  if( !m_loaded )
    return Result::AccessDenied;

  QMap<QString, QByteArray> previous_secrets = m_secrets;
  for( auto it = secrets.cbegin(); it != secrets.cend(); ++it )
    m_secrets.insert( it.key(), it.value() );
  if( !save() )
  {
    m_secrets = previous_secrets; // as it was: the file kept its earlier content too (QSaveFile)
    return Result::AccessDenied;
  }

  wipeReplaced( previous_secrets, m_secrets );
  return Result::Ok;
}

SecretStoreInterface::Result EncryptedFileSecretStore::remove( const QString& key )
{
  if( !m_loaded )
    return Result::AccessDenied;

  if( m_secrets.remove( key ) == 0 )
    return Result::Ok; // already absent, as every other backend answers

  if( !save() )
    return Result::AccessDenied;

  return Result::Ok;
}

qsizetype EncryptedFileSecretStore::plaintextBytes( const QMap<QString, QByteArray>& secrets, qsizetype trailing_bytes ) noexcept
{
  // QDataStream at Qt_6_0: the format byte, the map's quint32 count, each QString and QByteArray a quint32 length
  // (0xFFFFFFFF for a null one, with nothing after it) and its bytes, UTF-16 for a text.
  qsizetype bytes = 1 + 4 + trailing_bytes;
  for( auto it = secrets.cbegin(); it != secrets.cend(); ++it )
    bytes += 4 + ( it.key().isNull() ? 0 : it.key().size() * 2 ) + 4 + ( it.value().isNull() ? 0 : it.value().size() );
  return bytes;
}

bool EncryptedFileSecretStore::save() const
{
  // **One block, reserved at its exact size and wiped after**: every secret is in it in clear.
  QByteArray plaintext;
  plaintext.reserve( plaintextBytes( m_secrets, m_trailingBytes.size() ) );
  const char* const block = plaintext.constData();
  {
    QDataStream stream( &plaintext, QIODevice::WriteOnly );
    stream.setByteOrder( QDataStream::BigEndian );
    stream.setVersion( QDataStream::Qt_6_0 );
    stream << m_formatVersion << m_secrets;
    stream.writeRawData( m_trailingBytes.constData(), static_cast<int>( m_trailingBytes.size() ) );
  }
  if( plaintext.constData() != block )
    qCWarning( lcApp ) << "EncryptedFileSecretStore: the plaintext outgrew its size -- an earlier block went back unwiped";

  // Argon2id: the master secret may be a password an administrator chose.
  const QByteArray encrypted = m_securityManager.encryptBufferArgon2id( plaintext, m_masterSecret );
  SecretBytes::wipe( plaintext );
  if( encrypted.isEmpty() )
  {
    qCWarning( lcApp ) << "EncryptedFileSecretStore could not encrypt its own store";
    return false;
  }

  QSaveFile store_file( m_storeFilePath );
  if( !store_file.open( QIODevice::WriteOnly ) )
  {
    qCWarning( lcApp ) << "EncryptedFileSecretStore cannot write" << qPrintable( LogText::ownPath( m_storeFilePath ) );
    return false;
  }

  store_file.write( encrypted );
  if( !store_file.commit() )
  {
    qCWarning( lcApp ) << "EncryptedFileSecretStore could not commit" << qPrintable( LogText::ownPath( m_storeFilePath ) );
    return false;
  }

#ifdef Q_OS_UNIX
  // Owner-only, re-asserted on every write -- cheap, and self-healing if a
  // backup restore ever loosens it (the same treatment QSettingsSecretStore
  // gives its own ini file).
  QFile::setPermissions( m_storeFilePath, QFileDevice::ReadOwner | QFileDevice::WriteOwner );
#endif

  return true;
}
