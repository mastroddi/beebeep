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


#include "Argon2id.h"
#include "Log.h"

#include <argon2.h>

#include <openssl/crypto.h>

namespace Argon2id
{

namespace
{

/** derive()'s body; null callbacks are the library's own allocation. */
[[nodiscard]] bool deriveWith( Allocate allocate, Deallocate deallocate, QByteArrayView password, QByteArrayView salt, quint32 time_cost,
                               quint32 memory_kib, quint32 lanes, quint8* out_key, int length, QByteArrayView secret, QByteArrayView associated_data,
                               Failure* failure )
{
  if( failure != nullptr )
    *failure = Failure::Other;
  if( out_key == nullptr || length < static_cast<int>( ARGON2_MIN_OUTLEN ) )
  {
    qCWarning( lcCore ) << "Argon2id: invalid output buffer or length" << length;
    return false;
  }

  if( password.isEmpty() || salt.size() < static_cast<qsizetype>( ARGON2_MIN_SALT_LENGTH )
      || time_cost < 1 || time_cost > c_maxTimeCost || lanes < 1 || lanes > c_maxLanes
      || memory_kib < 8 * lanes || memory_kib > c_maxMemoryKib )
  {
    qCWarning( lcCore ) << "Argon2id: refused parameters -- t" << time_cost << "m" << memory_kib << "KiB p" << lanes << "salt" << salt.size() << "bytes";
    OPENSSL_cleanse( out_key, static_cast<std::size_t>( length ) );
    return false;
  }

  // argon2_context wants writable pointers; nothing it is given here is written.
  argon2_context context{};
  context.out = out_key;
  context.outlen = static_cast<uint32_t>( length );
  context.pwd = reinterpret_cast<uint8_t*>( const_cast<char*>( password.data() ) );
  context.pwdlen = static_cast<uint32_t>( password.size() );
  context.salt = reinterpret_cast<uint8_t*>( const_cast<char*>( salt.data() ) );
  context.saltlen = static_cast<uint32_t>( salt.size() );
  context.secret = secret.isEmpty() ? nullptr : reinterpret_cast<uint8_t*>( const_cast<char*>( secret.data() ) );
  context.secretlen = static_cast<uint32_t>( secret.size() );
  context.ad = associated_data.isEmpty() ? nullptr : reinterpret_cast<uint8_t*>( const_cast<char*>( associated_data.data() ) );
  context.adlen = static_cast<uint32_t>( associated_data.size() );
  context.t_cost = time_cost;
  context.m_cost = memory_kib;
  context.lanes = lanes;
  context.threads = 1;
  context.allocate_cbk = allocate;
  context.free_cbk = deallocate;
  context.version = ARGON2_VERSION_13;
  context.flags = ARGON2_DEFAULT_FLAGS;

  const int status = argon2_ctx( &context, Argon2_id );
  if( status != ARGON2_OK )
  {
    OPENSSL_cleanse( out_key, static_cast<std::size_t>( length ) );
    qCWarning( lcCore ) << "Argon2id: derivation failed --" << argon2_error_message( status );
    if( failure != nullptr && status == ARGON2_MEMORY_ALLOCATION_ERROR )
      *failure = Failure::OutOfMemory;
    return false;
  }

  if( failure != nullptr )
    *failure = Failure::None;
  return true;
}

} // anonymous namespace

bool derive( QByteArrayView password, QByteArrayView salt, quint32 time_cost, quint32 memory_kib, quint32 lanes,
             quint8* out_key, int length, QByteArrayView secret, QByteArrayView associated_data, Failure* failure )
{
  return deriveWith( nullptr, nullptr, password, salt, time_cost, memory_kib, lanes, out_key, length, secret, associated_data, failure );
}

bool deriveWithAllocator( Allocate allocate, Deallocate deallocate, QByteArrayView password, QByteArrayView salt, quint32 time_cost,
                          quint32 memory_kib, quint32 lanes, quint8* out_key, int length, Failure* failure )
{
  return deriveWith( allocate, deallocate, password, salt, time_cost, memory_kib, lanes, out_key, length, {}, {}, failure );
}

} // namespace Argon2id
