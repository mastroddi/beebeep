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

#include "KeychainMasterSecret.h"
#include "Log.h"

#include <QRandomGenerator>

KeychainMasterSecret::Outcome KeychainMasterSecret::resolve( SecretStoreInterface& keychain, bool store_file_exists, QByteArray& out_master,
                                                            MasterSecretPayload* out_payload )
{
  const QString key = QLatin1String( c_key );
  QByteArray stored;
  switch( keychain.read( key, stored ) )
  {
  case SecretStoreInterface::Result::Ok:
  {
    bool ok = false;
    const MasterSecretPayload payload = MasterSecretPayload::fromByteArray( stored, &ok );
    if( ok && payload.master.size() == c_size )
    {
      out_master = payload.master;
      if( out_payload != nullptr )
        *out_payload = payload;
      return Outcome::Read;
    }
    // Never used as a key, never written over: a later build may keep its master in another size or form. With a store
    // file, that file may be the item's -- left as it is; with none, the settings file may keep this folder's master.
    qCWarning( lcDatabase ) << "KeychainMasterSecret: the keychain item holds" << stored.size() << "bytes BeeBEEP cannot read as a master secret -- left as it is";
    return store_file_exists ? Outcome::Unreadable : Outcome::Unavailable;
  }
  case SecretStoreInterface::Result::AccessDenied:
    return Outcome::Denied;
  case SecretStoreInterface::Result::Unavailable:
    return Outcome::Unavailable;
  case SecretStoreInterface::Result::NotFound:
    break;
  }

  if( store_file_exists )
    return Outcome::Missing;

  QByteArray fresh( c_size, Qt::Uninitialized );
  QRandomGenerator::system()->fillRange( reinterpret_cast<quint32*>( fresh.data() ), c_size / static_cast<int>( sizeof( quint32 ) ) );
  // A refused creation (a locked keyring whose prompt nobody answered, a quit during that wait) is Denied: only a
  // keychain with no backend at all may send the master secret to the settings file.
  const SecretStoreInterface::Result written = keychain.write( key, fresh );
  if( written == SecretStoreInterface::Result::AccessDenied )
    return Outcome::Denied;
  if( written != SecretStoreInterface::Result::Ok )
    return Outcome::Unavailable;
  out_master = fresh;
  if( out_payload != nullptr )
  {
    *out_payload = MasterSecretPayload();
    out_payload->master = fresh;
  }
  return Outcome::Created;
}

SecretStoreInterface::Result KeychainMasterSecret::keep( SecretStoreInterface& keychain, const MasterSecretPayload& current,
                                                         const MasterSecretPayload& wanted )
{
  if( wanted.master.size() != c_size )
    return SecretStoreInterface::Result::Unavailable; // never a value that would lose the master
  const bool same = current.master == wanted.master && current.hasIdentity() == wanted.hasIdentity()
                    && ( !wanted.hasIdentity()
                         || ( current.identityUuid == wanted.identityUuid && current.e2ePrivateKey == wanted.e2ePrivateKey
                              && current.e2ePublicKey == wanted.e2ePublicKey ) );
  if( same )
    return SecretStoreInterface::Result::Ok; // an unchanged value is never sent: on macOS a write can be a prompt too
  return keychain.write( QLatin1String( c_key ), wanted.toByteArray() );
}
