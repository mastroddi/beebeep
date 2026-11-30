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


#ifndef MM_E2ELINKSTATICKEY_H
#define MM_E2ELINKSTATICKEY_H

#include "LinkStaticKeyInterface.h"

class E2EIdentityKeyExchange;

/**
 * @class E2ELinkStaticKey
 * @brief The real LinkStaticKeyInterface: this installation's E2E identity key, as the link handshake uses it.
 *
 * **The same key as the E2E identity, on purpose**: what a handshake
 * proves is possession of the key a peer pins for this uuid, so a
 * second, link-only key would prove nothing a peer could check.
 *
 * Holds a reference, never a copy: the identity must outlive this adapter
 * (Core owns it for the process's life, ServiceHost owns the adapter).
 */
class E2ELinkStaticKey : public LinkStaticKeyInterface
{
public:
  /**
   * @param identity This installation's E2E identity, with both halves present. Not owned; must outlive this instance.
   */
  explicit E2ELinkStaticKey( const E2EIdentityKeyExchange& identity );

  E2ELinkStaticKey( const E2ELinkStaticKey& ) = delete;
  E2ELinkStaticKey& operator=( const E2ELinkStaticKey& ) = delete;
  E2ELinkStaticKey( E2ELinkStaticKey&& ) = delete;
  E2ELinkStaticKey& operator=( E2ELinkStaticKey&& ) = delete;

  [[nodiscard]] QByteArray publicKey() const override;
  [[nodiscard]] bool computeRawSecret( const QByteArray& peer_public_key, QByteArray& out_raw_secret ) const override;

private:
  const E2EIdentityKeyExchange& m_identity;
};

#endif // MM_E2ELINKSTATICKEY_H
