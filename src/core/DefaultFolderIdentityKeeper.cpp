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

#include "DefaultFolderIdentityKeeper.h"
#include "KeychainMasterSecret.h"
#include "Log.h"

DefaultFolderIdentityKeeper::DefaultFolderIdentityKeeper( SecretStoreInterface& keychain, const MasterSecretPayload& entry )
  : m_keychain( keychain )
  , m_entry( entry )
{
}

bool DefaultFolderIdentityKeeper::keep( const QUuid& uuid, const QByteArray& e2e_private_key, const QByteArray& e2e_public_key )
{
  MasterSecretPayload wanted = m_entry;
  wanted.identityUuid = uuid;
  wanted.e2ePrivateKey = e2e_private_key;
  wanted.e2ePublicKey = e2e_public_key;
  if( !wanted.hasIdentity() )
    return false;
  if( KeychainMasterSecret::keep( m_keychain, m_entry, wanted ) != SecretStoreInterface::Result::Ok )
  {
    qCWarning( lcDatabase ) << "DefaultFolderIdentityKeeper: the OS keyring did not keep this identity -- a later start tries again";
    return false;
  }
  m_entry = wanted;
  return true;
}
