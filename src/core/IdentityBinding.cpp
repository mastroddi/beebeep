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


#include "IdentityBinding.h"

#include "SigningIdentity.h"
#include "SigningLabels.h"

namespace IdentityBinding
{

QByteArray bindingBytes( const QUuid& uuid, const QByteArray& e2e_public_key, const QByteArray& signing_public_key )
{
  QByteArray bytes = uuid.toRfc4122();
  bytes.append( e2e_public_key );
  bytes.append( signing_public_key );
  return bytes;
}

bool sign( const SigningIdentity& signing_identity, const QUuid& uuid, const QByteArray& e2e_public_key, QByteArray& out_signature )
{
  if( !signing_identity.isValid() )
    return false;

  return signing_identity.sign( SigningLabels::c_binding, bindingBytes( uuid, e2e_public_key, signing_identity.publicKey() ), out_signature );
}

bool verify( const QUuid& uuid, const QByteArray& e2e_public_key, const QByteArray& signing_public_key, const QByteArray& signature )
{
  return SigningIdentity::verify( signing_public_key, SigningLabels::c_binding, bindingBytes( uuid, e2e_public_key, signing_public_key ), signature );
}

} // namespace IdentityBinding
