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

#include "NetworkPasswordStore.h"
#include "NetworkPasswordKeys.h"
#include "SecretStoreInterface.h"

#include <QCryptographicHash>
#include <QSettings>

#include <openssl/crypto.h>

namespace
{
constexpr auto c_enabledSettingsKey = "Network/UseNetworkPassword";
constexpr auto c_passwordSecretKey = "Network/Password";

/** The kept master key's entry: its derivation's label in the name, so another derivation finds none. */
constexpr auto c_masterKeySecretKey = "Network/PasswordKeyV2";

/** What masterKeyCheck() hashes before the password. */
constexpr char c_masterKeyCheckLabel[] = "beebeep-network-key-v2-check";

/** The check's size: a SHA-256. */
constexpr qsizetype c_checkSize = 32;
}

namespace NetworkPasswordStore
{

bool isEnabled( QSettings& settings )
{
  return settings.value( QLatin1String( c_enabledSettingsKey ), false ).toBool();
}

void setEnabled( QSettings& settings, bool enabled )
{
  settings.setValue( QLatin1String( c_enabledSettingsKey ), enabled );
}

QByteArray load( SecretStoreInterface& secret_store, bool* out_unreadable )
{
  QByteArray stored_password;
  const SecretStoreInterface::Result load_result = secret_store.read( QLatin1String( c_passwordSecretKey ), stored_password );
  if( out_unreadable != nullptr )
    *out_unreadable = load_result != SecretStoreInterface::Result::Ok && load_result != SecretStoreInterface::Result::NotFound;
  if( load_result == SecretStoreInterface::Result::Ok )
    return stored_password;
  return QByteArray();
}

bool save( SecretStoreInterface& secret_store, const QByteArray& password )
{
  if( password.isEmpty() )
  {
    const SecretStoreInterface::Result removed = secret_store.remove( QLatin1String( c_passwordSecretKey ) );
    return removed == SecretStoreInterface::Result::Ok || removed == SecretStoreInterface::Result::NotFound;
  }
  return secret_store.write( QLatin1String( c_passwordSecretKey ), password ) == SecretStoreInterface::Result::Ok;
}

QByteArray masterKeyCheck( const QByteArray& password )
{
  QCryptographicHash hash( QCryptographicHash::Sha256 );
  hash.addData( QByteArrayView( c_masterKeyCheckLabel, sizeof( c_masterKeyCheckLabel ) ) );
  hash.addData( password );
  return hash.result();
}

QByteArray loadMasterKey( SecretStoreInterface& secret_store, const QByteArray& password, bool* out_unreadable )
{
  QByteArray entry;
  const SecretStoreInterface::Result result = secret_store.read( QLatin1String( c_masterKeySecretKey ), entry );
  if( out_unreadable != nullptr )
    *out_unreadable = result != SecretStoreInterface::Result::Ok && result != SecretStoreInterface::Result::NotFound;

  QByteArray master;
  if( result == SecretStoreInterface::Result::Ok && entry.size() == NetworkPasswordKeys::c_keySize + c_checkSize
      && !password.isEmpty() && entry.right( c_checkSize ) == masterKeyCheck( password ) )
    master = entry.left( NetworkPasswordKeys::c_keySize );
  if( !entry.isEmpty() )
    OPENSSL_cleanse( entry.data(), static_cast<std::size_t>( entry.size() ) );
  return master;
}

bool saveMasterKey( SecretStoreInterface& secret_store, const QByteArray& password, const QByteArray& master_key )
{
  if( password.isEmpty() || master_key.size() != NetworkPasswordKeys::c_keySize )
    return false;
  QByteArray entry = master_key + masterKeyCheck( password );
  const bool saved = secret_store.write( QLatin1String( c_masterKeySecretKey ), entry ) == SecretStoreInterface::Result::Ok;
  OPENSSL_cleanse( entry.data(), static_cast<std::size_t>( entry.size() ) );
  return saved;
}

void removeMasterKey( SecretStoreInterface& secret_store )
{
  secret_store.remove( QLatin1String( c_masterKeySecretKey ) );
}

} // namespace NetworkPasswordStore
