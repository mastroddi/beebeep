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

#include "Message.h"

#include <QTimeZone>

namespace
{
/**
 * The frame version this build writes. It stays 100: the frame grows in its header, which says its own size.
 *
 * **Deliberately 100, not 4**: the first version under the "fields only
 * grow" rule, so every frame ever released is >= 100 and anything below
 * is a development frame from before it (1-3, never released); 100 also
 * stays clear of the legacy generation's protocol numbers (5.9.1 = 96)
 * for anyone reading logs.
 */
constexpr quint8 c_networkFormatVersion = 100;

/** The oldest frame version this reader accepts: a newer frame only grows its header and is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 100;

/** Version, type and header size: the bytes every frame starts with. */
constexpr qsizetype c_fixedHeaderSize = 3;

/** The size of header field 1, the transmission time: a qint64 of msecs since the epoch. */
constexpr quint8 c_transmissionTimeFieldSize = 8;

/** A transmission time of 0 on the wire: none, as the payloads' own marker. */
constexpr qint64 c_noTransmissionTime = 0;

/** Reads the big-endian qint64 at bytes[ offset ], which the caller has bounded. */
[[nodiscard]] qint64 readInt64( const QByteArray& bytes, qsizetype offset ) noexcept
{
  quint64 value = 0;
  for( qsizetype i = 0; i < 8; ++i )
    value = ( value << 8 ) | static_cast<quint8>( bytes.at( offset + i ) );
  return static_cast<qint64>( value );
}

/** Appends value to bytes, big-endian. */
void appendInt64( QByteArray& bytes, qint64 value )
{
  const quint64 bits = static_cast<quint64>( value );
  for( int shift = 56; shift >= 0; shift -= 8 )
    bytes.append( static_cast<char>( ( bits >> shift ) & 0xFF ) );
}
}

Message::Message( Message::Type type, QByteArray data )
  : m_data( std::move( data ) )
  , m_type( type )
  , m_transmissionTime( QDateTime::currentDateTimeUtc() )
{
}

quint8 Message::networkFormatVersion() noexcept
{
  return c_networkFormatVersion;
}

quint8 Message::oldestReadableVersion() noexcept
{
  return c_oldestReadableVersion;
}

QByteArray Message::toByteArray() const
{
  // Not QDataStream: three bytes and an optional stamp, by position, are
  // the whole header, and the data runs to the frame's end with no size.
  const bool stamped = carriesTransmissionTime( m_type );
  QByteArray bytes;
  bytes.reserve( c_fixedHeaderSize + ( stamped ? c_transmissionTimeFieldSize : 0 ) + m_data.size() );
  bytes.append( static_cast<char>( c_networkFormatVersion ) );
  bytes.append( static_cast<char>( static_cast<quint8>( m_type ) ) );
  bytes.append( static_cast<char>( stamped ? c_transmissionTimeFieldSize : 0 ) );
  if( stamped )
    appendInt64( bytes, m_transmissionTime.isValid() ? m_transmissionTime.toMSecsSinceEpoch() : c_noTransmissionTime );
  bytes.append( m_data );
  return bytes;
}

Message Message::fromByteArray( const QByteArray& bytes, bool* ok, Message::DecodeError* out_error, qint32* out_raw_type_value )
{
  if( ok != nullptr )
    *ok = false;
  if( out_error != nullptr )
    *out_error = Message::DecodeError::None;

  const auto fail = [ out_error ]( Message::DecodeError error )
  {
    if( out_error != nullptr )
      *out_error = error;
    return Message();
  };

  if( bytes.isEmpty() )
    return fail( Message::DecodeError::FormatError );

  // The version first, so a development frame from before the floor is
  // named as such even when it is shorter than today's fixed header.
  const quint8 version = static_cast<quint8>( bytes.at( 0 ) );
  if( version < c_oldestReadableVersion )
    return fail( Message::DecodeError::VersionBelowFloor );

  if( bytes.size() < c_fixedHeaderSize )
    return fail( Message::DecodeError::FormatError );

  const quint8 type_value = static_cast<quint8>( bytes.at( 1 ) );
  const quint8 header_size = static_cast<quint8>( bytes.at( 2 ) );
  // Untrusted: it bounds a read and sizes nothing.
  if( c_fixedHeaderSize + header_size > bytes.size() )
    return fail( Message::DecodeError::FormatError );

  // Reject a type value outside the range of real, named types rather than
  // silently accepting a Message::Type that doesn't correspond to anything.
  // Deliberately its own DecodeError, distinct from FormatError: the frame
  // itself is well-formed, only the type is unknown here (a newer peer's,
  // or the reserved value) -- see DecodeError::TypeOutOfRange.
  if( type_value >= static_cast<quint8>( Message::Type::NumMessageTypes ) )
  {
    if( out_raw_type_value != nullptr )
      *out_raw_type_value = type_value;
    return fail( Message::DecodeError::TypeOutOfRange );
  }

  Message m;
  m.m_type = static_cast<Message::Type>( type_value );
  // Every header field a newer build appends is read here, gated by the
  // header size; the bytes of a field this build has never heard of are
  // skipped by that same size, and the frame still decodes. An absent or
  // zero stamp leaves the default-constructed time invalid, never "now".
  if( header_size >= c_transmissionTimeFieldSize )
  {
    const qint64 msecs = readInt64( bytes, c_fixedHeaderSize );
    if( msecs != c_noTransmissionTime )
      m.m_transmissionTime = QDateTime::fromMSecsSinceEpoch( msecs, QTimeZone::UTC );
  }
  m.m_data = bytes.sliced( c_fixedHeaderSize + header_size );

  if( ok != nullptr )
    *ok = true;

  return m;
}

