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

#include "DatabaseCipher.h"

#include <QRandomGenerator>

namespace
{
/** Fixed plaintext a canary decrypts to when the password is right -- never secret, and never changed: existing databases store a canary made from exactly these bytes. */
const QByteArray c_canaryPlaintext = QByteArrayLiteral( "BeeBEEP-DB-Canary-v1" );

/** Where the canary is stored: a canary copied into another place opens nothing. */
DatabaseSealContext canaryContext()
{
  return DatabaseSealContext( QLatin1StringView( "db_meta" ), QLatin1StringView( "encryption_canary" ) );
}
}

QByteArray DatabaseCipher::generateSalt()
{
  QByteArray salt( SecurityManager::c_saltSize, Qt::Uninitialized );
  QRandomGenerator::system()->fillRange(
    reinterpret_cast<quint32*>( salt.data() ),
    SecurityManager::c_saltSize / static_cast<int>( sizeof( quint32 ) ) );
  return salt;
}

bool DatabaseCipher::isValidSalt( const QByteArray& salt ) noexcept
{
  return salt.size() == SecurityManager::c_saltSize;
}

void DatabaseCipher::setKey( const QByteArray& password, const QByteArray& salt )
{
  m_password = password;
  m_salt = salt;
}

void DatabaseCipher::clearKey() noexcept
{
  m_password.clear();
  m_salt.clear();
}

bool DatabaseCipher::hasKey() const noexcept
{
  return !m_password.isEmpty() && isValidSalt( m_salt );
}

QByteArray DatabaseCipher::encrypt( const QByteArray& plaintext, const DatabaseSealContext& context ) const
{
  if( !hasKey() )
    return QByteArray();

  return m_securityManager.encryptForDatabase( plaintext, m_password, m_salt, DatabaseSealContext::c_format, context.bytes() );
}

QByteArray DatabaseCipher::decrypt( const QByteArray& encrypted, const DatabaseSealContext& context ) const
{
  if( !hasKey() )
    return QByteArray();

  // The format the writer built its context in, read from the blob: this build knows one.
  if( SecurityManager::databaseContextFormatOf( encrypted ) != std::optional<quint8>( DatabaseSealContext::c_format ) )
    return QByteArray();

  return m_securityManager.decryptForDatabase( encrypted, m_password, context.bytes() );
}

QByteArray DatabaseCipher::makeCanary() const
{
  return encrypt( c_canaryPlaintext, canaryContext() );
}

bool DatabaseCipher::opensCanary( const QByteArray& canary_blob ) const
{
  return decrypt( canary_blob, canaryContext() ) == c_canaryPlaintext;
}
