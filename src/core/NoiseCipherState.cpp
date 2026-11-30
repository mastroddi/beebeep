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


#include "NoiseCipherState.h"
#include "AesGcm.h"
#include "SecretBytes.h"

#include <QtEndian>

#include <limits>
#include <utility>

namespace
{

/** Noise reserves the counter's last value: it is never used. */
constexpr quint64 c_spentCounter = std::numeric_limits<quint64>::max();

[[nodiscard]] const quint8* bytesOf( const QByteArray& bytes ) noexcept
{
  return reinterpret_cast<const quint8*>( bytes.constData() );
}

void setOk( bool* ok, bool value ) noexcept
{
  if( ok != nullptr )
    *ok = value;
}

} // anonymous namespace

NoiseCipherState::~NoiseCipherState()
{
  SecretBytes::wipe( m_key );
}

NoiseCipherState::NoiseCipherState( NoiseCipherState&& other ) noexcept
 : m_key( std::exchange( other.m_key, QByteArray() ) ),
   m_counter( std::exchange( other.m_counter, 0 ) )
{
}

NoiseCipherState& NoiseCipherState::operator=( NoiseCipherState&& other ) noexcept
{
  if( this != &other )
  {
    SecretBytes::wipe( m_key );
    m_key = std::exchange( other.m_key, QByteArray() );
    m_counter = std::exchange( other.m_counter, 0 );
  }
  return *this;
}

void NoiseCipherState::initializeKey( const QByteArray& key )
{
  SecretBytes::wipe( m_key );
  m_key = key.size() == c_keySize ? key : QByteArray();
  m_counter = 0;
}

QByteArray NoiseCipherState::nonce() const
{
  QByteArray nonce( AesGcm::c_nonceSize, '\0' );
  qToBigEndian( m_counter, nonce.data() + 4 );
  return nonce;
}

QByteArray NoiseCipherState::encryptWithAd( const QByteArray& associated_data, const QByteArray& plaintext, bool* ok )
{
  if( !hasKey() )
  {
    setOk( ok, true );
    return plaintext;
  }
  if( m_counter == c_spentCounter )
  {
    setOk( ok, false );
    return {};
  }
  QByteArray out( plaintext.size() + AesGcm::c_tagSize, Qt::Uninitialized );
  quint8* out_bytes = reinterpret_cast<quint8*>( out.data() );
  const QByteArray iv = nonce();
  if( !AesGcm::encrypt( bytesOf( m_key ), bytesOf( iv ), bytesOf( associated_data ), static_cast<int>( associated_data.size() ),
                        bytesOf( plaintext ), plaintext.size(), out_bytes, out_bytes + plaintext.size() ) )
  {
    setOk( ok, false );
    return {};
  }
  ++m_counter;
  setOk( ok, true );
  return out;
}

QByteArray NoiseCipherState::decryptWithAd( const QByteArray& associated_data, const QByteArray& ciphertext, bool* ok )
{
  if( !hasKey() )
  {
    setOk( ok, true );
    return ciphertext;
  }
  if( m_counter == c_spentCounter || ciphertext.size() < AesGcm::c_tagSize )
  {
    setOk( ok, false );
    return {};
  }
  const qsizetype body = ciphertext.size() - AesGcm::c_tagSize;
  QByteArray plaintext( body, Qt::Uninitialized );
  const QByteArray iv = nonce();
  if( !AesGcm::decrypt( bytesOf( m_key ), bytesOf( iv ), bytesOf( associated_data ), static_cast<int>( associated_data.size() ),
                        bytesOf( ciphertext ), body, bytesOf( ciphertext ) + body, reinterpret_cast<quint8*>( plaintext.data() ) ) )
  {
    SecretBytes::wipe( plaintext );
    setOk( ok, false );
    return {};
  }
  ++m_counter;
  setOk( ok, true );
  return plaintext;
}
