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

// Core's side of the compact messages a narrow link carries: the pair keys
// toward each contact, the id and uuid a private message takes at compose,
// whichever link carries it later, and what the Bluetooth mesh brings here
// -- a contact's text, a contact's ack -- with the acks that go back.

#include "Core.h"
#include "ChatMessagePublicSender.h"
#include "CompactAckPayload.h"
#include "CompactBeepPayload.h"
#include "CompactContentKind.h"
#include "CompactMessageUuid.h"
#include "CompactPaddedSeal.h"
#include "CompactPublicPayload.h"
#include "CompactAnnouncementPayload.h"
#include "AnnouncerKey.h"
#include "UserRole.h"
#include "CompactTextPayload.h"
#include "CompactTimeSlot.h"
#include "CompactMeshRouter.h"
#include "Log.h"
#include "SmartPresenceSlots.h"
#include "TextRules.h"

#include <QSettings>
#include <QTimeZone>

#include <algorithm>

namespace
{

/** Local-only, never synced: one key per recipient, "<prefix><uuid>" -- see takeCompactMessageId(). */
constexpr auto c_nextMessageIdSettingsPrefix = "Mesh/NextMessageId/";

[[nodiscard]] QString nextMessageIdKey( const QUuid& user_uuid )
{
  return QLatin1String( c_nextMessageIdSettingsPrefix ) + user_uuid.toString( QUuid::WithoutBraces );
}

/** The person's blocked venues, their keys in base64: removed when the list is empty. */
constexpr auto c_blockedVenuesSettingsKey = "Privacy/BlockedVenues";

/** The longest a venue's authorisation may stand: a phone never online never hears a revocation. */
constexpr qint64 c_maxAuthorisationSecs = qint64( 90 ) * 24 * 3600;

} // anonymous namespace

const CompactPairKeys* Core::compactPairKeysFor( const User& user )
{
  if( !mp_compactPairKeys || !user.isValid() || user.isLocal() || user.e2ePublicKey().isEmpty() )
    return nullptr;
  return mp_compactPairKeys->keysFor( user.privateUuid(), user.e2ePublicKey() );
}

User Core::compactRecipientOf( const QUuid& group_uuid, const VNumberSet& recipients )
{
  if( !group_uuid.isNull() || recipients.size() != 1 )
    return User(); // a group's or the room's: a narrow link carries private messages only
  const User user = m_userManager.findUser( *recipients.begin() );
  return compactPairKeysFor( user ) != nullptr ? user : User(); // a 5.x peer, or a key not pinned yet: no pair, so no derived uuid
}

void Core::stampOutgoingMessageUuid( ChatMessage& message, const QUuid& group_uuid, const VNumberSet& recipients )
{
  message.setMessageUuid( QUuid::createUuid() );
  const User user = compactRecipientOf( group_uuid, recipients );
  if( !user.isValid() )
    return;

  const std::optional<quint32> compact_id = takeCompactMessageId( user.privateUuid() );
  if( !compact_id.has_value() )
    return;
  message.setMessageUuid( CompactMessageUuid::fromLocal( *compactPairKeysFor( user ), *compact_id ) );
  message.setCompactId( *compact_id );
}

std::optional<quint32> Core::takeCompactMessageId( const QUuid& user_uuid )
{
  auto it = m_compactIdCounters.find( user_uuid );
  if( it == m_compactIdCounters.end() || !it->second.hasUnused() )
  {
    if( !reserveCompactMessageIds( { { user_uuid, 1 } } ) )
      return std::nullopt;
    it = m_compactIdCounters.find( user_uuid );
  }
  return it->second.take();
}

bool Core::reserveCompactMessageIds( const QHash<QUuid, int>& counts )
{
  if( mp_settings == Q_NULLPTR )
    return false;

  // **Deliberately written and synced before an id is used**: an id the
  // recipient saw once and a restart handed out again would be taken
  // there for a copy of the first message, and dropped. QSettings keeps
  // the first error it met, so after a failed write no later one can be
  // trusted: the run's private messages take random uuids from then on,
  // and the next start tries again.
  if( mp_settings->status() == QSettings::NoError )
  {
    bool written = false;
    for( auto count = counts.cbegin(); count != counts.cend(); ++count )
    {
      if( count.key().isNull() || count.value() <= 0 )
        continue;
      auto it = m_compactIdCounters.find( count.key() );
      if( it == m_compactIdCounters.end() )
      {
        bool persisted_ok = false;
        const quint32 persisted = mp_settings->value( nextMessageIdKey( count.key() ) ).toUInt( &persisted_ok );
        it = m_compactIdCounters.try_emplace( count.key(), persisted_ok ? persisted : 0u ).first; // a new recipient: the reservation lifts it to the clock
      }
      // The guarded clock, never the raw one: below a floor it is the last time this machine knew to be true.
      if( const std::optional<quint32> ceiling = it->second.reserve( static_cast<quint32>( count.value() ), m_clockGuard.nowUtc().toSecsSinceEpoch() ) )
      {
        mp_settings->setValue( nextMessageIdKey( count.key() ), *ceiling );
        written = true;
      }
    }
    if( written )
    {
      syncSettings();
      ++m_compactIdSyncs;
    }
  }

  if( mp_settings->status() == QSettings::NoError )
    return true;

  for( auto count = counts.cbegin(); count != counts.cend(); ++count )
    m_compactIdCounters.erase( count.key() ); // whatever was reserved was never kept
  if( !m_compactIdsUnkept )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot keep the next compact message ids: the settings file is not written -- private messages take random uuids and no compact id until the next start";
  m_compactIdsUnkept = true;
  return false;
}

