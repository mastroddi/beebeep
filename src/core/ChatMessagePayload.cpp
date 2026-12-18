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
#include "ChatMessagePayload.h"
#include "Ed25519Utils.h"
#include "IdentityCardsPayload.h"
#include "Log.h"
#include "RemoteFileName.h"
#include "WireString.h"
#include "HttpsAddress.h"
#include "TextRules.h"
#include "PngImage.h"
#include "WireFlags.h"
#include "WireText.h"

#include <QDataStream>
#include <QIODevice>
#include <QTimeZone>

#include <algorithm>
#include <type_traits>

namespace
{
/**
 * Network format revision. **Not bumped for a new field**: a new field is a
 * new WireFlag bit, with or without a block, so the version moves only for a
 * change of the head itself -- which "fields only grow" forbids.
 */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts; a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/**
 * The first format of every block this payload defines itself (the poll's, the missed attempt's and the text format's are their
 * classes'): each block's leading byte, bumped for that block alone when it grows, and handed to its reader (readBlock()).
 */
constexpr quint8 c_blockFormatVersion = 1;


/** The plugin invitation's flags: this invitation continues a session already running, under the same session id. */
constexpr quint8 c_invitationContinuesSession = 0x01;

/** The reply block's own flag: its excerpt is UTF-16BE (clear: UTF-8). */
constexpr quint8 c_replyExcerptUtf16 = 0x01;

/** The plugin invitation's category byte when the sender does not tell it: a fixed value far past any category, which only grow. */
constexpr quint8 c_categoryNotTold = 0xFF;

constexpr qint64 c_noTimestampMarker = 0;

/** newerWire()'s own format byte. */
constexpr quint8 c_newerWireFormat = 1;

/** An attachment's content hash: a SHA-256. */
constexpr qsizetype c_contentHashBytes = 32;
/** The bit kept for a second flag word: never a block. */
constexpr quint8 c_secondFlagWordBit = 31;

/** The lowest bit that carries a block: the ones below it are the head's. */
constexpr quint8 c_firstBlockBit = static_cast<quint8>( ChatMessagePayload::WireFlag::Attachment );

constexpr quint32 flagOf( ChatMessagePayload::WireFlag flag ) noexcept
{
  return quint32( 1 ) << static_cast<quint8>( flag );
}

void prepare( QDataStream& stream )
{
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
}

qint64 msecsOrNone( const QDateTime& date_time )
{
  return date_time.isValid() ? date_time.toMSecsSinceEpoch() : c_noTimestampMarker;
}

/** A block's bytes: its format byte (c_blockFormatVersion unless the block grew), then what write() streams. */
template<typename Writer>
QByteArray makeBlock( Writer&& write, quint8 version = c_blockFormatVersion )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  prepare( stream );
  stream << version;
  write( stream );
  return bytes;
}

/**
 * Reads a block of this payload's own: its format byte, then read( stream ),
 * or read( stream, version ) for a reader that takes it -- a block that grew
 * reads each appended field only `if( version >= N )`, so an older block
 * leaves it at its default. False when the block does not read (cut short
 * inside, a format below the first) -- the caller drops the block and keeps
 * the message. A later format's trailing bytes inside the block are ignored.
 * **Deliberately handed to every reader that asks**: every block shares the
 * first format byte, and a reader blind to its block's version could only
 * read a new field unguarded -- and fail on every older block.
 */
template<typename Reader>
bool readBlock( const QByteArray& bytes, Reader&& read )
{
  QDataStream stream( bytes );
  prepare( stream );
  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_blockFormatVersion )
    return false;
  if constexpr( std::is_invocable_v<Reader, QDataStream&, quint8> )
    read( stream, version );
  else
    read( stream );
  return stream.status() == QDataStream::Ok;
}

QByteArray attachmentBlock( const ChatMessageAttachment& attachment )
{
  return makeBlock( [ &attachment ]( QDataStream& stream )
  {
    WireString::writeName( stream, attachment.fileName );
    stream << static_cast<qint64>( attachment.fileSize ) << attachment.contentHash;
    WireString::writeId( stream, attachment.mimeType );
    stream << attachment.isVoiceMessage << attachment.durationMs << attachment.waveform << attachment.reducedForBluetooth;
  } );
}