Message::Type Message::peekType( const QByteArray& bytes ) noexcept
{
  if( bytes.size() < c_fixedHeaderSize || static_cast<quint8>( bytes.at( 0 ) ) < c_oldestReadableVersion )
    return Message::Type::Undefined;

  const quint8 type_value = static_cast<quint8>( bytes.at( 1 ) );
  if( type_value >= static_cast<quint8>( Message::Type::NumMessageTypes ) )
    return Message::Type::Undefined;

  return static_cast<Message::Type>( type_value );
}

bool Message::carriesTransmissionTime( Message::Type message_type ) noexcept
{
  // A switch with no default, as typeName(): the compiler points here the
  // day a type is appended. The three types whose receiver reads the time
  // the frame left, to place a chat message or its change on its own
  // clock (SmartChatMessagePlacement); every other frame saves the eight
  // bytes. **Deliberately not ChatPollClose**: its receiver takes the
  // closing's own stamp from the payload and never reads the frame's.
  switch( message_type )
  {
  case Message::Type::ChatMessage:
  case Message::Type::ChatMessageEdit:
  case Message::Type::ChatMessageDelete:
    return true;
  case Message::Type::Undefined:
  case Message::Type::SelfTest:
  case Message::Type::Hello:
  case Message::Type::Bye:
  case Message::Type::Ping:
  case Message::Type::Pong:
  case Message::Type::Identity:
  case Message::Type::UserPreferences:
  case Message::Type::UserProfileRequest:
  case Message::Type::UserProfile:
  case Message::Type::UserAvatarRequest:
  case Message::Type::UserAvatar:
  case Message::Type::Group:
  case Message::Type::ChatMessageReceipt:
  case Message::Type::ChatMessageRead:
  case Message::Type::ChatMessageReadRequest:
  case Message::Type::UserIdentityRequest:
  case Message::Type::UserIdentity:
  case Message::Type::Relay:
  case Message::Type::PeerListGossip:
  case Message::Type::FileTransferRequest:
  case Message::Type::FileChunk:
  case Message::Type::FileChunkAck:
  case Message::Type::FileTransferControl:
  case Message::Type::TypingIndicator:
  case Message::Type::RelayRefusal:
  case Message::Type::ChatMessageReaction:
  case Message::Type::LinkRetire:
  case Message::Type::LinkRetireAck:
  case Message::Type::PeerListDigest:
  case Message::Type::PeerListRequest:
  case Message::Type::PeerCheck:
  case Message::Type::UnknownTypeNotice:
  case Message::Type::PluginData:
  case Message::Type::LiveChannelFrame:
  case Message::Type::ChatMessageChangeAck:
  case Message::Type::ConnectionTestRequest:
  case Message::Type::ConnectionTestReply:
  case Message::Type::IdentityCardRequest:
  case Message::Type::IdentityCards:
  case Message::Type::ChatPollVote:
  case Message::Type::ChatPollClose:
  case Message::Type::LanEndpoints:
  case Message::Type::GroupDigest:
  case Message::Type::GroupRequest:
  case Message::Type::PreferencesExchange:
  case Message::Type::GroupNotMember:
  case Message::Type::PresenceStatus:
  case Message::Type::AnnounceBinding:
  case Message::Type::SightDeclaration:
  case Message::Type::NumMessageTypes:
    return false;
  }
  return false;
}

bool Message::expectsAnAnswer( Message::Type message_type ) noexcept
{
  // A switch and not a set, for the same reason typeName() is one: the
  // compiler says nothing about a value missing from a container, and
  // this decides how quickly a peer is called dead.
  switch( message_type )
  {
  case Message::Type::ChatMessage:
  case Message::Type::FileTransferRequest:
    return true;
  default:
    return false;
  }
}

