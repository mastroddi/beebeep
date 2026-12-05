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

#include "LinkConfirmationKey.h"
#include "HkdfSha256.h"
#include "SecretBytes.h"

#include <cstring>

bool LinkConfirmationKey::derive( const char* label, const QByteArray& initiator_to_responder, const QByteArray& responder_to_initiator,
                                  const QByteArray& handshake_hash, QByteArray& out )
{
  out.clear();
  QByteArray ikm = initiator_to_responder + responder_to_initiator;
  QByteArray info( label, static_cast<qsizetype>( std::strlen( label ) + 1 ) );
  info += handshake_hash;
  const bool derived = HkdfSha256::derive( ikm, info, static_cast<int>( c_keySize ), out );
  SecretBytes::wipe( ikm );
  if( !derived )
    out.clear();
  return derived;
}