bool readAttachmentBlock( const QByteArray& bytes, ChatMessageAttachment* attachment )
{
  ChatMessageAttachment read;
  qint64 file_size = 0;
  if( !readBlock( bytes, [ &read, &file_size ]( QDataStream& stream )
  {
    read.fileName = WireString::readName( stream );
    stream >> file_size >> read.contentHash;
    read.mimeType = WireString::readId( stream );
    read.isVoiceMessage = WireFlags::readFirstBit( stream );
    stream >> read.durationMs >> read.waveform;
    read.reducedForBluetooth = WireFlags::readFirstBit( stream );
  } ) )
    return false;
  read.fileSize = static_cast<FileSizeType>( file_size );
  // A waveform is cosmetic: an oversized one from a misbehaving peer costs
  // this message its drawing, never the message itself.
  if( read.waveform.size() > ChatMessageAttachment::c_maxVoiceWaveformBars || !read.isVoiceMessage )
    read.waveform.clear();
  if( !read.contentHash.isEmpty() && read.contentHash.size() != c_contentHashBytes )
    read.contentHash.clear(); // no file ever matches it: dropped, never stored as it came
  *attachment = read;
  return true;
}

void writeMentions( QDataStream& stream, const QList<ChatMention>& mentions )
{
  const qsizetype mention_count = std::min<qsizetype>( mentions.size(), ChatMention::c_maxMentions );
  stream << static_cast<quint16>( mention_count );
  for( qsizetype i = 0; i < mention_count; ++i )
    stream << mentions.at( i ).userUuid << mentions.at( i ).start << mentions.at( i ).length;
}

/**
 * Every entry is read, so a list cut short fails; past the cap, or out of
 * the text, an entry is dropped and the message stands -- a mention is a
 * highlight and a notification, never a reason to lose what was written.
 */
void readMentions( QDataStream& stream, const QString& text, QList<ChatMention>* mentions )
{
  quint16 mention_count = 0;
  stream >> mention_count;
  for( quint16 i = 0; i < mention_count && stream.status() == QDataStream::Ok; ++i )
  {
    ChatMention mention;
    stream >> mention.userUuid >> mention.start >> mention.length;
    if( stream.status() == QDataStream::Ok && mentions->size() < ChatMention::c_maxMentions && mention.fitsText( text ) )
      mentions->append( mention );
  }
}

QByteArray stampBlock( const QDateTime& stamp )
{
  return makeBlock( [ &stamp ]( QDataStream& stream ) { stream << msecsOrNone( stamp ); } );
}

bool readStampBlock( const QByteArray& bytes, QDateTime* stamp )
{
  qint64 msecs = c_noTimestampMarker;
  if( !readBlock( bytes, [ &msecs ]( QDataStream& stream ) { stream >> msecs; } ) || msecs == c_noTimestampMarker )
    return false;
  *stamp = QDateTime::fromMSecsSinceEpoch( msecs, QTimeZone::UTC );
  return true;
}

} // anonymous namespace

ChatMessagePayload::ChatMessagePayload( const QUuid& message_uuid, const QString& text, const QUuid& group_uuid, const QDateTime& timestamp, bool is_auto_response, const ChatMessageAttachment& attachment )
  : m_messageUuid( message_uuid )
  , m_groupUuid( group_uuid )
  , m_text( text )
  , m_timestamp( timestamp )
  , m_isAutoResponse( is_auto_response )
  , m_attachment( attachment )
{
}