void Core::keepUnusedCompactMessageIds()
{
  if( mp_settings == Q_NULLPTR || m_compactIdsUnkept )
    return;
  for( const auto& [ user_uuid, counter ] : m_compactIdCounters )
  {
    if( counter.hasUnused() )
      mp_settings->setValue( nextMessageIdKey( user_uuid ), counter.nextId() ); // the real next: what a batch cut short did not take
  }
  m_compactIdCounters.clear();
}

void Core::forgetCompactMessageId( const QUuid& user_uuid )
{
  m_compactIdCounters.erase( user_uuid );
  if( mp_settings == Q_NULLPTR || user_uuid.isNull() )
    return;
  mp_settings->remove( nextMessageIdKey( user_uuid ) );
}

void Core::onMeshEnvelopeReceived( const QByteArray& envelope, int hops_left )
{
  if( !mp_compactInbox )
    return; // no signing identity: nothing here can open an envelope

  syncCompactInboxContacts();
  const std::optional<CompactInbox::Fact> fact = mp_compactInbox->receive( envelope, hops_left, m_monotonicClock.elapsed() );
  if( !fact.has_value() )
    return; // somebody else's, a stranger's, a piece still waiting, or stale

  switch( fact->kind )
  {
  case CompactInbox::Fact::Kind::Text:
    receiveMeshText( *fact );
    break;
  case CompactInbox::Fact::Kind::Ack:
    receiveMeshAck( *fact );
    break;
  case CompactInbox::Fact::Kind::Presence:
    receiveMeshPresence( *fact );
    break;
  case CompactInbox::Fact::Kind::Beep:
    receiveMeshBeep( *fact );
    break;
  case CompactInbox::Fact::Kind::PublicBeep:
    receiveMeshBeep( *fact ); // a contact's by the slot only they could write, or a stranger's
    break;
  case CompactInbox::Fact::Kind::Announcement:
    receiveMeshAnnouncement( *fact );
    break;
  }
}

void Core::receiveMeshPresence( const CompactInbox::Fact& fact )
{
  const User user = m_userManager.findUserByUuid( fact.user );
  if( !user.isValid() )
    return;

  // **Our bound, never the sender's**: what is left of its validity on the
  // common time slot, at most meshPresenceValidityMaxSecs -- never the
  // validity this node writes on its own. A wrong clock only
  // loses or keeps a hint a little: a claim never decides more.
  const qint64 now_slot = static_cast<qint64>( CompactTimeSlot::at( m_clockGuard.nowUtc() ) );
  const qint64 left_secs = ( static_cast<qint64>( fact.timeSlot ) + fact.validityMinutes - now_slot ) * 60;
  if( left_secs <= 0 )
    return; // past its validity on our clock
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const qint64 expires_at_msecs = now_msecs + std::min<qint64>( left_secs, m_meshConfig.meshPresenceValidityMaxSecs ) * 1000;
  // The hops it came over: the hop byte written by its sender, less what was left here, the neighbour's own
  // counted. **The sender's limit, carried inside**: a later build flooding further must not look nearer than it
  // is; one before the field says nothing, and ours stands in.
  const int written = fact.presenceHopLimit.value_or( m_meshConfig.meshPresenceHopLimit );
  const int hops = std::max( 1, written - fact.hopsLeft + 1 );

  if( m_leases.noteMesh( user.privateUuid(), hops, expires_at_msecs ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user.id() << "heard over the Bluetooth mesh," << hops << "hop(s) away";
    emit meshHeard( user.privateUuid(), user.id() );
  }
  // At every hearing, renewal or not: their presence is when a text to them has a way.
  wakeMeshOutbox( user, false );
}

void Core::syncCompactInboxContacts()
{
  if( !mp_compactInbox || !m_compactInboxContactsDirty )
    return;
  m_compactInboxContactsDirty = false;

  // **Only a Contact, or a member of a custom group we are in**: a stranger
  // met once by a search has its key pinned, and would otherwise keep
  // writing from anywhere the mesh reaches. A Bluetooth stranger writes over
  // a direct link only. **The stored relationship, not the effective one**:
  // that follows the live links, and the inbox is for the far-away. Both
  // keys are needed: the E2E key opens a Sealed envelope, the signing key
  // verifies a Signed one. Everything the inbox opens follows this one list
  // -- a text, an ack, a contact's beep, a presence, a public beep's
  // contact slot. What it leaves out is dropped unread here, and a relay
  // still carries it on. **The blocked go in a list of their own**, whoever
  // they were to us: a public beep of theirs carries the slot they wrote for
  // us, and without their key it would pass for a stranger's.
  QList<CompactInbox::Contact> contacts;
  QList<CompactInbox::Blocked> blocked;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.isLocal() || user.e2ePublicKey().isEmpty() )
      continue;
    if( isUserBlocked( user.privateUuid() ) )
    {
      blocked.append( CompactInbox::Blocked{ user.privateUuid(), user.e2ePublicKey() } );
      continue;
    }
    if( user.signingPublicKey().isEmpty() )
      continue;
    const bool is_contact = user.relationship() == User::Contact && !user.isContactSuspendedByKeyChange();
    const bool shares_a_group = std::ranges::any_of( m_groupManager.customGroups(), [ &user ]( const Group& group )
    {
      return group.hasUser( ID_LOCAL_USER ) && group.hasUser( user.id() );
    } );
    if( !is_contact && !shares_a_group )
      continue;
    contacts.append( CompactInbox::Contact{ user.privateUuid(), user.e2ePublicKey(), user.signingPublicKey() } );
  }
  const int refused = mp_compactInbox->replaceContacts( contacts );
  mp_compactInbox->setBlocked( blocked );
  if( refused > 0 )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh:" << refused << "user(s) with a key of the wrong size left out of the inbox";
}

