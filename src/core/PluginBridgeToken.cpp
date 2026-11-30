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


#include "PluginBridgeToken.h"
#include "LiveChannelSendKey.h"

#include <QCryptographicHash>

#include <openssl/crypto.h>

#include <array>

PluginBridgeToken::ByteSource PluginBridgeToken::systemSource()
{
  return LiveChannelSendKey::systemKeySource();
}

QByteArray PluginBridgeToken::mint( const ByteSource& source )
{
  std::array<quint8, c_tokenBytes> raw{};
  source( raw.data(), c_tokenBytes );
  QByteArray token = QByteArray::fromRawData( reinterpret_cast<const char*>( raw.data() ), c_tokenBytes ).toHex();
  OPENSSL_cleanse( raw.data(), raw.size() );
  return token;
}

QByteArray PluginBridgeToken::digest( const QByteArray& token_text )
{
  return QCryptographicHash::hash( token_text, QCryptographicHash::Sha256 );
}

bool PluginBridgeToken::matches( const QByteArray& presented, const QByteArray& expected_digest )
{
  const QByteArray presented_digest = digest( presented );
  if( expected_digest.size() != presented_digest.size() )
    return false;
  return CRYPTO_memcmp( presented_digest.constData(), expected_digest.constData(), static_cast<std::size_t>( presented_digest.size() ) ) == 0;
}

void PluginBridgeToken::wipe( QByteArray& token )
{
  if( !token.isEmpty() )
    OPENSSL_cleanse( token.data(), static_cast<std::size_t>( token.size() ) );
  token.clear();
}