QByteArray ChatMessagePayload::toByteArray() const
{
  bool text_is_utf16 = false;
  const QByteArray text_bytes = WireText::encode( m_text, &text_is_utf16 );

  // Each block in WireFlag order: the reader walks the bits upwards.
  QList<QByteArray> blocks;
  quint32 flags = 0;
  const auto add_block = [ &blocks, &flags ]( WireFlag flag, const QByteArray& block )
  {
    flags |= flagOf( flag );
    blocks.append( block );
  };

  if( !m_groupUuid.isNull() )
    flags |= flagOf( WireFlag::GroupUuid );
  if( text_is_utf16 )
    flags |= flagOf( WireFlag::TextUtf16 );
  if( m_isAutoResponse )
    flags |= flagOf( WireFlag::AutoResponse );

  if( !m_attachment.fileName.isEmpty() )
    add_block( WireFlag::Attachment, attachmentBlock( m_attachment ) );

  if( isReply() )
  {
    add_block( WireFlag::Reply, makeBlock( [ this ]( QDataStream& stream )
    {
      bool excerpt_is_utf16 = false;
      const QByteArray excerpt = WireText::encode( m_replyToTextExcerpt, &excerpt_is_utf16 );
      stream << ( excerpt_is_utf16 ? c_replyExcerptUtf16 : quint8( 0 ) ) << m_replyToMessageUuid << m_replyToSenderUuid << excerpt;
      WireString::writeName( stream, m_replyToAttachment.fileName );
      stream << m_replyToAttachment.isVoiceMessage << m_replyToAttachment.durationMs;
    } ) );
  }

  if( isForwarded() )
  {
    add_block( WireFlag::Forward, makeBlock( [ this ]( QDataStream& stream )
    {
      stream << m_forwardedFromSenderUuid;
      WireString::writeName( stream, m_forwardedFromSenderName );
    } ) );
  }

  if( !m_mentions.isEmpty() )
    add_block( WireFlag::Mentions, makeBlock( [ this ]( QDataStream& stream ) { writeMentions( stream, m_mentions ); } ) );

  if( m_editedAt.isValid() )
    add_block( WireFlag::EditedAt, stampBlock( m_editedAt ) );
  if( m_deletedAt.isValid() )
    add_block( WireFlag::DeletedAt, stampBlock( m_deletedAt ) );

  if( m_invitation.isValid() )
  {
    add_block( WireFlag::GroupInvitation, makeBlock( [ this ]( QDataStream& stream )
    {
      stream << m_invitation.groupUuid;
      WireString::writeName( stream, m_invitation.groupName );
      WireString::writeId( stream, m_invitation.groupColor );
      stream << m_invitation.avatarPng << m_invitation.memberCount << m_invitation.invitationId << msecsOrNone( m_invitation.expiresAt );
    } ) );
  }

  if( m_invitationAnswer.isValid() )
  {
    add_block( WireFlag::GroupInvitationAnswer, makeBlock( [ this ]( QDataStream& stream )
    {
      stream << m_invitationAnswer.groupUuid << m_invitationAnswer.invitationId << static_cast<quint8>( m_invitationAnswer.answer )
             << msecsOrNone( m_invitationAnswer.answeredAt ) << m_invitationAnswer.identityCard << m_invitationAnswer.signature;
    } ) );
  }

  if( m_pluginInvitation.isValid() )
  {
    add_block( WireFlag::PluginInvitation, makeBlock( [ this ]( QDataStream& stream )
    {
      // "Not told" is a fixed byte, never the sentinel: the sentinel moves when a category is appended.
      const quint8 category_byte = m_pluginInvitation.category.has_value() ? static_cast<quint8>( *m_pluginInvitation.category ) : c_categoryNotTold;
      stream << m_pluginInvitation.sessionId;
      WireString::writeId( stream, m_pluginInvitation.pluginId );
      stream << m_pluginInvitation.pluginVersion;
      WireString::writeName( stream, m_pluginInvitation.pluginName );
      WireString::writeId( stream, m_pluginInvitation.modeId );
      WireString::writeName( stream, m_pluginInvitation.modeName );
      WireString::writeName( stream, m_pluginInvitation.storeUrl );
      stream << m_pluginInvitation.seats << msecsOrNone( m_pluginInvitation.expiresAt ) << category_byte
             << quint8( m_pluginInvitation.continuesSession ? c_invitationContinuesSession : 0 );
    } ) );
  }

  if( m_pluginInvitationAnswer.isValid() )
  {
    add_block( WireFlag::PluginInvitationAnswer, makeBlock( [ this ]( QDataStream& stream )
    {
      stream << m_pluginInvitationAnswer.sessionId << static_cast<quint8>( m_pluginInvitationAnswer.answer ) << msecsOrNone( m_pluginInvitationAnswer.answeredAt );
    } ) );
  }

  // The next three are their own classes' bytes, each with its own format byte. writtenHere is never on the wire: such a row is never sent.
  if( m_pluginMissedAttempt.isValid() && !m_pluginMissedAttempt.writtenHere )
    add_block( WireFlag::PluginMissedAttempt, m_pluginMissedAttempt.toByteArray() );
  if( m_poll.isValid() )
    add_block( WireFlag::Poll, m_poll.toByteArray() );
  const QByteArray text_format_bytes = m_textFormat.toByteArray(); // empty for prose, the ordinary message
  if( !text_format_bytes.isEmpty() )
    add_block( WireFlag::TextFormat, text_format_bytes );

  qsizetype blocks_size = 0;
  for( const QByteArray& block : std::as_const( blocks ) )
    blocks_size += 4 + block.size();

  QByteArray bytes;
  bytes.reserve( 1 + 4 + 16 + 16 + 4 + text_bytes.size() + 8 + blocks_size );
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  prepare( stream );

  stream << c_formatVersion << flags << m_messageUuid;
  if( !m_groupUuid.isNull() )
    stream << m_groupUuid;
  stream << text_bytes << msecsOrNone( m_timestamp );
  for( const QByteArray& block : std::as_const( blocks ) )
    stream << block;

  return bytes;
}