void Core::receiveMeshText( const CompactInbox::Fact& fact )
{
  const User sender = m_userManager.findUserByUuid( fact.user );
  if( !sender.isValid() )
    return; // removed since the contacts were synced: nobody is minted from the air

  if( !TextRules::isChatTextWithinLimit( fact.text ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a mesh text of" << fact.text.size() << "characters from user id" << sender.id() << "-- over TextRules::c_maxChatTextLength";
    return;
  }

  m_groupManager.privateGroupForUser( sender.id() );
  const QDateTime written_at = QDateTime::fromSecsSinceEpoch( fact.sentAtSecs, QTimeZone::UTC );

  ChatMessage chat_message;
  chat_message.setMessageUuid( fact.messageUuid );
  chat_message.setCompactId( fact.messageId );
  chat_message.setOverMesh( true );
  chat_message.setGroupId( sender.id() );
  chat_message.setSenderId( sender.id() );
  chat_message.setText( fact.text );
  // **The arrival's time**: a packet carries one time, the writing's, and
  // may have waited in a relay's store; placed on this machine's clock as
  // a Message link's copy with no age measured.
  chat_message.setTimestamp( m_chatMessagePlacement.placeReceived( sender.id(), m_clockGuard.now(), written_at, written_at ) );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a text from user id" << sender.id() << "with" << fact.hopsLeft << "hop(s) left";
  m_meshStats.countTextReceived();
  acceptReceivedChatMessage( chat_message );
}

void Core::receiveMeshBeep( const CompactInbox::Fact& fact )
{
  // A contact's (a Signed beep their key verifies, or a Public one with their slot), or a stranger's: a Public one
  // with no slot, known only by its key and the name it carries.
  const bool from_stranger = fact.user.isNull();
  const User sender = from_stranger ? User() : m_userManager.findUserByUuid( fact.user );
  if( !from_stranger && !sender.isValid() )
    return; // removed since the contacts were synced: nobody is minted from the air
  const VNumber sender_id = from_stranger ? ID_PUBLIC_SENDER : sender.id();
  if( from_stranger && m_hiddenPublicSenders.contains( fact.senderKey ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a stranger's beep dropped -- its sender is hidden until they change key";
    return;
  }
  if( !m_userManager.localUser().preferences().participatesInDefaultChat() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a beep from user id" << sender_id << "dropped -- local participatesInDefaultChat is off";
    return;
  }
  // **A stranger's text is plain**: cleaned as a name is, line breaks kept -- no direction override, no control.
  const QString text = from_stranger ? TextRules::cleanMultiLine( fact.text, TextRules::c_maxMeshBeepUtf8Bytes ) : fact.text;
  if( text.isEmpty() || !TextRules::isMeshBeepTextWithinLimit( text ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a mesh beep of" << TextRules::utf8Size( fact.text ) << "bytes from user id" << sender_id << "-- empty or over the mesh's limit";
    return;
  }
  // The room's pace, as for a copy over a Message link: one already waiting for its save is not a new one.
  // **Deliberately one pace for every stranger**: a key rotates at will, so a pace of its own would hold
  // nobody, while one shared keeps a flood of strangers from crowding the contacts out.
  if( !m_inbox.contains( fact.messageUuid ) && !m_defaultChatPace.trySpend( sender_id, false ) )
  {
    m_networkStats.noteDefaultChatPaceDropped();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a beep from user id" << sender_id << "dropped -- over the room's pace";
    return;
  }

  const QDateTime written_at = QDateTime::fromSecsSinceEpoch( fact.sentAtSecs, QTimeZone::UTC );
  ChatMessage chat_message;
  chat_message.setMessageUuid( fact.messageUuid );
  chat_message.setOverMesh( true );
  chat_message.setGroupId( ID_DEFAULT_CHAT );
  chat_message.setSenderId( sender_id );
  chat_message.setText( text );
  chat_message.setCallForHelp( fact.isUrgent );
  if( from_stranger )
  {
    ChatMessagePublicSender public_sender;
    public_sender.kind = ChatMessagePublicSender::Kind::Person;
    public_sender.name = TextRules::cleanName( fact.senderName );
    public_sender.key = fact.senderKey;
    chat_message.setPublicSender( public_sender );
  }
  // **Placed by its signed sent time while this clock is trusted**: a BEEP the square's history served twelve minutes
  // late reads twelve minutes old, never as new; one from the future reads as now. Without a trusted clock, its age is
  // unknown: the arrival's time.
  const bool clock_trusted = !m_clockGuard.isClamped() && !m_clockGuard.looksWrong();
  const QDateTime received_at = clock_trusted ? m_clockGuard.nowUtc() : written_at;
  chat_message.setTimestamp( m_chatMessagePlacement.placeReceived( ID_DEFAULT_CHAT, m_clockGuard.now(), received_at, written_at ) );
  // **History is read, never announced**: older than publicNotifyMaxAgeSecs, no notification and no sound, only the
  // unread count. Without a trusted clock its age is unknown and it is taken as live; a call for help always rings.
  const qint64 age_secs = clock_trusted ? m_clockGuard.nowUtc().toSecsSinceEpoch() - qint64( fact.sentAtSecs ) : 0;
  chat_message.setArrivesQuietly( !fact.isUrgent && age_secs > m_meshConfig.publicNotifyMaxAgeSecs );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh:" << ( fact.isUrgent ? "a call for help" : "a beep" ) << "from user id" << sender_id
                     << ( from_stranger ? "(a stranger)" : "" ) << "with" << fact.hopsLeft << "hop(s) left";
  m_meshStats.countBeepReceived();
  acceptReceivedChatMessage( chat_message );
}

void Core::receiveMeshAnnouncement( const CompactInbox::Fact& fact )
{
  // The inbox took it only while businesses' announcements are shown, and only authorised by BeeBEEP's announcer key.
  if( isVenueBlocked( fact.senderKey ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a venue's announcement dropped -- the venue is blocked";
    return;
  }
  if( !m_userManager.localUser().preferences().participatesInDefaultChat() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a venue's announcement dropped -- local participatesInDefaultChat is off";
    return;
  }
  // **Its expiry judged only on a trusted clock**: wrong, it would refuse every venue or keep a revoked one; untrusted,
  // the row is marked unchecked.
  const bool clock_trusted = !m_clockGuard.isClamped() && !m_clockGuard.looksWrong();
  if( clock_trusted )
  {
    const qint64 now_secs = m_clockGuard.nowUtc().toSecsSinceEpoch();
    if( qint64( fact.expiryAtSecs ) <= now_secs || qint64( fact.expiryAtSecs ) > now_secs + c_maxAuthorisationSecs )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a venue's announcement dropped -- its authorisation ends" << ( qint64( fact.expiryAtSecs ) - now_secs ) << "s from now, outside (0, 90 days]";
      return;
    }
  }
  const QString text = TextRules::cleanMultiLine( fact.text, static_cast<int>( CompactMeshRouter::c_maxCarriedEnvelopeSize ) );
  if( text.isEmpty() )
    return;
  if( !m_inbox.contains( fact.messageUuid ) && !m_defaultChatPace.trySpend( ID_PUBLIC_SENDER, false ) )
  {
    m_networkStats.noteDefaultChatPaceDropped();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a venue's announcement dropped -- over the room's pace";
    return;
  }

  ChatMessagePublicSender venue;
  venue.kind = ChatMessagePublicSender::Kind::Venue;
  venue.name = TextRules::cleanName( fact.senderName );
  venue.key = fact.senderKey;
  venue.authorisationSerial = fact.serial;
  venue.authorisationExpiryAtSecs = fact.expiryAtSecs;
  venue.authorisationTimeUnchecked = !clock_trusted;

  const QDateTime written_at = QDateTime::fromSecsSinceEpoch( fact.sentAtSecs, QTimeZone::UTC );
  ChatMessage chat_message;
  chat_message.setMessageUuid( fact.messageUuid );
  chat_message.setOverMesh( true );
  chat_message.setGroupId( ID_DEFAULT_CHAT );
  chat_message.setSenderId( ID_PUBLIC_SENDER );
  chat_message.setText( text );
  chat_message.setPublicSender( venue );
  chat_message.setTimestamp( m_chatMessagePlacement.placeReceived( ID_DEFAULT_CHAT, m_clockGuard.now(), written_at, written_at ) );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a venue's announcement, serial" << fact.serial << ( clock_trusted ? "" : "(its time unchecked)" ) << "with" << fact.hopsLeft << "hop(s) left";
  acceptReceivedChatMessage( chat_message );
}

QList<QPair<QByteArray, QString>> Core::blockedVenueEntries() const
{
  QList<QPair<QByteArray, QString>> entries;
  if( !mp_settings )
    return entries;
  for( const QString& word : mp_settings->value( QLatin1String( c_blockedVenuesSettingsKey ) ).toStringList() )
  {
    // The key's base64 holds no space: the name, which may, follows the first one.
    const qsizetype space = word.indexOf( QLatin1Char( ' ' ) );
    const QByteArray::FromBase64Result key = QByteArray::fromBase64Encoding( word.left( space ).toLatin1(), QByteArray::AbortOnBase64DecodingErrors );
    if( !key || key.decoded.size() != ChatMessagePublicSender::c_keySize )
      continue;
    if( std::any_of( entries.cbegin(), entries.cend(), [ &key ]( const auto& entry ) { return entry.first == key.decoded; } ) )
      continue;
    entries.append( { key.decoded, space < 0 ? QString() : word.mid( space + 1 ) } );
  }
  return entries;
}

QList<QByteArray> Core::blockedVenues() const
{
  QList<QByteArray> keys;
  for( const auto& entry : blockedVenueEntries() )
    keys.append( entry.first );
  return keys;
}

QString Core::blockedVenueName( const QByteArray& venue_key ) const
{
  for( const auto& entry : blockedVenueEntries() )
    if( entry.first == venue_key )
      return entry.second;
  return QString();
}

bool Core::isVenueBlocked( const QByteArray& venue_key ) const
{
  return blockedVenues().contains( venue_key );
}

bool Core::blockVenue( const QByteArray& venue_key, const QString& name )
{
  if( venue_key.size() != ChatMessagePublicSender::c_keySize )
    return false;
  QList<QPair<QByteArray, QString>> entries = blockedVenueEntries();
  if( std::none_of( entries.cbegin(), entries.cend(), [ &venue_key ]( const auto& entry ) { return entry.first == venue_key; } ) )
  {
    entries.append( { venue_key, TextRules::cleanName( name ) } );
    saveBlockedVenues( entries );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "blocks a venue over Bluetooth:" << entries.size() << "blocked";
    emit bluetoothAlwaysOnSettingsChanged();
  }
  return true;
}

bool Core::unblockVenue( const QByteArray& venue_key )
{
  QList<QPair<QByteArray, QString>> entries = blockedVenueEntries();
  const auto removed = std::remove_if( entries.begin(), entries.end(), [ &venue_key ]( const auto& entry ) { return entry.first == venue_key; } );
  if( removed == entries.end() )
    return false;
  entries.erase( removed, entries.end() );
  saveBlockedVenues( entries );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "unblocks a venue over Bluetooth:" << entries.size() << "blocked";
  emit bluetoothAlwaysOnSettingsChanged();
  return true;
}

void Core::saveBlockedVenues( const QList<QPair<QByteArray, QString>>& entries )
{
  if( !mp_settings )
    return;
  if( entries.isEmpty() )
  {
    mp_settings->remove( QLatin1String( c_blockedVenuesSettingsKey ) ); // nothing kept for nobody
    return;
  }
  QStringList words;
  for( const auto& entry : entries )
    words.append( entry.second.isEmpty() ? QString::fromLatin1( entry.first.toBase64() ) : QString::fromLatin1( entry.first.toBase64() ) + QLatin1Char( ' ' ) + entry.second );
  mp_settings->setValue( QLatin1String( c_blockedVenuesSettingsKey ), words );
}

void Core::hidePublicSender( const QByteArray& sender_key )
{
  if( sender_key.size() != ChatMessagePublicSender::c_keySize || m_hiddenPublicSenders.contains( sender_key ) )
    return;
  m_hiddenPublicSenders.insert( sender_key );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "hides a stranger over Bluetooth until they change key:" << m_hiddenPublicSenders.size() << "hidden";
}

void Core::receiveMeshAck( const CompactInbox::Fact& fact )
{
  const User recipient = m_userManager.findUserByUuid( fact.user );
  const CompactPairKeys* keys = compactPairKeysFor( recipient );
  if( keys == nullptr )
    return;

  (void)m_compactOutbox.acknowledge( fact.user, fact.messageIds );
  for( const quint32 message_id : fact.messageIds )
  {
    const QUuid message_uuid = CompactMessageUuid::fromLocal( *keys, message_id );
    if( !applyDeliveryAck( recipient.id(), message_uuid, false ) )
      continue; // not ours, or Delivered already by another way or an earlier ack
    m_meshStats.countTextDelivered();
    emit meshDelivered( message_uuid, recipient.id() );
  }
}

void Core::sendDueMeshAcks( qint64 now_msecs )
{
  const QList<CompactAckQueue::Ack> acks = m_compactAckQueue.takeDue( now_msecs );
  for( const CompactAckQueue::Ack& ack : acks )
  {
    const CompactPairKeys* keys = compactPairKeysFor( m_userManager.findUserByUuid( ack.user ) );
    if( keys == nullptr )
      continue; // removed or re-keyed meanwhile: an ack they could not open

    if( !sendSealedOverMesh( *keys, static_cast<quint8>( CompactContentKind::Ack ), CompactAckPayload( ack.messageIds ).toByteArray() ) )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "mesh: cannot seal an ack of" << ack.messageIds.size() << "id(s) to" << qPrintable( ack.user.toString( QUuid::WithoutBraces ) );
  }
}

SmartMeshRoute::Way Core::meshWayFor( const User& user, bool nearby_dial_failed ) const
{
  SmartMeshRoute::Recipient recipient;
  recipient.hasLinkOrRelay = user.status() == User::Online || announcedRelayHopFor( user.id() ) != ID_INVALID;
  recipient.hasMeshClaim = m_leases.hasMeshClaim( user.privateUuid() );
  recipient.hasNearbyClaim = m_leases.hasNearbyClaim( user.privateUuid() );
  recipient.nearbyDialFailed = nearby_dial_failed;
  return SmartMeshRoute::choose( recipient );
}

bool Core::isCarriedByMesh( const ChatMessage& message, VNumber recipient_id ) const
{
  SmartMeshRoute::Text text;
  text.isPrivateToRecipient = message.senderId() == ID_LOCAL_USER && message.groupId() == recipient_id && message.recipients() == VNumberSet{ recipient_id };
  text.isPlainText = !message.hasAttachment() && !message.isPoll() && !message.isInvitation() && !message.isInvitationAnswer() && !message.isPluginInvitation()
                     && !message.isPluginInvitationAnswer() && !message.isPluginMissedAttempt() && !message.isSystemLine() && !message.isDeleted();
  text.hasCompactId = message.compactId().has_value();
  text.utf8Bytes = message.text().toUtf8().size();
  return SmartMeshRoute::carries( text );
}

void Core::wakeMeshOutbox( const User& user, bool nearby_dial_failed )
{
  if( !user.isValid() || user.isLocal() || isUserBlocked( user.privateUuid() ) || user.isE2eKeyChangeUnconfirmed()
      || meshWayFor( user, nearby_dial_failed ) != SmartMeshRoute::Way::Mesh )
    return; // an unconfirmed key change: the texts wait as the outbox's do (isHeldForKeyChange())
  const CompactPairKeys* keys = compactPairKeysFor( user );
  if( keys == nullptr )
    return;

  // The texts still owed to them, which the mesh carries: into the outbox
  // (the same id twice keeps the first); what left it acknowledged by
  // another way, or given up, is let go.
  const qint64 now_msecs = m_monotonicClock.elapsed();
  QSet<quint32> owed_ids;
  QSet<quint32>& given_up_ids = m_meshGivenUpIds[ user.privateUuid() ];
  for( const ChatMessage& message : std::as_const( m_pendingDeliveryAcks ) )
  {
    const ReceiptState state = message.recipientState( user.id() );
    if( ( state != ReceiptState::Pending && state != ReceiptState::Sent ) || !isCarriedByMesh( message, user.id() ) )
      continue;
    const quint32 message_id = *message.compactId();
    owed_ids.insert( message_id );
    if( given_up_ids.contains( message_id ) )
      continue;
    m_compactOutbox.add( user.privateUuid(), message_id, static_cast<quint8>( CompactContentKind::Text ), compactTextContent( message ), now_msecs );
  }
  given_up_ids.intersect( owed_ids );
  QList<quint32> no_longer_owed;
  for( const quint32 message_id : m_compactOutbox.messageIdsFor( user.privateUuid() ) )
  {
    if( !owed_ids.contains( message_id ) )
      no_longer_owed.append( message_id );
  }
  (void)m_compactOutbox.acknowledge( user.privateUuid(), no_longer_owed );

  const CompactOutbox::Due due = m_compactOutbox.due( user.privateUuid(), now_msecs );
  for( const CompactOutbox::Entry& entry : due.givenUp )
  {
    given_up_ids.insert( entry.messageId );
    m_meshStats.countTextGivenUp();
  }
  if( !due.givenUp.isEmpty() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: gave up" << due.givenUp.size() << "text(s) to user id" << user.id() << "after" << m_meshConfig.meshOutboxAttempts
                       << "attempt(s) or" << m_meshConfig.meshOutboxSecs << "s -- they wait for a link";
  for( const CompactOutbox::Entry& entry : due.send )
  {
    if( sendSealedOverMesh( *keys, entry.contentKind, entry.content ) )
      m_meshStats.countTextSent();
  }
  if( given_up_ids.isEmpty() )
    m_meshGivenUpIds.remove( user.privateUuid() );
  if( !due.send.isEmpty() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh:" << due.send.size() << "text(s) sent to user id" << user.id() << "in the compact form";
}

bool Core::sendSealedOverMesh( const CompactPairKeys& keys, quint8 content_kind, const QByteArray& content )
{
  // **Deliberately padded**: every packet the mesh's full size, so the air does not say how long a text is, nor how many
  // ids an ack holds. The padding is inside the ciphertext, which every reader ignores past its last field.
  bool ok = false;
  const QList<QByteArray> packets = CompactPaddedSeal::packets( keys, content_kind, content, CompactMeshRouter::c_maxEnvelopeSize, CompactMeshRouter::c_maxPieces, &ok );
  if( !ok )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "mesh: cannot seal or cut a content of" << content.size() << "bytes";
    return false;
  }
  for( const QByteArray& packet : packets )
    emit meshEnvelopeSendRequested( packet, m_meshConfig.meshHopLimit );
  return true;
}

QByteArray Core::compactTextContent( const ChatMessage& message )
{
  return CompactTextPayload( message.compactId().value_or( 0 ), static_cast<quint32>( message.timestamp().toSecsSinceEpoch() ), message.text() ).toByteArray();
}

bool Core::sendNewTextOverMesh( const ChatMessage& message, bool forced )
{
  const User user = m_userManager.findUser( message.groupId() );
  if( !user.isValid() || user.isLocal() || isUserBlocked( user.privateUuid() ) || !isCarriedByMesh( message, user.id() ) )
    return false;
  if( isHeldForKeyChange( user.id(), Message( Message::Type::ChatMessage ) ) )
    return false; // waits for the person's confirmation, as the outbox's copy does
  if( !forced && meshWayFor( user, false ) != SmartMeshRoute::Way::Mesh )
    return false;
  const CompactPairKeys* keys = compactPairKeysFor( user );
  if( keys == nullptr )
    return false;

  // Alone: what waits for them already goes at their next hearing, not with every new text.
  const qint64 now_msecs = m_monotonicClock.elapsed();
  m_compactOutbox.add( user.privateUuid(), *message.compactId(), static_cast<quint8>( CompactContentKind::Text ), compactTextContent( message ), now_msecs );
  const std::optional<CompactOutbox::Entry> entry = m_compactOutbox.attempt( user.privateUuid(), *message.compactId(), now_msecs );
  if( !entry.has_value() || !sendSealedOverMesh( *keys, entry->contentKind, entry->content ) )
    return false;
  m_meshStats.countTextSent();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a text sent to user id" << user.id() << "in the compact form";
  return true;
}

SmartMeshBeep::Facts Core::meshBeepFacts() const
{
  SmartMeshBeep::Facts facts;
  facts.takesPart = m_userManager.localUser().preferences().participatesInDefaultChat();
  facts.onTheAir = m_bluetoothAlwaysOn;
  facts.someoneOnlyOverMesh = hasAnyoneOnlyOverMesh();
  facts.meshOnlyLinkUp = m_meshStats.links().meshOnly > 0;
  return facts;
}

bool Core::hasAnyoneOnlyOverMesh() const
{
  for( const QUuid& uuid : m_leases.uuids() )
  {
    const User user = m_userManager.findUserByUuid( uuid );
    if( user.isValid() && isReachableOnlyOverMesh( user.id() ) )
      return true;
  }
  return false;
}

void Core::floodBeepOverMesh( const ChatMessage& message )
{
  if( mp_signingIdentity == nullptr || message.hasAttachment() || message.isPoll() || message.isCode() || message.text().isEmpty() )
    return;
  if( !TextRules::isMeshBeepTextWithinLimit( message.text() ) )
  {
    // Taken while nothing could go over the mesh. **Never cut**: under one uuid, whoever got the short text first would keep it.
    if( m_bluetoothAlwaysOn )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a beep of" << TextRules::utf8Size( message.text() ) << "bytes is not flooded, at most" << TextRules::c_maxMeshBeepUtf8Bytes
                         << "-- it went over the links only";
    return;
  }

  const SmartMeshBeep::Facts facts = meshBeepFacts();
  if( !SmartMeshBeep::canMatter( facts ) )
    return; // nobody the mesh would reach that the LAN does not
  if( !m_meshBeep.admit( facts, m_monotonicClock.elapsed() ) )
  {
    m_meshStats.countBeepHeldBack();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a beep held back -- over" << m_meshConfig.meshBeepBurst << "every" << m_meshConfig.meshBeepRefillSecs << "s; it went to the LAN only";
    return;
  }

  const QByteArray envelope = publicBeepEnvelope( message.messageUuid(), static_cast<quint32>( message.timestamp().toSecsSinceEpoch() ), message.text(), false );
  if( envelope.isEmpty() )
    return; // said by publicBeepEnvelope()
  emit meshEnvelopeSendRequested( envelope, m_meshConfig.meshPublicBeepHopLimit );
  m_meshStats.countBeepSent();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a public beep flooded," << envelope.size() << "bytes";
}

QByteArray Core::publicBeepEnvelope( const QUuid& message_uuid, quint32 written_at_secs, const QString& text, bool urgent )
{
  if( mp_bluetoothSessionKey == nullptr )
  {
    bool key_ok = false;
    SigningIdentity session_key = SigningIdentity::fresh( &key_ok );
    if( !key_ok )
      return {}; // logged by SigningIdentity
    mp_bluetoothSessionKey = std::make_unique<SigningIdentity>( std::move( session_key ) );
  }

  const QString name = TextRules::truncateAtByte( m_userManager.localUser().profile().displayName(), static_cast<int>( CompactBeepPayload::c_maxNameBytes ) );
  CompactBeepPayload beep( message_uuid, written_at_secs, text, name );
  addMeshBeepSlots( beep, mp_bluetoothSessionKey->publicKey() );
  CompactPublicPayload packet( urgent ? CompactEnvelopeKind::PublicUrgent : CompactEnvelopeKind::Public, static_cast<quint32>( m_clockGuard.nowUtc().toSecsSinceEpoch() ),
                               static_cast<quint8>( CompactContentKind::Beep ), beep.toByteArray() );
  const QByteArray envelope = packet.sign( *mp_bluetoothSessionKey ) ? packet.toByteArray() : QByteArray();
  if( envelope.isEmpty() || envelope.size() > CompactMeshRouter::maxWrittenSizeOf( compactEnvelopeKindByteOf( envelope ) ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "mesh: cannot write a public beep of" << TextRules::utf8Size( text ) << "bytes, a name of" << TextRules::utf8Size( name ) << "--" << envelope.size() << "bytes";
    return {};
  }
  return envelope;
}

#if !defined( QT_NO_DEBUG )
QUuid Core::sendDebugCallForHelp( const QString& text )
{
  if( text.isEmpty() || !TextRules::isMeshBeepTextWithinLimit( text ) )
    return QUuid();
  const QUuid uuid = QUuid::createUuid();
  const QByteArray envelope = publicBeepEnvelope( uuid, static_cast<quint32>( m_clockGuard.nowUtc().toSecsSinceEpoch() ), text, true );
  if( envelope.isEmpty() )
    return QUuid();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a Debug call for help flooded," << envelope.size() << "bytes";
  emit meshEnvelopeSendRequested( envelope, m_meshConfig.meshSosHopLimit );
  return uuid;
}

QUuid Core::sendDebugPublicAnnouncement( const QString& venue_name, const QString& text, quint16 valid_secs, const QByteArray& venue_seed )
{
  if( text.isEmpty() || TextRules::utf8Size( text ) > CompactAnnouncementPayload::c_maxWrittenTextBytes
      || TextRules::utf8Size( venue_name ) > CompactAnnouncementPayload::c_maxNameBytes )
    return QUuid();
  // The run's venue unless a seed names one: the same key at every send, as a business's own would be.
  std::unique_ptr<SigningIdentity> given_venue;
  if( !venue_seed.isEmpty() )
  {
    bool seed_ok = false;
    SigningIdentity from_seed = SigningIdentity::fromSeed( venue_seed, &seed_ok );
    if( !seed_ok )
      return QUuid();
    given_venue = std::make_unique<SigningIdentity>( std::move( from_seed ) );
  }
  else if( mp_debugVenueKey == nullptr )
  {
    SigningIdentity fresh = SigningIdentity::fresh();
    if( !fresh.isValid() )
      return QUuid();
    mp_debugVenueKey = std::make_unique<SigningIdentity>( std::move( fresh ) );
  }
  const SigningIdentity& venue = given_venue ? *given_venue : *mp_debugVenueKey;

  const QUuid uuid = QUuid::createUuid();
  const qint64 now_secs = m_clockGuard.nowUtc().toSecsSinceEpoch();
  CompactAnnouncementPayload announcement( uuid, valid_secs, static_cast<quint8>( UserRole::AutomatedService ), venue_name, text );
  if( !announcement.authorise( AnnouncerKey::debugTestAnnouncer(), venue.publicKey(), static_cast<quint32>( now_secs + qint64( 30 ) * 24 * 3600 ), 1 ) )
    return QUuid();
  CompactPublicPayload packet( CompactEnvelopeKind::Public, static_cast<quint32>( now_secs ), static_cast<quint8>( CompactContentKind::Announcement ), announcement.toByteArray() );
  const QByteArray envelope = packet.sign( venue ) ? packet.toByteArray() : QByteArray();
  if( envelope.isEmpty() || envelope.size() > CompactMeshRouter::maxWrittenSizeOf( static_cast<quint8>( CompactEnvelopeKind::Public ) ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "mesh: cannot write a Debug announcement --" << envelope.size() << "bytes";
    return QUuid();
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a Debug venue's announcement flooded," << envelope.size() << "bytes";
  emit meshEnvelopeSendRequested( envelope, m_meshConfig.meshPublicHopLimit );
  return uuid;
}

QUuid Core::noteDebugPublicRow( const QString& kind, const QString& name, const QString& text, const QByteArray& key_seed )
{
  const bool venue = kind == QLatin1String( "venue" );
  const bool urgent = kind == QLatin1String( "sos" );
  if( !venue && !urgent && kind != QLatin1String( "person" ) )
    return QUuid();
  bool key_ok = false;
  const SigningIdentity writer = key_seed.isEmpty() ? SigningIdentity::fresh( &key_ok ) : SigningIdentity::fromSeed( key_seed, &key_ok );
  if( !key_ok )
    return QUuid();

  const QUuid uuid = QUuid::createUuid();
  const qint64 now_secs = m_clockGuard.nowUtc().toSecsSinceEpoch();
  QByteArray content;
  if( venue )
  {
    CompactAnnouncementPayload announcement( uuid, 3600, static_cast<quint8>( UserRole::AutomatedService ), name, text );
    if( !announcement.authorise( AnnouncerKey::debugTestAnnouncer(), writer.publicKey(), static_cast<quint32>( now_secs + qint64( 30 ) * 24 * 3600 ), 1 ) )
      return QUuid();
    content = announcement.toByteArray();
  }
  else
  {
    CompactBeepPayload beep( uuid, static_cast<quint32>( now_secs ), text, name );
    beep.fillUnusedSlots();
    content = beep.toByteArray();
  }
  CompactPublicPayload packet( urgent ? CompactEnvelopeKind::PublicUrgent : CompactEnvelopeKind::Public, static_cast<quint32>( now_secs ),
                               static_cast<quint8>( venue ? CompactContentKind::Announcement : CompactContentKind::Beep ), content );
  if( content.isEmpty() || !packet.sign( writer ) )
    return QUuid();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: a Debug" << qPrintable( kind ) << "row of the square noted with no radio";
  onMeshEnvelopeReceived( packet.toByteArray(), 1 );
  return uuid;
}
#endif

void Core::addMeshBeepSlots( CompactBeepPayload& beep, const QByteArray& session_public_key )
{
  // The presence's rule, whoever may recognise this device, its slots chosen as the beacon's -- but for those only met,
  // who would take a contact's slot in what every phone around carries.
  QList<SmartPresenceSlots::Candidate> candidates;
  QHash<QUuid, User> users;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.e2ePublicKey().isEmpty() || isUserBlocked( user.privateUuid() ) || !isAllowedToRecogniseMe( user ) || isOnlyMet( user ) )
      continue;
    candidates.append( SmartPresenceSlots::Candidate{ user.privateUuid(), m_outbox.countFor( user.id() ) > 0, user.isFavorite() } );
    users.insert( user.privateUuid(), user );
  }
  for( const QUuid& uuid : SmartPresenceSlots::choose( candidates, m_ownBluetoothPresenceRotation, static_cast<int>( CompactBeepPayload::c_slotCount ) ) )
  {
    const CompactPairKeys* keys = compactPairKeysFor( users.value( uuid ) );
    if( keys != nullptr )
      (void)beep.addRecipient( *keys, session_public_key ); // full only past c_slotCount, which choose() never gives
  }
  beep.fillUnusedSlots();
}

ChatMessage Core::sendChatMessageOverMesh( VNumber user_id, const QString& text )
{
  const User user = m_userManager.findUser( user_id );
  if( compactPairKeysFor( user ) == nullptr )
    return ChatMessage();
  const ChatMessage message = sendChatMessage( user_id, text );
  if( !message.isValid() || !isCarriedByMesh( message, user_id ) )
    return ChatMessage();
  if( meshWayFor( user, false ) == SmartMeshRoute::Way::Mesh )
    return message; // sent in the compact form already, by sendChatMessage() itself
  return sendNewTextOverMesh( message, true ) ? message : ChatMessage();
}
