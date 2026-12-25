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

#include "LegacyProtocolTranslator.h"
#include "ChatMessagePayload.h"
#include "ChatPoll.h"
#include "ChatMessageReadPayload.h"
#include "ChatMessageReceiptPayload.h"
#include "DeviceName.h"
#include "FileTransferControlPayload.h"
#include "LegacyCodec.h"
#include "LegacyDirectory.h"
#include "LegacyFileOfferLookup.h"
#include "LegacyUserColor.h"
#include "Log.h"
#include "PngImage.h"
#include "PresenceStatusPayload.h"
#include "TextRules.h"
#include "TypingIndicatorPayload.h"
#include "UserAvatar.h"
#include "UserAvatarPayload.h"
#include "UserAvatarRequestPayload.h"
#include "UserIdentityPayload.h"
#include "UserIdentityRequestPayload.h"
#include "UserMedia.h"
#include "UserPreferences.h"
#include "UserPreferencesPayload.h"
#include "UserProfile.h"
#include "UserProfilePayload.h"
#include "UserProfileRequestPayload.h"

#include <QCoreApplication>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>

#include <optional>
#include <variant>

namespace
{

/** Namespace of the derived inbound message uuids. Never change it: it would break duplicate detection across the change. */
const QUuid c_inboundMessageNamespace( QStringLiteral( "{7c1e4b2a-3f5d-4e8a-9b61-0d2c5a8f1e37}" ) );

/** 5.x's `User::Status`: Offline 0, Online 1, Busy 2, Away 3. */
constexpr int c_legacyOnline = 1;
constexpr int c_legacyBusy = 2;
constexpr int c_legacyAway = 3;

/** A 5.x status as ours: Busy and Away as themselves, anything else -- Offline on a live link included, the link says it is there -- Available. */
PresenceStatus presenceStatusOfLegacy( int legacy_status ) noexcept
{
  switch( legacy_status )
  {
  case c_legacyBusy:
    return PresenceStatus::Busy;
  case c_legacyAway:
    return PresenceStatus::Away;
  default:
    return PresenceStatus::Available;
  }
}

/** Ours as a 5.x status: Busy and In a call are its Busy, Away its Away, anything else Online. */
int legacyStatusOf( PresenceStatus status ) noexcept
{
  switch( status )
  {
  case PresenceStatus::Busy:
  case PresenceStatus::InCall:
    return c_legacyBusy;
  case PresenceStatus::Away:
    return c_legacyAway;
  default:
    return c_legacyOnline;
  }
}

/** Where the old side's own message counter starts (`ID_START`); ours only has to be unique per connection. */
constexpr quint64 c_firstOutgoingId = 1000;

/** A chat, read or group message carries 4 data sub-fields: text color, group id, group name, group last modified. */
constexpr int c_chatDataSubFields = 4;
constexpr int c_groupIdSubField = 1;
constexpr int c_groupNameSubField = 2;
constexpr int c_groupLastModifiedSubField = 3;
/**
 * A code message's language: a fifth sub-field, written by 5.9.2 and by this
 * bridge on a SourceCode message only. An older 5.x reads four and ignores
 * the rest, so it reaches every peer.
 */
constexpr int c_codeLanguageSubField = 4;

/** An old member record in a group Request: nickname, account, hash, domain. */
constexpr int c_memberRecordFields = 4;

/**
 * The old VCard data sub-fields (old `Protocol::localVCardMessage()` /
 * `changeVCardFromMessage()`): nickname, first name, last name, birthday,
 * email, color, phone, room location, helper flag, info. The last three
 * are read by an old side that sees our protocol version at 91 or above,
 * which the bridge's own always is.
 */
constexpr int c_vCardNicknameField = 0;
constexpr int c_vCardFirstNameField = 1;
constexpr int c_vCardLastNameField = 2;
constexpr int c_vCardBirthdayField = 3;
constexpr int c_vCardEmailField = 4;
constexpr int c_vCardColorField = 5;
constexpr int c_vCardPhoneField = 6;
constexpr int c_vCardLocationField = 7;
constexpr int c_vCardHelperField = 8;
constexpr int c_vCardInfoField = 9;
constexpr int c_vCardSubFields = 10;
constexpr int c_vCardMinimumSubFields = 5;

/** The old helper flag: `H` when the user takes help requests, `N` otherwise; the new generation has no such role. */
constexpr QLatin1StringView c_vCardNotAHelper( "N" );

constexpr QLatin1StringView c_controlText( "*" );
constexpr QLatin1StringView c_logName( "LegacyProtocolTranslator" );

[[nodiscard]] bool hasAttachment( const ChatMessagePayload& payload )
{
  return !payload.attachment().fileName.isEmpty() || !payload.attachment().contentHash.isEmpty();
}

/** @brief A group's single old "last modified": the later of name and members, whole seconds, UTC; invalid when both are. */
[[nodiscard]] QDateTime legacyGroupLastModified( const GroupPayload& payload )
{
  QDateTime latest = payload.nameLastModified();
  if( payload.membersLastModified().isValid() && ( !latest.isValid() || payload.membersLastModified() > latest ) )
    latest = payload.membersLastModified();
  if( !latest.isValid() )
    return QDateTime();

  // Rounded down: never newer than the old side's own copy of it.
  return QDateTime::fromSecsSinceEpoch( latest.toSecsSinceEpoch(), QTimeZone::UTC );
}

/**
 * @brief Wraps a chat payload built from a 5.x message into the Message Core expects.
 *
 * **The envelope carries the payload's own timestamp, so the age Core
 * computes is always zero** and the message is filed at its arrival
 * (SmartChatMessagePlacement). The old protocol says when a message was
 * written, by the old client's clock, and never when it was transmitted: an
 * envelope stamped here would subtract that clock from ours, the one thing
 * the age must never do.
 */
Message chatMessageToCore( const ChatMessagePayload& payload )
{
  Message message( Message::Type::ChatMessage, payload.toByteArray() );
  message.setTransmissionTime( payload.timestamp() );
  return message;
}

} // anonymous namespace


