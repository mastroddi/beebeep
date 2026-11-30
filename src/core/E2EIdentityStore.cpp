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

#include "E2EIdentityStore.h"
#include "SecretStoreInterface.h"
#include "Log.h"

namespace
{

/**
 * The prefixes of the identity's two entries, each followed by "/" and the installation's uuid: the private one holds
 * the 32-byte root every key is derived from (E2EIdentityKeyExchange), the public one the X25519 public key it gives.
 */
constexpr auto c_privateKeyPrefix = "Identity/E2EPrivateKey";
constexpr auto c_publicKeyPrefix = "Identity/E2EPublicKey";
constexpr int c_x25519KeySize = 32;

QString namespacedKey( const char* prefix, const QUuid& local_private_uuid )
{
  return QLatin1String( prefix ) + QLatin1Char( '/' ) + local_private_uuid.toString( QUuid::WithoutBraces );
}

/**
 * @brief Reads both halves of a keypair, accepting them when the private root is present and correctly sized.
 *
 * **A half present in another size is never "absent"**: a later build may keep a tagged or hybrid key under the same
 * name. A private entry of another size makes the pair unavailable, so nothing is generated over it; a public entry of
 * another size is left as it is beside a good root (out_public_key comes back empty: nothing to compare or write).
 * @param public_other_size Set to true when the public entry is present in another size: it must not be written over.
 * @param out_unavailable Set to true if either read returned neither Ok nor NotFound, or the private entry is of another size -- the caller must not treat that as "genuinely absent".
 * @return True if the private root was read in its size.
 */
bool readKeypair( SecretStoreInterface& secret_store, const QString& private_key_key, const QString& public_key_key,
                   QByteArray& out_private_key, QByteArray& out_public_key, bool& out_unavailable, bool& public_other_size )
{
  out_unavailable = false;
  public_other_size = false;

  const SecretStoreInterface::Result private_result = secret_store.read( private_key_key, out_private_key );
  const SecretStoreInterface::Result public_result = secret_store.read( public_key_key, out_public_key );

  if( ( private_result != SecretStoreInterface::Result::Ok && private_result != SecretStoreInterface::Result::NotFound ) ||
      ( public_result != SecretStoreInterface::Result::Ok && public_result != SecretStoreInterface::Result::NotFound ) )
    out_unavailable = true;
  if( private_result == SecretStoreInterface::Result::Ok && out_private_key.size() != c_x25519KeySize )
  {
    qCWarning( lcCore ) << "E2EIdentityStore: the stored E2E private key is" << out_private_key.size() << "bytes, not" << c_x25519KeySize << "-- left as it is";
    out_unavailable = true;
  }
  if( public_result == SecretStoreInterface::Result::Ok && out_public_key.size() != c_x25519KeySize )
  {
    qCWarning( lcCore ) << "E2EIdentityStore: the stored E2E public key is" << out_public_key.size() << "bytes, not" << c_x25519KeySize << "-- left as it is";
    out_public_key.clear();
    public_other_size = true;
  }

  return !out_unavailable && out_private_key.size() == c_x25519KeySize;
}

}

namespace E2EIdentityStore
{

E2EIdentityKeyExchange loadOrCreate( SecretStoreInterface& secret_store, const QUuid& local_private_uuid, bool* out_was_freshly_generated )
{
  if( out_was_freshly_generated != nullptr )
    *out_was_freshly_generated = false;

  const QString namespaced_private_key = namespacedKey( c_privateKeyPrefix, local_private_uuid );
  const QString namespaced_public_key = namespacedKey( c_publicKeyPrefix, local_private_uuid );

  QByteArray stored_private_key;
  QByteArray stored_public_key;
  bool unavailable = false;
  bool public_other_size = false;

  if( readKeypair( secret_store, namespaced_private_key, namespaced_public_key, stored_private_key, stored_public_key, unavailable, public_other_size ) )
  {
    // The private entry holds the root; the public one is only a copy of what the root gives, written again when it
    // differs -- or is absent; never over one of another size.
    E2EIdentityKeyExchange identity( stored_private_key );
    if( identity.isValid() && !public_other_size && identity.publicKey() != stored_public_key )
    {
      qCDebug( lcCore ) << "E2EIdentityStore: the stored E2E public key is not the root's -- written again";
      secret_store.write( namespaced_public_key, identity.publicKey() );
    }
    return identity;
  }

  // Result::Unavailable/AccessDenied on either half means "could not
  // read", not "does not exist" -- see DatabasePasswordStore's own
  // identical guard for the real incident this prevents.
  if( unavailable || public_other_size )
  {
    qCWarning( lcCore ) << "E2EIdentityStore: refusing to generate a replacement keypair -- the existing one could not be confirmed absent";
    return E2EIdentityKeyExchange( QByteArray() );
  }

  // **Deliberately no copy of the un-namespaced keypair of earlier builds**:
  // it was one OS account's, so copying it to every uuid gave distinct
  // installations one private key. Unreleased builds have no past.
  E2EIdentityKeyExchange identity = E2EIdentityKeyExchange::generate();
  if( !identity.isValid() )
    return identity;

  secret_store.write( namespaced_private_key, identity.rootSecret() );
  secret_store.write( namespaced_public_key, identity.publicKey() );

  if( out_was_freshly_generated != nullptr )
    *out_was_freshly_generated = true;

  return identity;
}

bool restore( SecretStoreInterface& secret_store, const QUuid& local_private_uuid, const QByteArray& private_key, const QByteArray& public_key )
{
  if( local_private_uuid.isNull() || private_key.size() != c_x25519KeySize || public_key.size() != c_x25519KeySize )
    return false;
  const QString namespaced_private_key = namespacedKey( c_privateKeyPrefix, local_private_uuid );
  const QString namespaced_public_key = namespacedKey( c_publicKeyPrefix, local_private_uuid );
  QByteArray stored_private_key;
  QByteArray stored_public_key;
  bool unavailable = false;
  bool public_other_size = false;
  if( readKeypair( secret_store, namespaced_private_key, namespaced_public_key, stored_private_key, stored_public_key, unavailable, public_other_size ) )
    return stored_private_key == private_key && stored_public_key == public_key; // never over a keypair already there
  if( unavailable || public_other_size )
    return false;
  return secret_store.write( namespaced_private_key, private_key ) == SecretStoreInterface::Result::Ok
         && secret_store.write( namespaced_public_key, public_key ) == SecretStoreInterface::Result::Ok;
}

} // namespace E2EIdentityStore