QString Message::typeName( Message::Type message_type )
{
  switch( message_type )
  {
  case Message::Type::Undefined: return QStringLiteral( "Undefined" );
  case Message::Type::SelfTest: return QStringLiteral( "SelfTest" );
  case Message::Type::Hello: return QStringLiteral( "Hello" );
  case Message::Type::Bye: return QStringLiteral( "Bye" );
  case Message::Type::Ping: return QStringLiteral( "Ping" );
  case Message::Type::Pong: return QStringLiteral( "Pong" );
  case Message::Type::Identity: return QStringLiteral( "Identity" );
  case Message::Type::UserPreferences: return QStringLiteral( "UserPreferences" );
  case Message::Type::UserProfileRequest: return QStringLiteral( "UserProfileRequest" );
  case Message::Type::UserProfile: return QStringLiteral( "UserProfile" );
  case Message::Type::UserAvatarRequest: return QStringLiteral( "UserAvatarRequest" );
  case Message::Type::UserAvatar: return QStringLiteral( "UserAvatar" );
  case Message::Type::Group: return QStringLiteral( "Group" );
  case Message::Type::ChatMessage: return QStringLiteral( "ChatMessage" );
  case Message::Type::ChatMessageReceipt: return QStringLiteral( "ChatMessageReceipt" );
  case Message::Type::ChatMessageRead: return QStringLiteral( "ChatMessageRead" );
  case Message::Type::ChatMessageReadRequest: return QStringLiteral( "ChatMessageReadRequest" );
  case Message::Type::UserIdentityRequest: return QStringLiteral( "UserIdentityRequest" );
  case Message::Type::UserIdentity: return QStringLiteral( "UserIdentity" );
  case Message::Type::Relay: return QStringLiteral( "Relay" );
  case Message::Type::PeerListGossip: return QStringLiteral( "PeerListGossip" );
  case Message::Type::FileTransferRequest: return QStringLiteral( "FileTransferRequest" );
  case Message::Type::FileChunk: return QStringLiteral( "FileChunk" );
  case Message::Type::FileChunkAck: return QStringLiteral( "FileChunkAck" );
  case Message::Type::FileTransferControl: return QStringLiteral( "FileTransferControl" );
  case Message::Type::TypingIndicator: return QStringLiteral( "TypingIndicator" );
  case Message::Type::RelayRefusal: return QStringLiteral( "RelayRefusal" );
  case Message::Type::ChatMessageReaction: return QStringLiteral( "ChatMessageReaction" );
  case Message::Type::ChatMessageEdit: return QStringLiteral( "ChatMessageEdit" );
  case Message::Type::ChatMessageDelete: return QStringLiteral( "ChatMessageDelete" );
  case Message::Type::ChatMessageChangeAck: return QStringLiteral( "ChatMessageChangeAck" );
  case Message::Type::ConnectionTestRequest: return QStringLiteral( "ConnectionTestRequest" );
  case Message::Type::ConnectionTestReply: return QStringLiteral( "ConnectionTestReply" );
  case Message::Type::IdentityCardRequest: return QStringLiteral( "IdentityCardRequest" );
  case Message::Type::IdentityCards: return QStringLiteral( "IdentityCards" );
  case Message::Type::ChatPollVote: return QStringLiteral( "ChatPollVote" );
  case Message::Type::ChatPollClose: return QStringLiteral( "ChatPollClose" );
  case Message::Type::LanEndpoints: return QStringLiteral( "LanEndpoints" );
  case Message::Type::GroupDigest: return QStringLiteral( "GroupDigest" );
  case Message::Type::GroupRequest: return QStringLiteral( "GroupRequest" );
  case Message::Type::PreferencesExchange: return QStringLiteral( "PreferencesExchange" );
  case Message::Type::GroupNotMember: return QStringLiteral( "GroupNotMember" );
  case Message::Type::PresenceStatus: return QStringLiteral( "PresenceStatus" );
  case Message::Type::AnnounceBinding: return QStringLiteral( "AnnounceBinding" );
  case Message::Type::SightDeclaration: return QStringLiteral( "SightDeclaration" );
  case Message::Type::LinkRetire: return QStringLiteral( "LinkRetire" );
  case Message::Type::LinkRetireAck: return QStringLiteral( "LinkRetireAck" );
  case Message::Type::PeerListDigest: return QStringLiteral( "PeerListDigest" );
  case Message::Type::PeerListRequest: return QStringLiteral( "PeerListRequest" );
  case Message::Type::PeerCheck: return QStringLiteral( "PeerCheck" );
  case Message::Type::UnknownTypeNotice: return QStringLiteral( "UnknownTypeNotice" );
  case Message::Type::PluginData: return QStringLiteral( "PluginData" );
  case Message::Type::LiveChannelFrame: return QStringLiteral( "LiveChannelFrame" );
  case Message::Type::NumMessageTypes: break; // Not a real type: falls through to Unknown, like any out-of-range value.
  }
  return QStringLiteral( "Unknown" );
}