LegacyProtocolTranslator::LegacyProtocolTranslator( const QUuid& peer_uuid, const QUuid& local_uuid, const LegacyHello& local_hello, const QUuid& default_group_uuid, LegacyDirectory& directory,
                                                    const LegacyFileOfferLookup* file_offers )
 : m_peerUuid( peer_uuid ),
   m_localUuid( local_uuid ),
   m_defaultGroupUuid( default_group_uuid ),
   m_directory( directory ),
   mp_fileOffers( file_offers ),
   m_localVCardFields( c_vCardSubFields, QString() ),
   m_nextOutgoingId( c_firstOutgoingId )
{
  // What the peer already knows about us from our HELLO: the VCard built
  // from this alone is never worth sending, so it counts as already sent.
  m_localVCardFields[ c_vCardNicknameField ] = local_hello.nickname;
  m_localVCardFields[ c_vCardColorField ] = local_hello.color;
  m_localVCardFields[ c_vCardHelperField ] = c_vCardNotAHelper;
  m_lastVCardSent = localVCardMessage();
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::onHandshakeCompleted( const LegacyHello& peer_hello )
{
  m_peerHello = peer_hello;
  m_displayName = peer_hello.nickname;
  m_color = LegacyUserColor::shown( peer_hello.color, m_peerUuid );
  m_identityLastModified = QDateTime::currentDateTimeUtc();

  UserPreferences preferences;
  preferences.setParticipatesInDefaultChat( true );
  preferences.setRelayMode( UserPreferences::RelayMode::Off );
  // Its workgroups as its circles, to be shown and saved with its row --
  // never judged by Core: the bridge asked our half at this HELLO.
  preferences.setCircles( LegacyCodec::circlesFromWorkgroups( peer_hello.workgroups ) );
  UserPreferencesPayload preferences_payload( preferences, peer_hello.appVersion );
  preferences_payload.setDeviceName( DeviceName::fromHostName( peer_hello.hostName ) );

  Output output;
  output.toCore.append( Message( Message::Type::UserPreferences, preferences_payload.toByteArray() ) );
  output.toCore.append( identityMessage() );

  // The questions a native peer asks right after connecting
  // (Core::onPeerConnected()), with nothing known: Core's answers are what
  // becomes our VCard for the old side, and it never asks by itself.
  output.toCore.append( Message( Message::Type::UserIdentityRequest, UserIdentityRequestPayload().toByteArray() ) );
  output.toCore.append( Message( Message::Type::UserProfileRequest, UserProfileRequestPayload().toByteArray() ) );
  output.toCore.append( Message( Message::Type::UserAvatarRequest, UserAvatarRequestPayload().toByteArray() ) );
  // Its status, after its identity: Online is silence, as a native peer's Available.
  if( presenceStatusOfLegacy( peer_hello.status ) != PresenceStatus::Available )
    output.toCore.append( presenceMessage( peer_hello.status ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::fromPeer( const LegacyMessage& message )
{
  switch( message.type )
  {
  case LegacyMessage::Type::Chat:
    return chatFromPeer( message );
  case LegacyMessage::Type::Received:
    return receivedFromPeer( message );
  case LegacyMessage::Type::Read:
    return readFromPeer( message );
  case LegacyMessage::Type::User:
    return userFromPeer( message );
  case LegacyMessage::Type::Group:
    return groupFromPeer( message );
  case LegacyMessage::Type::File:
    return fileFromPeer( message );
  default:
    logDroppedOnce( LegacyCodec::headerForType( message.type ) );
    return Output();
  }
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::chatFromPeer( const LegacyMessage& message )
{
  const QUuid group_uuid = groupUuidOfChatShapedMessage( message );
  if( message.hasFlag( LegacyMessage::Flag::GroupChat ) && group_uuid.isNull() )
  {
    logDroppedOnce( QStringLiteral( "BEE-CHAT naming no group" ) );
    return Output();
  }

  // The old client's code is this side's code message: its text as typed, its language from the fifth sub-field (5.9.2 on).
  const bool is_code = message.hasFlag( LegacyMessage::Flag::SourceCode );
  QString text = is_code ? codeTextFromLegacy( message.text ) : plainTextFromLegacy( message.text );
  if( text.isEmpty() )
    return Output();

  // A 5.x client has no length limit; Core drops anything over it, so a long
  // one is cut here instead of lost.
  if( !TextRules::isChatTextWithinLimit( text ) )
  {
    text.truncate( TextRules::c_maxChatTextLength - 1 );
    if( !text.isEmpty() && text.back().isHighSurrogate() )
      text.chop( 1 );
    text.append( QChar( 0x2026 ) ); // "..."
  }

  const QUuid message_uuid = inboundMessageUuid( message );
  ChatMessagePayload payload( message_uuid, text, group_uuid, message.timestamp, message.hasFlag( LegacyMessage::Flag::Auto ) );
  // In the chat with everyone too: what the room does not take is Core's to place, never this translator's.
  if( is_code )
    payload.setTextFormat( ChatTextFormat::code( LegacyCodec::splitSubFields( message.data ).value( c_codeLanguageSubField ) ) );
  m_receivedLegacyIds.insert( message_uuid, message.id );

  Output output;
  output.toCore.append( chatMessageToCore( payload ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::deliveredWithoutReceipt( const QList<quint64>& legacy_ids )
{
  QList<QUuid> message_uuids;
  for( const quint64 legacy_id : legacy_ids )
  {
    const QUuid message_uuid = m_sentMessageUuids.take( legacy_id );
    if( !message_uuid.isNull() )
      message_uuids.append( message_uuid );
  }

  Output output;
  for( qsizetype first = 0; first < message_uuids.size(); first += ChatMessageReceiptPayload::c_maxMessageUuids )
    output.toCore.append( Message( Message::Type::ChatMessageReceipt, ChatMessageReceiptPayload( message_uuids.mid( first, ChatMessageReceiptPayload::c_maxMessageUuids ) ).toByteArray() ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::receivedFromPeer( const LegacyMessage& message )
{
  bool ok = false;
  const quint64 legacy_id = message.text.toULongLong( &ok );
  if( !ok || !message.hasFlag( LegacyMessage::Flag::Request ) )
    return Output();

  const QUuid message_uuid = m_sentMessageUuids.take( legacy_id );
  if( message_uuid.isNull() )
    return Output();

  const ChatMessageReceiptPayload receipt( message_uuid );
  Output output;
  output.toCore.append( Message( Message::Type::ChatMessageReceipt, receipt.toByteArray() ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::readFromPeer( const LegacyMessage& message )
{
  const QUuid chat_uuid = groupUuidOfChatShapedMessage( message );
  if( message.hasFlag( LegacyMessage::Flag::GroupChat ) && chat_uuid.isNull() )
    return Output();

  const ChatMessageReadPayload read( chat_uuid, QList<QUuid>() );
  Output output;
  output.toCore.append( Message( Message::Type::ChatMessageRead, read.toByteArray() ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::userFromPeer( const LegacyMessage& message )
{
  Output output;

  if( message.hasFlag( LegacyMessage::Flag::UserWriting ) )
  {
    // A non-empty data names a chat by its old id: a group already known to
    // the directory maps to that group; anything else, above all the old
    // all-users chat's own id, is dropped. Looked up, never learned: a typing
    // notice carries no GroupChat flag to tell a group from that chat.
    QUuid group_uuid;
    if( !message.data.isEmpty() )
    {
      group_uuid = m_directory.knownGroupUuidForPrivateId( message.data );
      if( group_uuid.isNull() )
        return output;
    }
    output.toCore.append( Message( Message::Type::TypingIndicator, TypingIndicatorPayload( group_uuid, ChatActivity::Typing ).toByteArray() ) );
    return output;
  }

  if( message.hasFlag( LegacyMessage::Flag::UserVCard ) )
  {
    const QStringList sub_fields = LegacyCodec::splitSubFields( message.data );
    if( sub_fields.size() < c_vCardMinimumSubFields )
      return output;

    const QString nickname = sub_fields.at( c_vCardNicknameField ).trimmed();
    const QString display_name = nickname.isEmpty() ? m_peerHello.nickname : nickname;
    const QString color = sub_fields.size() > c_vCardColorField && !sub_fields.at( c_vCardColorField ).isEmpty() ? LegacyUserColor::shown( sub_fields.at( c_vCardColorField ), m_peerUuid ) : m_color;
    if( display_name != m_displayName || color != m_color )
    {
      m_displayName = display_name;
      m_color = color;
      m_identityLastModified = QDateTime::currentDateTimeUtc();
      output.toCore.append( identityMessage() );
    }

    const QByteArray avatar_png = QByteArray::fromBase64( message.text.toLatin1() );
    if( avatar_png != m_avatarPng )
    {
      // Passed through undecoded: an old peer's 96x96 PNG is an acceptable
      // avatar as it is, anything else is ignored like an undecodable one was.
      if( avatar_png.isEmpty() || PngImage::isAcceptableAvatar( avatar_png ) )
      {
        m_avatarPng = avatar_png;
        m_avatarLastModified = QDateTime::currentDateTimeUtc();
        UserAvatar avatar;
        avatar.setAvatarPng( avatar_png );
        avatar.setLastModified( m_avatarLastModified );
        output.toCore.append( Message( Message::Type::UserAvatar, UserAvatarPayload( avatar ).toByteArray() ) );
      }
    }
    return output;
  }

  if( message.hasFlag( LegacyMessage::Flag::UserStatus ) )
  {
    // Its free-text description is never shown: only the number says something.
    bool ok = false;
    const int legacy_status = message.data.toInt( &ok );
    output.toCore.append( presenceMessage( ok ? legacy_status : c_legacyOnline ) );
    return output;
  }

  logDroppedOnce( QStringLiteral( "BEE-USER without a known flag" ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::fromCore( const Message& message )
{
  switch( message.type() )
  {
  case Message::Type::ChatMessage:
    return chatFromCore( message );
  case Message::Type::ChatMessageReceipt:
    return receiptFromCore( message );
  case Message::Type::ChatMessageRead:
    return readFromCore( message );
  case Message::Type::TypingIndicator:
    return typingFromCore( message );
  case Message::Type::UserIdentityRequest:
    return identityRequestFromCore( message );
  case Message::Type::UserAvatarRequest:
    return avatarRequestFromCore( message );
  case Message::Type::UserIdentity:
    return identityFromCore( message );
  case Message::Type::UserProfile:
    return profileFromCore( message );
  case Message::Type::UserAvatar:
    return avatarFromCore( message );
  case Message::Type::Group:
    return groupFromCore( message );
  case Message::Type::FileTransferControl:
    return fileTransferControlFromCore( message );
  case Message::Type::PresenceStatus:
    return presenceFromCore( message );
  default:
    logDroppedOnce( QStringLiteral( "native Message::Type %1" ).arg( static_cast<int>( message.type() ) ) );
    return Output();
  }
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::chatFromCore( const Message& message )
{
  bool ok = false;
  const ChatMessagePayload payload = ChatMessagePayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  Output output;
  // A missed attempt has no text of its own: the old side reads a line that says it.
  // A poll is read as its question and numbered answers: the old side answers in words, never votes.
  const QString text = payload.text().isEmpty() && payload.pluginMissedAttempt().isValid() ? missedAttemptLine( payload.pluginMissedAttempt() )
                       : payload.poll().isValid() ? ChatPoll::asText( payload.text(), payload.poll().answers ) : payload.text();
  if( !text.isEmpty() )
  {
    LegacyMessage legacy = chatShapedMessage( LegacyMessage::Type::Chat, payload.groupUuid(), &ok );
    if( !ok )
    {
      logDroppedOnce( QStringLiteral( "ChatMessage for a group with no old id" ) );
      return Output();
    }

    if( payload.isAutoResponse() )
      legacy.addFlag( LegacyMessage::Flag::Auto );
    legacy.timestamp = payload.timestamp().isValid() ? payload.timestamp().toUTC() : QDateTime::currentDateTimeUtc();
    // A code goes as the old client's own source code message: unescaped (it escapes
    // code itself to show it, in a fixed-width font), its language a fifth
    // sub-field. **Never to the chat with everyone**: BEEP sends no code, and every
    // old receiver drops one there.
    if( payload.textFormat().isCode() && payload.groupUuid() != m_defaultGroupUuid )
    {
      legacy.addFlag( LegacyMessage::Flag::SourceCode );
      legacy.text = text;
      if( !payload.textFormat().language.isEmpty() )
      {
        QStringList data_sub_fields = LegacyCodec::splitSubFields( legacy.data );
        while( data_sub_fields.size() < c_codeLanguageSubField )
          data_sub_fields.append( QString() );
        data_sub_fields.append( payload.textFormat().language );
        legacy.data = LegacyCodec::joinSubFields( data_sub_fields );
      }
    }
    else
    {
      legacy.text = legacyTextFromPlain( text );
    }
    m_sentMessageUuids.insert( legacy.id, payload.messageUuid() );
    output.toPeer.append( legacy );
  }

  if( !hasAttachment( payload ) )
    return output;

  // The attachment travels as the old BEE-FILE offer. Core emits the engine's
  // offer before it posts this message, and both reach this thread in that
  // order; without the offer the attachment is dropped.
  const std::optional<LegacyFileInfo> offer = mp_fileOffers ? mp_fileOffers->outgoingOffer( payload.messageUuid(), m_peerUuid ) : std::nullopt;
  if( !offer )
  {
    logDroppedOnce( QStringLiteral( "ChatMessage attachment with no legacy file offer registered" ) );
    return output;
  }

  LegacyFileInfo info = *offer;
  const QUuid group_uuid = payload.groupUuid();
  if( !group_uuid.isNull() && group_uuid != m_defaultGroupUuid )
  {
    const std::optional<QString> private_id = m_directory.privateIdForGroup( group_uuid );
    if( !private_id )
    {
      logDroppedOnce( QStringLiteral( "file offer for a group with no old id" ) );
      return output;
    }
    info.chatPrivateId = private_id.value();
  }
  else if( !group_uuid.isNull() )
    info.chatPrivateId = LegacyCodec::defaultChatPrivateId();

  output.toPeer.append( LegacyCodec::fileMessage( info, m_nextOutgoingId++ ) );
  return output;
}

QString LegacyProtocolTranslator::missedAttemptLine( const PluginMissedAttempt& attempt ) const
{
  // **Deliberately in this side's words and this side's clock**: the old client translates nothing it receives, and the
  // attempt's time is the caller's own (shown, never compared).
  const QString name = m_localVCardFields.value( c_vCardNicknameField ).trimmed();
  const QDateTime at = attempt.attemptAt.isValid() ? attempt.attemptAt.toLocalTime() : QDateTime::currentDateTime();
  const QLocale locale;
  const QString time = locale.toString( at.time(), QLocale::ShortFormat );
  if( at.date() == QDate::currentDate() )
    return QCoreApplication::translate( "LegacyProtocolTranslator", "%1 tried to call you at %2", "a missed call told to a BeeBEEP 5.x as a chat line: the caller, the time" )
      .arg( name, time );
  return QCoreApplication::translate( "LegacyProtocolTranslator", "%1 tried to call you on %2 at %3", "a missed call of another day told to a BeeBEEP 5.x: the caller, the date, the time" )
    .arg( name, locale.toString( at.date(), QLocale::ShortFormat ), time );
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::fileFromPeer( const LegacyMessage& message )
{
  bool ok = false;
  const LegacyFileInfo info = LegacyCodec::fileInfoFromMessage( message, &ok );
  if( !ok )
  {
    logDroppedOnce( QStringLiteral( "BEE-FILE with missing or malformed fields" ) );
    return Output();
  }

  Output output;
  if( message.hasFlag( LegacyMessage::Flag::Refused ) )
  {
    const std::optional<QUuid> message_id = mp_fileOffers ? mp_fileOffers->outgoingMessageId( info.id, m_peerUuid ) : std::nullopt;
    if( !message_id )
    {
      logDroppedOnce( QStringLiteral( "BEE-FILE Refused for a file never offered to this peer" ) );
      return output;
    }
    // 5.9.1 and later say why; 5.8.6 says nothing, and a user's own refusal
    // is the right reading of silence. **Deliberately LegacyPolicy, never
    // LocalPolicyBlocked or FileTypeNotAllowed**: 5.x says "policy" for
    // transfers disabled, a ShareBox off and a refused file type alike, and
    // which one is not said -- the sender says only that it was settings.
    const FileTransferControlPayload::Reason reason = info.refuseReason == LegacyCodec::c_refuseReasonPolicy
                                                        ? FileTransferControlPayload::Reason::LegacyPolicy
                                                        : FileTransferControlPayload::Reason::UserDeclined;
    const FileTransferControlPayload control( *message_id, FileTransferControlPayload::Action::Reject, reason );
    output.toCore.append( Message( Message::Type::FileTransferControl, control.toByteArray() ) );
    output.refusedOutgoingOffers.append( *message_id );
    return output;
  }

  if( info.isInShareBox || !info.shareFolder.isEmpty() )
  {
    logDroppedOnce( QStringLiteral( "BEE-FILE from the old share box or a shared folder" ) );
    return output;
  }

  QUuid group_uuid;
  if( !info.chatPrivateId.isEmpty() )
  {
    if( info.chatPrivateId == LegacyCodec::defaultChatPrivateId() )
      group_uuid = m_defaultGroupUuid;
    else
      group_uuid = m_directory.groupUuidForPrivateId( info.chatPrivateId );
    if( group_uuid.isNull() )
    {
      logDroppedOnce( QStringLiteral( "BEE-FILE naming a group with no uuid" ) );
      return output;
    }
  }

  // The attachment Core sees: the old metadata hash keyed with this peer
  // (LegacyCodec::receivedFileIdentity()) -- an identity for the row, never
  // verified against the bytes. **Deliberately never the 14th sub-field**:
  // only a bridge writes a content SHA-256 there and a bridge never talks
  // legacy to another, so no offer this side reads carries one; were one to
  // arrive, the identity would still be a sound row key.
  ChatMessageAttachment attachment;
  attachment.fileName = info.fileName;
  attachment.fileSize = info.size;
  attachment.mimeType = info.mimeType;
  attachment.contentHash = LegacyCodec::receivedFileIdentity( m_peerUuid, info.fileHash );
  attachment.isVoiceMessage = info.isVoiceMessage();
  // **No length until this side measured it**: the 5.x's word for it is never shown; the WAV's own bytes give it once converted.
  attachment.durationMs = 0;

  const QUuid message_uuid = inboundMessageUuid( message );
  const ChatMessagePayload payload( message_uuid, QString(), group_uuid, message.timestamp, false, attachment );
  output.toCore.append( chatMessageToCore( payload ) );
  output.incomingFileOffers.append( { message_uuid, info } );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::fileTransferControlFromCore( const Message& message )
{
  bool ok = false;
  const FileTransferControlPayload control = FileTransferControlPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  // Pause, Resume and Cancel never get here: LegacyConnection hands them to
  // the engine. Only a refusal has an old counterpart on the chat connection.
  if( control.action() != FileTransferControlPayload::Action::Reject )
  {
    logDroppedOnce( QStringLiteral( "FileTransferControl other than Reject" ) );
    return Output();
  }

  const std::optional<LegacyFileInfo> offer = mp_fileOffers ? mp_fileOffers->incomingOffer( control.messageId(), m_peerUuid ) : std::nullopt;
  if( !offer )
  {
    logDroppedOnce( QStringLiteral( "Reject for a file this peer never offered" ) );
    return Output();
  }

  // **Deliberately no reason**, whichever Core named: 5.x shows the same
  // line for any refusal and reads none.
  Output output;
  output.toPeer.append( LegacyCodec::fileMessage( *offer, m_nextOutgoingId++, true ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::receiptFromCore( const Message& message )
{
  bool ok = false;
  const ChatMessageReceiptPayload receipt = ChatMessageReceiptPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  // The old protocol acknowledges one message a frame: one Received for
  // each uuid this bridge received from the peer, the others dropped.
  Output output;
  for( const QUuid& message_uuid : receipt.messageUuids() )
  {
    if( !m_receivedLegacyIds.contains( message_uuid ) )
      continue;
    LegacyMessage legacy;
    legacy.type = LegacyMessage::Type::Received;
    legacy.id = LegacyMessage::c_idReceived;
    legacy.addFlag( LegacyMessage::Flag::Request );
    legacy.timestamp = QDateTime::currentDateTimeUtc();
    legacy.text = QString::number( m_receivedLegacyIds.take( message_uuid ) );
    output.toPeer.append( legacy );
  }
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::readFromCore( const Message& message )
{
  bool ok = false;
  const ChatMessageReadPayload read = ChatMessageReadPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  LegacyMessage legacy = chatShapedMessage( LegacyMessage::Type::Read, read.chatUuid(), &ok );
  if( !ok )
    return Output();
  legacy.timestamp = QDateTime::currentDateTimeUtc();

  Output output;
  output.toPeer.append( legacy );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::presenceFromCore( const Message& message )
{
  bool ok = false;
  const PresenceStatusPayload payload = PresenceStatusPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  // Busy and In a call are 5.x's Busy, Away its Away; its own end is not told:
  // Core tells Available when it comes, and a 5.x status lasts until the next.
  LegacyMessage status;
  status.type = LegacyMessage::Type::User;
  status.id = LegacyMessage::c_idUserStatus;
  status.addFlag( LegacyMessage::Flag::UserStatus );
  status.data = QString::number( legacyStatusOf( payload.shown() ) );
  Output output;
  output.toPeer.append( status );
  return output;
}

Message LegacyProtocolTranslator::presenceMessage( int legacy_status )
{
  m_lastPresenceSetAtMsecs = std::max( QDateTime::currentMSecsSinceEpoch(), m_lastPresenceSetAtMsecs + 1 );
  return Message( Message::Type::PresenceStatus, PresenceStatusPayload( presenceStatusOfLegacy( legacy_status ), m_lastPresenceSetAtMsecs, 0 ).toByteArray() );
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::typingFromCore( const Message& message )
{
  bool ok = false;
  const TypingIndicatorPayload payload = TypingIndicatorPayload::fromByteArray( message.data(), &ok );
  if( !ok || payload.activity() != ChatActivity::Typing )
    return Output(); // the old protocol has no "stopped typing" and no "recording a voice note"

  // The old all-users chat names itself by an id of its own the bridge never learns.
  QString chat_private_id;
  if( !payload.groupUuid().isNull() )
  {
    const std::optional<QString> private_id = payload.groupUuid() == m_defaultGroupUuid ? std::nullopt : m_directory.privateIdForGroup( payload.groupUuid() );
    if( !private_id.has_value() )
      return Output();
    chat_private_id = private_id.value();
  }

  LegacyMessage legacy;
  legacy.type = LegacyMessage::Type::User;
  legacy.id = LegacyMessage::c_idWriting;
  legacy.addFlag( LegacyMessage::Flag::Private );
  legacy.addFlag( LegacyMessage::Flag::UserWriting );
  legacy.timestamp = QDateTime::currentDateTimeUtc();
  legacy.data = chat_private_id;
  legacy.text = c_controlText;

  Output output;
  output.toPeer.append( legacy );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::identityRequestFromCore( const Message& message )
{
  bool ok = false;
  const UserIdentityRequestPayload request = UserIdentityRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok || !m_identityLastModified.isValid() )
    return Output();

  // Same rule as Core::onUserIdentityRequestReceived(): only when newer than what the asker knows.
  if( request.knownLastModified().isValid() && m_identityLastModified <= request.knownLastModified() )
    return Output();

  Output output;
  output.toCore.append( identityMessage() );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::avatarRequestFromCore( const Message& message )
{
  bool ok = false;
  const UserAvatarRequestPayload request = UserAvatarRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok || m_avatarPng.isEmpty() || !m_avatarLastModified.isValid() )
    return Output();

  if( request.knownLastModified().isValid() && m_avatarLastModified <= request.knownLastModified() )
    return Output();

  UserAvatar avatar;
  avatar.setAvatarPng( m_avatarPng );
  avatar.setLastModified( m_avatarLastModified );

  Output output;
  output.toCore.append( Message( Message::Type::UserAvatar, UserAvatarPayload( avatar ).toByteArray() ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::identityFromCore( const Message& message )
{
  bool ok = false;
  const UserIdentityPayload identity = UserIdentityPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  // An empty name would make the old side fall back to nothing at all; Core never sends one, the HELLO's stays as a guard.
  if( !identity.displayName().isEmpty() )
    m_localVCardFields[ c_vCardNicknameField ] = identity.displayName();
  if( !identity.colorHex().isEmpty() )
    m_localVCardFields[ c_vCardColorField ] = identity.colorHex();
  return localVCardIfChanged();
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::profileFromCore( const Message& message )
{
  bool ok = false;
  const UserProfilePayload payload = UserProfilePayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  // Core only sends the profile to a peer allowed to see it, so every field goes.
  const UserProfile& profile = payload.profile();
  if( !profile.displayName().isEmpty() )
    m_localVCardFields[ c_vCardNicknameField ] = profile.displayName();
  if( !profile.color().isEmpty() )
    m_localVCardFields[ c_vCardColorField ] = profile.color();
  m_localVCardFields[ c_vCardFirstNameField ] = profile.firstName();
  m_localVCardFields[ c_vCardLastNameField ] = profile.lastName();
  m_localVCardFields[ c_vCardBirthdayField ] = profile.birthDate().isValid() ? profile.birthDate().toString( Qt::ISODate ) : QString();
  m_localVCardFields[ c_vCardEmailField ] = profile.email();
  m_localVCardFields[ c_vCardPhoneField ] = profile.phoneNumber();
  m_localVCardFields[ c_vCardLocationField ] = profile.location();
  m_localVCardFields[ c_vCardInfoField ] = profile.info();
  return localVCardIfChanged();
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::avatarFromCore( const Message& message )
{
  bool ok = false;
  const UserAvatarPayload payload = UserAvatarPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  const UserMedia& media = payload.avatar().avatar();
  m_localAvatarPng = media.isPhoto() ? std::get<PhotoPayload>( media.payload() ).png : QByteArray();
  return localVCardIfChanged();
}

LegacyMessage LegacyProtocolTranslator::localVCardMessage() const
{
  // Old Protocol::localVCardMessage(): the photo travels as base64 PNG in the text, everything else in the data.
  LegacyMessage legacy;
  legacy.type = LegacyMessage::Type::User;
  legacy.id = LegacyMessage::c_idVCard;
  legacy.addFlag( LegacyMessage::Flag::UserVCard );
  legacy.data = LegacyCodec::joinSubFields( m_localVCardFields );
  legacy.text = QString::fromLatin1( m_localAvatarPng.toBase64() );
  return legacy;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::localVCardIfChanged()
{
  LegacyMessage vcard = localVCardMessage();
  if( vcard.data == m_lastVCardSent.data && vcard.text == m_lastVCardSent.text )
    return Output();

  vcard.timestamp = QDateTime::currentDateTimeUtc();
  m_lastVCardSent = vcard;

  qCDebug( lcNetwork ) << qPrintable( c_logName ) << "sends our VCard to legacy peer" << qPrintable( m_peerUuid.toString( QUuid::WithoutBraces ) )
                       << ( m_localAvatarPng.isEmpty() ? "without a photo" : "with a photo" );

  Output output;
  output.toPeer.append( vcard );
  return output;
}

Message LegacyProtocolTranslator::identityMessage() const
{
  const UserIdentityPayload identity( m_displayName, m_color, m_identityLastModified );
  return Message( Message::Type::UserIdentity, identity.toByteArray() );
}

LegacyMessage LegacyProtocolTranslator::chatShapedMessage( LegacyMessage::Type type, const QUuid& group_uuid, bool* ok )
{
  // Old Protocol::chatMessage(): Private for a 1:1 chat, no flag for the
  // all-users chat, GroupChat and the group id for a group.
  LegacyMessage legacy;
  QStringList data_sub_fields( c_chatDataSubFields, QString() );
  const bool is_custom_group = !group_uuid.isNull() && group_uuid != m_defaultGroupUuid;
  if( is_custom_group )
  {
    const std::optional<QString> private_id = m_directory.privateIdForGroup( group_uuid );
    *ok = private_id.has_value();
    if( !*ok )
      return legacy;
    legacy.addFlag( LegacyMessage::Flag::GroupChat );
    data_sub_fields[ c_groupIdSubField ] = private_id.value();
  }
  *ok = true;

  legacy.type = type;
  legacy.id = m_nextOutgoingId++;
  if( group_uuid.isNull() )
    legacy.addFlag( LegacyMessage::Flag::Private );
  legacy.data = LegacyCodec::joinSubFields( data_sub_fields );
  return legacy;
}

QUuid LegacyProtocolTranslator::groupUuidOfChatShapedMessage( const LegacyMessage& message )
{
  if( message.hasFlag( LegacyMessage::Flag::GroupChat ) )
    return m_directory.groupUuidForPrivateId( LegacyCodec::splitSubFields( message.data ).value( c_groupIdSubField ) );

  return message.hasFlag( LegacyMessage::Flag::Private ) ? QUuid() : m_defaultGroupUuid;
}

LegacyMessage LegacyProtocolTranslator::groupMessage( LegacyMessage::Flag flag, const QString& private_id, const QString& group_name, const QDateTime& last_modified )
{
  QStringList data_sub_fields( c_chatDataSubFields, QString() );
  data_sub_fields[ c_groupIdSubField ] = private_id;
  data_sub_fields[ c_groupNameSubField ] = group_name;
  if( last_modified.isValid() )
    data_sub_fields[ c_groupLastModifiedSubField ] = last_modified.toUTC().toString( Qt::ISODate );

  LegacyMessage legacy;
  legacy.type = LegacyMessage::Type::Group;
  legacy.id = m_nextOutgoingId++;
  legacy.addFlag( flag );
  legacy.data = LegacyCodec::joinSubFields( data_sub_fields );
  legacy.timestamp = QDateTime::currentDateTimeUtc();
  return legacy;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::groupFromPeer( const LegacyMessage& message )
{
  const QStringList data_sub_fields = LegacyCodec::splitSubFields( message.data );
  const QString private_id = data_sub_fields.value( c_groupIdSubField );
  const QUuid group_uuid = m_directory.groupUuidForPrivateId( private_id );
  if( group_uuid.isNull() )
  {
    logDroppedOnce( QStringLiteral( "BEE-GROU naming no group" ) );
    return Output();
  }

  if( message.hasFlag( LegacyMessage::Flag::Request ) )
  {
    const QString last_modified_text = data_sub_fields.value( c_groupLastModifiedSubField );
    const QDateTime last_modified = last_modified_text.isEmpty() ? QDateTime() : QDateTime::fromString( last_modified_text, Qt::ISODate );
    return groupRequestFromPeer( message, group_uuid, private_id, data_sub_fields.value( c_groupNameSubField ), last_modified );
  }

  if( message.hasFlag( LegacyMessage::Flag::Refused ) )
    return groupRefusedFromPeer( group_uuid );

  // Delete ("I would like you to leave") is only a notice on the old side too.
  logDroppedOnce( QStringLiteral( "BEE-GROU Delete" ) );
  return Output();
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::groupRequestFromPeer( const LegacyMessage& message, const QUuid& group_uuid, const QString& private_id,
                                                                                 const QString& group_name, const QDateTime& last_modified )
{
  Output output;

  // The old refused list: a group the local user left is refused, never handed to Core.
  if( m_directory.isGroupLeft( group_uuid ) )
  {
    qCDebug( lcNetwork ) << qPrintable( c_logName ) << "refuses old group" << qPrintable( private_id ) << "from legacy peer"
                         << qPrintable( m_peerUuid.toString( QUuid::WithoutBraces ) ) << "-- the local user left it";
    output.toPeer.append( groupMessage( LegacyMessage::Flag::Refused, private_id, group_name, QDateTime() ) );
    return output;
  }

  QList<QUuid> members{ m_peerUuid, m_localUuid };
  QSet<QUuid> member_set{ m_peerUuid, m_localUuid };

  // Old userRecordsFromGroupRequestMessage(): a count, then 4 fields per
  // member; a list shorter than announced counts as no list at all.
  // **The count is the peer's to write**: read wide and bounded before any
  // arithmetic, a list past what a group holds refuses the whole request.
  const QStringList fields = message.text.isEmpty() ? QStringList() : message.text.split( LegacyCodec::c_fieldSeparator );
  bool count_ok = false;
  const qint64 member_count = fields.isEmpty() ? 0 : fields.first().toLongLong( &count_ok );
  if( count_ok && member_count > GroupPayload::c_maxMembers - 2 )
  {
    logDroppedOnce( QStringLiteral( "BEE-GROU listing more members than a group holds" ) );
    return output;
  }
  if( count_ok && member_count > 0 && static_cast<qint64>( fields.size() ) >= 1 + member_count * c_memberRecordFields )
  {
    QList<LegacyUserRecord> listed;
    for( qsizetype i = 0; i < member_count; ++i )
    {
      const qsizetype first = 1 + i * c_memberRecordFields;
      LegacyUserRecord record;
      record.nickname = fields.at( first );
      record.accountName = fields.at( first + 1 );
      record.userHash = fields.at( first + 2 );
      record.domainName = fields.at( first + 3 );
      listed.append( record );
    }

    // The whole list first: two hashes under one account are two people.
    const QList<QUuid> listed_uuids = m_directory.listedUserUuids( listed );
    QList<LegacyUserRecord> records;
    for( qsizetype i = 0; i < listed.size(); ++i )
    {
      const QUuid& member_uuid = listed_uuids.at( i );
      if( member_uuid.isNull() || member_set.contains( member_uuid ) )
        continue;
      member_set.insert( member_uuid );
      members.append( member_uuid );
      records.append( listed.at( i ) );
      records.last().uuid = member_uuid;
    }
    // One write for the whole list.
    m_directory.noteUsers( records );
  }

  // A group coming from the old side behaves like an old group: every member is an admin.
  GroupPayload payload;
  payload.setUuid( group_uuid );
  payload.setName( group_name );
  payload.setNameLastModified( last_modified );
  payload.setMemberUuids( members );
  payload.setMembersLastModified( last_modified );
  payload.setAdminUuids( members );
  payload.setAdminsLastModified( last_modified );
  m_groupSnapshotsFromPeer.insert( group_uuid, payload );

  qCDebug( lcNetwork ) << qPrintable( c_logName ) << "translates old group request" << qPrintable( private_id ) << "from legacy peer"
                       << qPrintable( m_peerUuid.toString( QUuid::WithoutBraces ) ) << "with" << members.size() << "member(s)";
  output.toCore.append( Message( Message::Type::Group, payload.toByteArray() ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::groupRefusedFromPeer( const QUuid& group_uuid )
{
  // Core's own snapshot first; the peer's own Request only when Core never
  // sent this peer one (a group the peer created and left in one session).
  // Core still checks the result: a self-removal must match its own state.
  GroupPayload snapshot;
  if( m_groupSnapshotsFromCore.contains( group_uuid ) )
    snapshot = m_groupSnapshotsFromCore.value( group_uuid );
  else if( m_groupSnapshotsFromPeer.contains( group_uuid ) )
    snapshot = m_groupSnapshotsFromPeer.value( group_uuid );
  else
  {
    logDroppedOnce( QStringLiteral( "BEE-GROU Refused for a group never exchanged with this peer" ) );
    return Output();
  }

  QList<QUuid> members = snapshot.memberUuids();
  if( !members.removeAll( m_peerUuid ) )
    return Output();

  // What this leave rewrites is the 5.x peer's own word, unsigned: a native
  // admin's signature over the cached members or admins would no longer
  // verify, and the leave would be refused. Core judges an unsigned aspect by
  // its sender, which a 5.x peer, holding no signing key, is.
  const QDateTime now = QDateTime::currentDateTimeUtc();
  snapshot.setMemberUuids( members );
  snapshot.setMembersLastModified( now );
  snapshot.setAspectSignature( GroupAspectSigning::Aspect::Members, GroupAspectSigning::Signature() );
  snapshot.setMemberKeys( {} );
  snapshot.setMemberCards( {} );
  QList<QUuid> admins = snapshot.adminUuids();
  if( admins.removeAll( m_peerUuid ) )
  {
    snapshot.setAdminUuids( admins );
    snapshot.setAdminsLastModified( now );
    snapshot.setAspectSignature( GroupAspectSigning::Aspect::Admins, GroupAspectSigning::Signature() );
  }

  m_groupSnapshotsFromCore.remove( group_uuid );
  m_groupSnapshotsFromPeer.remove( group_uuid );

  qCDebug( lcNetwork ) << qPrintable( c_logName ) << "translates legacy peer" << qPrintable( m_peerUuid.toString( QUuid::WithoutBraces ) )
                       << "leaving group" << qPrintable( group_uuid.toString( QUuid::WithoutBraces ) );

  Output output;
  output.toCore.append( Message( Message::Type::Group, snapshot.toByteArray() ) );
  return output;
}

LegacyProtocolTranslator::Output LegacyProtocolTranslator::groupFromCore( const Message& message )
{
  bool ok = false;
  const GroupPayload payload = GroupPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return Output();

  m_groupSnapshotsFromCore.insert( payload.uuid(), payload );

  const std::optional<QString> private_id = m_directory.privateIdForGroup( payload.uuid() );
  if( !private_id.has_value() )
  {
    logDroppedOnce( QStringLiteral( "Group with no old id" ) );
    return Output();
  }

  Output output;
  if( !payload.memberUuids().contains( m_localUuid ) )
  {
    // Core::leaveGroup(): tell the old side, and refuse its later requests.
    m_directory.setGroupLeft( payload.uuid(), true );
    output.toPeer.append( groupMessage( LegacyMessage::Flag::Refused, private_id.value(), payload.name(), QDateTime() ) );
    return output;
  }

  m_directory.setGroupLeft( payload.uuid(), false );
  const QDateTime last_modified = legacyGroupLastModified( payload );

  if( !payload.memberUuids().contains( m_peerUuid ) )
  {
    // Core::rejectStrayGroupMessage(): the closest old notice to "you are no longer a member".
    output.toPeer.append( groupMessage( LegacyMessage::Flag::Delete, private_id.value(), payload.name(), last_modified ) );
    return output;
  }

  QStringList fields;
  int described_members = 0;
  for( const QUuid& member_uuid : payload.memberUuids() )
  {
    if( member_uuid == m_localUuid || member_uuid == m_peerUuid )
      continue;

    const std::optional<LegacyUserRecord> record = m_directory.memberRecordFor( member_uuid );
    if( !record.has_value() )
    {
      // An old peer would turn an undescribable member into a temporary
      // user and, since a Request replaces the member list, drop the real
      // one; the next change or connection carries the state instead.
      qCDebug( lcNetwork ) << qPrintable( c_logName ) << "does not send group" << qPrintable( payload.uuid().toString( QUuid::WithoutBraces ) )
                           << "to legacy peer" << qPrintable( m_peerUuid.toString( QUuid::WithoutBraces ) )
                           << "-- member" << qPrintable( member_uuid.toString( QUuid::WithoutBraces ) ) << "is unknown to the bridge";
      return Output();
    }
    fields << record->nickname << record->accountName << record->userHash << record->domainName;
    ++described_members;
  }

  LegacyMessage request = groupMessage( LegacyMessage::Flag::Request, private_id.value(), payload.name(), last_modified );
  if( described_members > 0 )
    request.text = QString::number( described_members ) + LegacyCodec::c_fieldSeparator + fields.join( LegacyCodec::c_fieldSeparator );
  output.toPeer.append( request );
  return output;
}

QUuid LegacyProtocolTranslator::inboundMessageUuid( const LegacyMessage& message ) const
{
  const QString seed = m_peerUuid.toString( QUuid::WithoutBraces ) + QLatin1Char( '|' ) + QString::number( message.id )
                       + QLatin1Char( '|' ) + message.timestamp.toUTC().toString( Qt::ISODate ) + QLatin1Char( '|' ) + message.text;
  return QUuid::createUuidV5( c_inboundMessageNamespace, seed );
}

void LegacyProtocolTranslator::logDroppedOnce( const QString& what )
{
  if( m_droppedKinds.contains( what ) )
    return;

  m_droppedKinds.insert( what );
  qCDebug( lcNetwork ) << qPrintable( c_logName ) << "drops" << qPrintable( what ) << "for legacy peer"
                       << qPrintable( m_peerUuid.toString( QUuid::WithoutBraces ) ) << "(logged once per connection)";
}

QString LegacyProtocolTranslator::plainTextFromLegacy( const QString& legacy_text )
{
  static const QRegularExpression c_lineBreak( QStringLiteral( "<br\\s*/?>" ), QRegularExpression::CaseInsensitiveOption );
  static const QRegularExpression c_anyTag( QStringLiteral( "<[^>]*>" ) );

  QString text = legacy_text;
  text.replace( c_lineBreak, QStringLiteral( "\n" ) );
  text.remove( c_anyTag );
  text.replace( QLatin1StringView( "&lt;" ), QLatin1StringView( "<" ) );
  text.replace( QLatin1StringView( "&gt;" ), QLatin1StringView( ">" ) );
  text.replace( QLatin1StringView( "&quot;" ), QLatin1StringView( "\"" ) );
  text.replace( QLatin1StringView( "&nbsp;" ), QLatin1StringView( " " ) );
  text.replace( QLatin1StringView( "&amp;" ), QLatin1StringView( "&" ) );
  return text;
}

QString LegacyProtocolTranslator::codeTextFromLegacy( const QString& legacy_text )
{
  QString text = ChatTextFormat::normalizedCode( legacy_text );
  while( text.endsWith( QLatin1Char( '\n' ) ) )
    text.chop( 1 );
  return text;
}

QString LegacyProtocolTranslator::legacyTextFromPlain( const QString& plain_text )
{
  QString text = plain_text;
  text.replace( QLatin1Char( '<' ), QLatin1StringView( "&lt;" ) );
  text.replace( QLatin1Char( '>' ), QLatin1StringView( "&gt;" ) );
  return text;
}
