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

#include "RelayEnvelopePayload.h"
#include "WireFlags.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** 0 means "no profile version" -- an origin that never set its profile. */
constexpr qint64 c_noProfileVersionMarker = 0;

/** Where the hop count sits in every format: the format byte, then originUuid and finalRecipientUuid, 16 bytes each. */
constexpr qsizetype c_hopCountOffset = 1 + 16 + 16;

/** Where the wrapped bytes' quint32 length sits in every format: right after the hop count. */
constexpr qsizetype c_wrappedLengthOffset = c_hopCountOffset + 1;

/** QDataStream's length field of a QByteArray, and its value for a null one (no bytes follow). */
constexpr qsizetype c_lengthSize = 4;
constexpr quint32 c_nullByteArrayLength = 0xFFFFFFFF;

} // anonymous namespace

QByteArray RelayEnvelopePayload::associatedData() const
{
  RelayEnvelopePayload unsealed = *this;
  unsealed.m_wrappedMessageBytes = QByteArray(); // left out whole by associatedDataOf(): its content never matters
  return associatedDataOf( unsealed.toByteArray() );
}

QByteArray RelayEnvelopePayload::associatedDataOf( const QByteArray& envelope_bytes )
{
  // The format byte, the origin and the recipient never move; the hop
  // count follows them, then the wrapped bytes' own quint32 length.
  if( envelope_bytes.size() < c_wrappedLengthOffset + c_lengthSize )
    return QByteArray();

  quint32 wrapped_length = 0;
  for( qsizetype i = 0; i < c_lengthSize; ++i )
    wrapped_length = ( wrapped_length << 8 ) | static_cast<quint8>( envelope_bytes.at( c_wrappedLengthOffset + i ) );
  const qsizetype wrapped_bytes = wrapped_length == c_nullByteArrayLength ? 0 : static_cast<qsizetype>( wrapped_length );
  const qsizetype after_wrapped = c_wrappedLengthOffset + c_lengthSize + wrapped_bytes;
  // The sealed flag follows the wrapped bytes in every format.
  if( wrapped_bytes > envelope_bytes.size() || after_wrapped + 1 > envelope_bytes.size() )
    return QByteArray();

  QByteArray aad = envelope_bytes.left( c_wrappedLengthOffset );
  aad[ c_hopCountOffset ] = '\0';         // every relay lowers it
  aad += envelope_bytes.mid( after_wrapped ); // every field after the sealed bytes, those of a later version included
  // The sealed flag, now right after the hop count: bit 0 is set once the
  // seal is made, so it alone is left out. **Deliberately not the whole
  // byte**: its seven other bits are a later build's to define, and only
  // authenticated a hop cannot flip them. Every writer of today writes 0 or
  // 1, so the associated data is byte for byte what it was.
  aad[ c_wrappedLengthOffset ] = static_cast<char>( static_cast<quint8>( aad.at( c_wrappedLengthOffset ) ) & 0xFE );
  return aad;
}

QByteArray RelayEnvelopePayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion
         << m_originUuid
         << m_finalRecipientUuid
         << m_hopCount
         << m_wrappedMessageBytes
         << m_isE2eEncrypted
         << m_envelopeId
         << ( m_originProfileVersion.isValid() ? m_originProfileVersion.toMSecsSinceEpoch() : c_noProfileVersionMarker )
         << m_replayCounter;

  return bytes;
}

RelayEnvelopePayload RelayEnvelopePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return RelayEnvelopePayload();

  RelayEnvelopePayload payload;
  QUuid origin_uuid;
  QUuid final_recipient_uuid;
  quint8 hop_count = 0;
  QByteArray wrapped_message_bytes;
  bool is_e2e_encrypted = false;
  QUuid envelope_id;

  stream >> origin_uuid
         >> final_recipient_uuid
         >> hop_count
         >> wrapped_message_bytes;
  is_e2e_encrypted = WireFlags::readFirstBit( stream ); // the byte's other bits are a later build's
  stream >> envelope_id;

  qint64 origin_profile_version_msecs = c_noProfileVersionMarker;
  quint64 replay_counter = 0;
  stream >> origin_profile_version_msecs
         >> replay_counter;

  if( stream.status() != QDataStream::Ok || envelope_id.isNull() )
    return RelayEnvelopePayload();

  payload.setOriginUuid( origin_uuid );
  payload.setFinalRecipientUuid( final_recipient_uuid );
  payload.setHopCount( hop_count );
  payload.setWrappedMessageBytes( wrapped_message_bytes );
  payload.setE2eEncrypted( is_e2e_encrypted );
  payload.setEnvelopeId( envelope_id );
  payload.setReplayCounter( replay_counter );
  if( origin_profile_version_msecs != c_noProfileVersionMarker )
    payload.setOriginProfileVersion( QDateTime::fromMSecsSinceEpoch( origin_profile_version_msecs ) );

  if( ok != nullptr )
    *ok = true;

  return payload;
}

QByteArray RelayEnvelopePayload::withHopCount( const QByteArray& envelope_bytes, quint8 hop_count )
{
  if( envelope_bytes.size() <= c_hopCountOffset )
    return QByteArray();

  QByteArray bytes = envelope_bytes;
  bytes[ c_hopCountOffset ] = static_cast<char>( hop_count );
  return bytes;
}
