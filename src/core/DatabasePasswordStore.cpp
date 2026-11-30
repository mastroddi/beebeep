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

#include "DatabasePasswordStore.h"
#include "SecretStoreInterface.h"
#include "Log.h"

#include <QRandomGenerator>

namespace
{

/** The key's prefix; the installation's uuid completes it. The bare prefix, shared by every installation of one OS account in earlier builds, is never read. */
constexpr auto c_passwordKeyPrefix = "Database/EncryptionPassword";

/** Raw entropy, not a human-typed password -- length chosen generously, not tied to any KDF/cipher constant. */
constexpr int c_generatedPasswordSize = 32;

QString namespacedPasswordKey( const QUuid& local_private_uuid )
{
  return QLatin1String( c_passwordKeyPrefix ) + QLatin1Char( '/' ) + local_private_uuid.toString( QUuid::WithoutBraces );
}

}

namespace DatabasePasswordStore
{

bool holdsPassword( SecretStoreInterface& secret_store, const QUuid& local_private_uuid )
{
  QByteArray stored_password;
  return secret_store.read( namespacedPasswordKey( local_private_uuid ), stored_password ) == SecretStoreInterface::Result::Ok
         && !stored_password.isEmpty();
}

QByteArray loadOrCreate( SecretStoreInterface& secret_store, const QUuid& local_private_uuid, bool* p_save_failed, bool* p_read_failed )
{
  if( p_save_failed )
    *p_save_failed = false;
  if( p_read_failed )
    *p_read_failed = false;
  const QString namespaced_key = namespacedPasswordKey( local_private_uuid );

  QByteArray stored_password;
  const SecretStoreInterface::Result namespaced_result = secret_store.read( namespaced_key, stored_password );
  if( namespaced_result == SecretStoreInterface::Result::Ok && !stored_password.isEmpty() )
    return stored_password;

  // Result::Unavailable/AccessDenied means "could not read", not "does not
  // exist" -- the real incident this guards against: a transient keyring
  // hiccup must never be mistaken for "never had a password", or the
  // fallback below would mint and write a replacement that permanently
  // orphans whatever database was actually encrypted under the one that
  // just couldn't be read this time.
  if( namespaced_result != SecretStoreInterface::Result::NotFound )
  {
    qCWarning( lcDatabase ) << "DatabasePasswordStore: refusing to generate a replacement password -- the existing one could not be confirmed absent (secret store returned"
                             << static_cast<int>( namespaced_result ) << "rather than NotFound)";
    if( p_read_failed )
      *p_read_failed = namespaced_result == SecretStoreInterface::Result::AccessDenied || namespaced_result == SecretStoreInterface::Result::Unavailable;
    return QByteArray();
  }

  // **Deliberately no copy of the un-namespaced password of earlier
  // builds**: shared by every installation of one OS account, it would
  // give one installation's database key to another. A database still
  // under it no longer opens: the recovery screen offers a fresh start.

  QByteArray fresh_password( c_generatedPasswordSize, Qt::Uninitialized );
  QRandomGenerator::system()->fillRange(
    reinterpret_cast<quint32*>( fresh_password.data() ),
    c_generatedPasswordSize / static_cast<int>( sizeof( quint32 ) ) );

  const SecretStoreInterface::Result write_result = secret_store.write( namespaced_key, fresh_password );
  if( write_result != SecretStoreInterface::Result::Ok )
  {
    qCWarning( lcDatabase ) << "DatabasePasswordStore: the new database password could not be saved (secret store returned" << static_cast<int>( write_result )
                             << ") -- no database is opened under it";
    if( p_save_failed )
      *p_save_failed = true;
    return QByteArray();
  }
  return fresh_password;
}

bool setChosenPassword( SecretStoreInterface& secret_store, const QUuid& local_private_uuid, const QByteArray& password )
{
  const SecretStoreInterface::Result write_result = secret_store.write( namespacedPasswordKey( local_private_uuid ), password );
  if( write_result == SecretStoreInterface::Result::Ok )
    return true;

  qCWarning( lcDatabase ) << "DatabasePasswordStore: the chosen database password could not be saved (secret store returned" << static_cast<int>( write_result ) << ")";
  return false;
}

} // namespace DatabasePasswordStore