QUuid ChatMessagePayload::messageUuidOf( const QByteArray& bytes )
{
  QDataStream stream( bytes );
  prepare( stream );

  quint8 version = 0;
  quint32 flags = 0;
  QUuid message_uuid;
  stream >> version >> flags >> message_uuid; // fromByteArray()'s first fields, in its order
  return stream.status() == QDataStream::Ok && version >= c_oldestReadableVersion ? message_uuid : QUuid();
}

ChatMessagePayload ChatMessagePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  prepare( stream );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ChatMessagePayload();

  ChatMessagePayload data;
  quint32 flags = 0;
  QByteArray text_bytes;
  qint64 timestamp_msecs = c_noTimestampMarker;

  stream >> flags >> data.m_messageUuid;
  if( ( flags & flagOf( WireFlag::GroupUuid ) ) != 0 )
    stream >> data.m_groupUuid;
  stream >> text_bytes >> timestamp_msecs;
  if( stream.status() != QDataStream::Ok )
    return ChatMessagePayload();

  data.m_text = WireText::decode( text_bytes, ( flags & flagOf( WireFlag::TextUtf16 ) ) != 0 );
  data.m_isAutoResponse = ( flags & flagOf( WireFlag::AutoResponse ) ) != 0;
  if( timestamp_msecs != c_noTimestampMarker )
    data.m_timestamp = QDateTime::fromMSecsSinceEpoch( timestamp_msecs );

  // **The reader stops at its first unknown bit**: bits only grow, so every
  // bit it does not know is above all it knows, and so is its block --
  // what follows is a newer sender's, trailing bytes it ignores. A known
  // block that does not read inside is dropped alone; the message stays.
  for( quint8 bit = c_firstBlockBit; bit < static_cast<quint8>( WireFlag::NumWireFlags ); ++bit )
  {
    const WireFlag flag = static_cast<WireFlag>( bit );
    if( ( flags & flagOf( flag ) ) == 0 )
      continue;

    QByteArray block;
    stream >> block;
    if( stream.status() != QDataStream::Ok )
      return ChatMessagePayload();

    switch( flag )
    {
    case WireFlag::Attachment:
      (void)readAttachmentBlock( block, &data.m_attachment );
      break;

    case WireFlag::Reply:
    {
      quint8 reply_flags = 0;
      QUuid message_uuid;
      QUuid sender_uuid;
      QByteArray excerpt;
      ChatMessageAttachment snapshot;
      if( readBlock( block, [ & ]( QDataStream& block_stream )
      {
        block_stream >> reply_flags >> message_uuid >> sender_uuid >> excerpt;
        snapshot.fileName = WireString::readName( block_stream );
        snapshot.isVoiceMessage = WireFlags::readFirstBit( block_stream );
        block_stream >> snapshot.durationMs;
      } ) )
      {
        // **Cut as a text is, never cleaned**: the quote is a copy of a text, which is not cleaned either.
        const QString excerpt_text = TextRules::cutToChatTextLimit( WireText::decode( excerpt, ( reply_flags & c_replyExcerptUtf16 ) != 0 ) );
        if( !snapshot.fileName.isEmpty() )
          snapshot.fileName = RemoteFileName::sanitized( snapshot.fileName );
        data.setReplyTo( message_uuid, sender_uuid, excerpt_text, snapshot );
      }
      break;
    }

    case WireFlag::Forward:
    {
      QUuid sender_uuid;
      QString sender_name;
      if( readBlock( block, [ & ]( QDataStream& block_stream )
      {
        block_stream >> sender_uuid;
        sender_name = WireString::readName( block_stream );
      } ) )
        data.setForwardedFrom( sender_uuid, TextRules::cleanName( sender_name ) );
      break;
    }

    case WireFlag::Mentions:
    {
      QList<ChatMention> mentions;
      if( readBlock( block, [ & ]( QDataStream& block_stream ) { readMentions( block_stream, data.m_text, &mentions ); } ) )
        data.m_mentions = mentions;
      break;
    }

    case WireFlag::EditedAt:
      (void)readStampBlock( block, &data.m_editedAt );
      break;

    case WireFlag::DeletedAt:
      (void)readStampBlock( block, &data.m_deletedAt );
      break;

    case WireFlag::GroupInvitation:
    {
      GroupInvitation invitation;
      qint64 expires_msecs = c_noTimestampMarker;
      if( readBlock( block, [ & ]( QDataStream& block_stream )
      {
        block_stream >> invitation.groupUuid;
        invitation.groupName = WireString::readName( block_stream );
        invitation.groupColor = WireString::readId( block_stream );
        block_stream >> invitation.avatarPng >> invitation.memberCount >> invitation.invitationId >> expires_msecs;
      } ) )
      {
        // Peer data: the name cleaned, a picture that is not an avatar
        // dropped -- the invitation itself stands (TextRules, PngImage).
        invitation.groupName = TextRules::cleanName( invitation.groupName );
        if( !invitation.avatarPng.isEmpty() && !PngImage::isAcceptableAvatar( invitation.avatarPng ) )
          invitation.avatarPng.clear();
        if( expires_msecs != c_noTimestampMarker )
          invitation.expiresAt = QDateTime::fromMSecsSinceEpoch( expires_msecs );
        data.m_invitation = invitation;
      }
      break;
    }

    case WireFlag::GroupInvitationAnswer:
    {
      GroupInvitationAnswer answer;
      quint8 answer_value = 0;
      qint64 answered_msecs = c_noTimestampMarker;
      // An answer this reader does not know is not an answer it can act
      // on: the block is dropped, the message stays (the connection too).
      if( readBlock( block, [ & ]( QDataStream& block_stream )
      {
        block_stream >> answer.groupUuid >> answer.invitationId >> answer_value >> answered_msecs >> answer.identityCard >> answer.signature;
      } ) && answer_value < static_cast<quint8>( GroupInvitationAnswer::Answer::NumAnswers ) )
      {
        answer.answer = static_cast<GroupInvitationAnswer::Answer>( answer_value );
        if( answer.identityCard.size() > IdentityCardsPayload::maxCardBytes() )
          answer.identityCard.clear(); // a card no reader keeps: the acceptance then does not verify
        if( !answer.signature.isEmpty() && answer.signature.size() != Ed25519Utils::c_signatureSize )
          answer.signature.clear();
        if( answered_msecs != c_noTimestampMarker )
          answer.answeredAt = QDateTime::fromMSecsSinceEpoch( answered_msecs );
        data.m_invitationAnswer = answer;
      }
      break;
    }

    case WireFlag::PluginInvitation:
    {
      PluginInvitation invitation;
      qint64 expires_msecs = c_noTimestampMarker;
      quint8 category_byte = c_categoryNotTold;
      quint8 invitation_flags = 0;
      if( readBlock( block, [ & ]( QDataStream& block_stream )
      {
        block_stream >> invitation.sessionId;
        invitation.pluginId = WireString::readId( block_stream );
        block_stream >> invitation.pluginVersion;
        invitation.pluginName = WireString::readName( block_stream );
        invitation.modeId = WireString::readId( block_stream );
        invitation.modeName = WireString::readName( block_stream );
        invitation.storeUrl = WireString::readName( block_stream );
        block_stream >> invitation.seats >> expires_msecs >> category_byte;
        block_stream >> invitation_flags;
      } ) )
      {
        // Peer data: the names cleaned as any name (TextRules); the invitation itself stands.
        invitation.pluginName = TextRules::cleanName( invitation.pluginName );
        invitation.modeName = TextRules::cleanName( invitation.modeName );
        // A click hands it to the system: https alone, or no store link at all.
        if( !HttpsAddress::isValid( invitation.storeUrl ) )
          invitation.storeUrl.clear();
        if( expires_msecs != c_noTimestampMarker )
          invitation.expiresAt = QDateTime::fromMSecsSinceEpoch( expires_msecs );
        // A byte past the sentinel is a category this reader does not know: left untold, the invitation stands.
        if( category_byte < static_cast<quint8>( PluginManifest::Category::NumCategories ) )
          invitation.category = static_cast<PluginManifest::Category>( category_byte );
        invitation.continuesSession = ( invitation_flags & c_invitationContinuesSession ) != 0; // a flag this reader does not know is ignored
        data.m_pluginInvitation = invitation;
      }
      break;
    }

    case WireFlag::PluginInvitationAnswer:
    {
      PluginInvitationAnswer answer;
      quint8 answer_value = 0;
      qint64 answered_msecs = c_noTimestampMarker;
      // An answer this reader does not know: the block is dropped, the message stays (as the group answer's).
      if( readBlock( block, [ & ]( QDataStream& block_stream ) { block_stream >> answer.sessionId >> answer_value >> answered_msecs; } )
          && answer_value < static_cast<quint8>( PluginInvitationAnswer::Answer::NumAnswers ) )
      {
        answer.answer = static_cast<PluginInvitationAnswer::Answer>( answer_value );
        if( answered_msecs != c_noTimestampMarker )
          answer.answeredAt = QDateTime::fromMSecsSinceEpoch( answered_msecs );
        data.m_pluginInvitationAnswer = answer;
      }
      break;
    }

    case WireFlag::PluginMissedAttempt:
    {
      // A block that does not read is dropped, the message stays (as an unknown answer).
      bool attempt_ok = false;
      const PluginMissedAttempt attempt = PluginMissedAttempt::fromByteArray( block, &attempt_ok );
      if( attempt_ok && attempt.isValid() )
        data.m_pluginMissedAttempt = attempt;
      break;
    }

    case WireFlag::Poll:
    {
      // A block that does not read is dropped: the question is still the text.
      bool poll_ok = false;
      const ChatPollBlock poll = ChatPollBlock::fromByteArray( block, &poll_ok );
      if( poll_ok && poll.isValid() )
        data.m_poll = poll;
      break;
    }

    case WireFlag::TextFormat:
    {
      // A block that does not read leaves the text as prose: the message stays, only its look is lost.
      bool format_ok = false;
      const ChatTextFormat text_format = ChatTextFormat::fromByteArray( block, &format_ok );
      if( format_ok )
        data.m_textFormat = text_format;
      break;
    }

    case WireFlag::GroupUuid:
    case WireFlag::TextUtf16:
    case WireFlag::AutoResponse:
    case WireFlag::NumWireFlags:
      break; // the head's, or no flag at all: never a block
    }
  }

  // **A newer sender's blocks are kept, never interpreted**: every bit from
  // NumWireFlags up, and the bytes after the last known block, as they came.
  const quint32 newer_flags = flags & ~( ( quint32( 1 ) << static_cast<quint8>( WireFlag::NumWireFlags ) ) - 1 );
  if( newer_flags != 0 )
  {
    const QByteArray tail = bytes.mid( stream.device()->pos() );
    if( tail.size() > c_maxNewerWireBytes )
    {
      qCWarning( lcNetwork ) << "ChatMessagePayload: a newer sender's" << tail.size() << "bytes of blocks dropped, over" << c_maxNewerWireBytes;
    }
    else
    {
      QDataStream newer( &data.m_newerWire, QIODevice::WriteOnly );
      prepare( newer );
      newer << c_newerWireFormat << static_cast<quint8>( WireFlag::NumWireFlags ) << flags;
      newer.writeRawData( tail.constData(), static_cast<int>( tail.size() ) );
    }
  }

  if( ok != nullptr )
    *ok = true;

  return data;
}

QMap<quint8, QByteArray> ChatMessagePayload::newerBlocks( const QByteArray& newer_wire, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  QMap<quint8, QByteArray> blocks;
  QDataStream stream( newer_wire );
  prepare( stream );
  quint8 format = 0;
  quint8 first_unknown_bit = 0;
  quint32 flags = 0;
  stream >> format >> first_unknown_bit >> flags;
  if( stream.status() != QDataStream::Ok || format < c_newerWireFormat || first_unknown_bit < c_firstBlockBit )
    return blocks;
  for( quint8 bit = first_unknown_bit; bit < c_secondFlagWordBit; ++bit )
  {
    if( ( flags & ( quint32( 1 ) << bit ) ) == 0 )
      continue;
    QByteArray block;
    stream >> block;
    if( stream.status() != QDataStream::Ok )
      return blocks;
    blocks.insert( bit, block );
  }
  if( ok != nullptr )
    *ok = true;
  return blocks;
}
