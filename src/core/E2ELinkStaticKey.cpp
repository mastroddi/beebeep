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


#include "E2ELinkStaticKey.h"
#include "E2EIdentityKeyExchange.h"

E2ELinkStaticKey::E2ELinkStaticKey( const E2EIdentityKeyExchange& identity )
 : m_identity( identity )
{
}

QByteArray E2ELinkStaticKey::publicKey() const
{
  return m_identity.publicKey();
}

bool E2ELinkStaticKey::computeRawSecret( const QByteArray& peer_public_key, QByteArray& out_raw_secret ) const
{
  return m_identity.computeRawSecretWith( peer_public_key, out_raw_secret );
}
