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


#include "CompactInbox.h"
#include "CompactAckPayload.h"
#include "CompactAnnouncementPayload.h"
#include "CompactBeepPayload.h"
#include "CompactPublicPayload.h"
#include "CompactContentKind.h"
#include "CompactEnvelopeKind.h"
#include "CompactFragmentPayload.h"
#include "CompactMessageUuid.h"
#include "CompactPairKeysCache.h"
#include "CompactPresencePayload.h"
#include "CompactSealedPayload.h"
#include "CompactSignedPayload.h"
#include "CompactTaggedPayload.h"
#include "CompactTextPayload.h"

#include <QSet>

namespace
{

/** The size of both pinned keys a contact carries. */
constexpr qsizetype c_keySize = 32;

[[nodiscard]] constexpr quint8 kindByte( CompactContentKind kind ) noexcept
{
  return static_cast<quint8>( kind );
}

} // anonymous namespace

CompactInbox::CompactInbox( CompactPairKeysCache& keys, const QByteArray& local_signing_key, int max_pieces )
 : m_keys( keys ),
   m_localId( CompactShortId::fromSigningKey( local_signing_key ) ),
   m_reassembler( max_pieces )
{
}

bool CompactInbox::setContact( const Contact& contact )
{
  if( contact.user.isNull() || contact.identityKey.size() != c_keySize || contact.signingKey.size() != c_keySize )
    return false;

  removeContact( contact.user );
  m_contacts.insert( contact.user, contact );
  m_usersBySigningId[ CompactShortId::fromSigningKey( contact.signingKey ) ].append( contact.user );
  return true;
}

int CompactInbox::replaceContacts( const QList<Contact>& contacts )
{
  QSet<QUuid> wanted;
  int refused = 0;
  for( const Contact& contact : contacts )
  {
    const auto it = m_contacts.constFind( contact.user );
    const bool unchanged = it != m_contacts.cend() && it->identityKey == contact.identityKey && it->signingKey == contact.signingKey;
    if( unchanged || setContact( contact ) )
      wanted.insert( contact.user );
    else
      ++refused;
  }

  const QList<QUuid> known = m_contacts.keys();
  for( const QUuid& user : known )
  {
    if( !wanted.contains( user ) )
      removeContact( user );
  }
  return refused;
}

void CompactInbox::setBlocked( const QList<Blocked>& blocked )
{
  QHash<QUuid, Blocked> wanted;
  for( const Blocked& person : blocked )
  {
    if( !person.user.isNull() && person.identityKey.size() == c_keySize && !m_contacts.contains( person.user ) )
      wanted.insert( person.user, person );
  }

  for( auto it = m_blocked.cbegin(); it != m_blocked.cend(); ++it )
  {
    if( !wanted.contains( it.key() ) && !m_contacts.contains( it.key() ) )
      m_keys.forget( it.key() );
  }
  m_blocked = wanted;
}

void CompactInbox::setPublicListening( const PublicListening& listening )
{
  m_publicListening = listening;
}

void CompactInbox::setReassemblyLimits( qint64 hold_msecs, int max_groups ) noexcept
{
  m_reassembler.setLimits( hold_msecs, max_groups );
}

void CompactInbox::removeContact( const QUuid& user )
{
  const auto it = m_contacts.constFind( user );
  if( it == m_contacts.cend() )
    return;

  const CompactShortId signing_id = CompactShortId::fromSigningKey( it->signingKey );
  QList<QUuid>& users = m_usersBySigningId[ signing_id ];
  users.removeAll( user );
  if( users.isEmpty() )
    m_usersBySigningId.remove( signing_id );

  m_contacts.erase( it );
  m_lastPresenceSlot.remove( user );
  m_keys.forget( user );
}

std::optional<CompactInbox::Fact> CompactInbox::receive( const QByteArray& envelope, int hops_left, qint64 now_msecs )
{
  bool ok = false;
  if( compactEnvelopeKindOf( envelope, &ok ) != CompactEnvelopeKind::Fragment || !ok )
    return receiveWhole( envelope, hops_left );

  const CompactFragmentPayload piece = CompactFragmentPayload::fromByteArray( envelope, &ok );
  if( !ok )
    return std::nullopt;
  // No source: over a mesh the pieces of one message may come over different links.
  const QByteArray whole = m_reassembler.add( QByteArray(), piece, now_msecs );
  if( whole.isEmpty() )
    return std::nullopt;
  // A public envelope is written whole, so that every relay sees what it is: in pieces, it was not written by the rules.
  const quint8 whole_kind = compactEnvelopeKindByteOf( whole );
  if( whole_kind == static_cast<quint8>( CompactEnvelopeKind::Public ) || whole_kind == static_cast<quint8>( CompactEnvelopeKind::PublicUrgent ) )
    return std::nullopt;
  return receiveWhole( whole, hops_left );
}

void CompactInbox::expire( qint64 now_msecs )
{
  m_reassembler.expire( now_msecs );
}

std::optional<CompactInbox::Fact> CompactInbox::receiveWhole( const QByteArray& envelope, int hops_left )
{
  bool ok = false;
  const CompactEnvelopeKind kind = compactEnvelopeKindOf( envelope, &ok );
  const bool is_public = ok && ( kind == CompactEnvelopeKind::Public || kind == CompactEnvelopeKind::PublicUrgent );
  if( m_contacts.isEmpty() && !is_public )
    return std::nullopt;

  switch( kind )
  {
  case CompactEnvelopeKind::Sealed:
  {
    const CompactSealedPayload sealed = CompactSealedPayload::fromByteArray( envelope, &ok );
    return ok ? receiveSealed( sealed, hops_left ) : std::nullopt;
  }
  case CompactEnvelopeKind::Signed:
  {
    const CompactSignedPayload signed_payload = CompactSignedPayload::fromByteArray( envelope, &ok );
    return ok ? receiveSigned( signed_payload, hops_left ) : std::nullopt;
  }
  case CompactEnvelopeKind::Tagged:
  {
    const CompactTaggedPayload tagged = CompactTaggedPayload::fromByteArray( envelope, &ok );
    return ok ? receiveTagged( tagged, hops_left ) : std::nullopt;
  }
  case CompactEnvelopeKind::Fragment: // a whole made of pieces is never itself a piece
  case CompactEnvelopeKind::LinkPresence: // for BluetoothManager, never a message
  case CompactEnvelopeKind::LinkSquareHave: // the router's, never a message
  case CompactEnvelopeKind::Public:
  case CompactEnvelopeKind::PublicUrgent:
  {
    const CompactPublicPayload public_payload = CompactPublicPayload::fromByteArray( envelope, &ok );
    return ok ? receivePublic( public_payload, hops_left ) : std::nullopt;
  }
  case CompactEnvelopeKind::NumCompactEnvelopeKinds:
  case CompactEnvelopeKind::NumUrgentCompactEnvelopeKinds:
    break;
  }
  return std::nullopt; // an unknown kind (ok false) lands here too: a newer build's
}

std::optional<CompactInbox::Fact> CompactInbox::receiveSealed( const CompactSealedPayload& sealed, int hops_left )
{
  for( const Contact& contact : std::as_const( m_contacts ) )
  {
    const CompactPairKeys* keys = m_keys.keysFor( contact.user, contact.identityKey );
    if( keys == nullptr || !sealed.isFromPeer( *keys ) )
      continue;
    quint8 content_kind = 0;
    QByteArray content;
    if( !sealed.open( *keys, content_kind, content ) )
      continue; // a false match of the 4-byte tag: another contact may still open it
    if( content_kind != kindByte( CompactContentKind::Text ) && content_kind != kindByte( CompactContentKind::Ack ) )
      return std::nullopt;
    return factOf( contact, content_kind, content, hops_left );
  }
  return std::nullopt;
}

std::optional<CompactInbox::Fact> CompactInbox::receiveSigned( const CompactSignedPayload& signed_payload, int hops_left )
{
  const quint8 content_kind = signed_payload.contentKind();
  const bool addressed = content_kind == kindByte( CompactContentKind::Text ) || content_kind == kindByte( CompactContentKind::Ack );
  const bool to_everybody = content_kind == kindByte( CompactContentKind::Beep ) || content_kind == kindByte( CompactContentKind::Presence );
  if( !addressed && !to_everybody )
    return std::nullopt;
  if( !( signed_payload.to() == ( addressed ? m_localId : CompactShortId() ) ) )
    return std::nullopt;

  const QList<QUuid> candidates = m_usersBySigningId.value( signed_payload.from() );
  for( const QUuid& user : candidates )
  {
    const auto contact = m_contacts.constFind( user );
    if( contact != m_contacts.cend() && signed_payload.verify( contact->signingKey ) )
      return factOf( *contact, content_kind, signed_payload.content(), hops_left );
  }
  return std::nullopt;
}

std::optional<CompactInbox::Fact> CompactInbox::receiveTagged( const CompactTaggedPayload& tagged, int hops_left )
{
  if( tagged.contentKind() != kindByte( CompactContentKind::Presence ) )
    return std::nullopt;

  for( const Contact& contact : std::as_const( m_contacts ) )
  {
    const CompactPairKeys* keys = m_keys.keysFor( contact.user, contact.identityKey );
    if( keys != nullptr && tagged.isFromPeer( *keys ) )
      return factOf( contact, tagged.contentKind(), tagged.content(), hops_left );
  }
  return std::nullopt;
}

std::optional<CompactInbox::Fact> CompactInbox::receivePublic( const CompactPublicPayload& public_payload, int hops_left )
{
  // A call for help is a beep; an announcement is never urgent. Any other content is a newer build's: not ours to show.
  if( public_payload.contentKind() == kindByte( CompactContentKind::Beep ) )
    return receivePublicBeep( public_payload, hops_left );
  if( public_payload.contentKind() == kindByte( CompactContentKind::Announcement ) && !public_payload.isUrgent() )
    return receiveAnnouncement( public_payload, hops_left );
  return std::nullopt;
}

std::optional<CompactInbox::Fact> CompactInbox::receivePublicBeep( const CompactPublicPayload& public_payload, int hops_left )
{
  bool ok = false;
  const CompactBeepPayload beep = CompactBeepPayload::fromByteArray( public_payload.content(), &ok );
  if( !ok || beep.messageUuid().isNull() )
    return std::nullopt;

  // **The slots before the signature**: one HMAC a contact is cheaper than a verification, and a stranger's beep
  // is dropped unverified while strangers are not heard.
  QUuid writer;
  for( const Contact& contact : std::as_const( m_contacts ) )
  {
    const CompactPairKeys* keys = m_keys.keysFor( contact.user, contact.identityKey );
    if( keys != nullptr && beep.isFromPeer( *keys, public_payload.publicKey() ) )
    {
      writer = contact.user;
      break;
    }
  }
  // Before anything of a stranger's: a blocked person's beep is nobody's to show. Their call for help stays, as a stranger's.
  if( writer.isNull() && !public_payload.isUrgent() && isFromBlocked( beep, public_payload.publicKey() ) )
    return std::nullopt;
  // A stranger's call for help is heard whatever hearsStrangers says: only an administrator's hearsSos stops it.
  if( writer.isNull() && !( public_payload.isUrgent() ? m_publicListening.hearsSos : m_publicListening.hearsStrangers ) )
    return std::nullopt;
  if( !public_payload.verify() )
    return std::nullopt;

  Fact fact;
  fact.kind = Fact::Kind::PublicBeep;
  fact.user = writer;
  fact.hopsLeft = hops_left;
  fact.messageUuid = beep.messageUuid();
  fact.sentAtSecs = public_payload.sentAtSecs();
  fact.text = beep.text();
  fact.isUrgent = public_payload.isUrgent();
  fact.senderKey = public_payload.publicKey();
  fact.senderName = beep.name();
  return fact;
}

bool CompactInbox::isFromBlocked( const CompactBeepPayload& beep, const QByteArray& sender_key )
{
  for( const Blocked& person : std::as_const( m_blocked ) )
  {
    const CompactPairKeys* keys = m_keys.keysFor( person.user, person.identityKey );
    if( keys != nullptr && beep.isFromPeer( *keys, sender_key ) )
      return true;
  }
  return false;
}

std::optional<CompactInbox::Fact> CompactInbox::receiveAnnouncement( const CompactPublicPayload& public_payload, int hops_left )
{
  if( !m_publicListening.hearsVenues || m_publicListening.announcerKey.isEmpty() )
    return std::nullopt;
  bool ok = false;
  const CompactAnnouncementPayload announcement = CompactAnnouncementPayload::fromByteArray( public_payload.content(), &ok );
  if( !ok || announcement.uuid().isNull() )
    return std::nullopt;
  if( !announcement.isAuthorisedBy( m_publicListening.announcerKey, public_payload.publicKey() ) || !public_payload.verify() )
    return std::nullopt;

  Fact fact;
  fact.kind = Fact::Kind::Announcement;
  fact.hopsLeft = hops_left;
  fact.messageUuid = announcement.uuid();
  fact.sentAtSecs = public_payload.sentAtSecs();
  fact.text = announcement.text();
  fact.senderKey = public_payload.publicKey();
  fact.senderName = announcement.name();
  fact.validSecs = announcement.validSecs();
  fact.role = announcement.role();
  fact.expiryAtSecs = announcement.expiryAtSecs();
  fact.serial = announcement.serial();
  return fact;
}

std::optional<CompactInbox::Fact> CompactInbox::factOf( const Contact& contact, quint8 content_kind, const QByteArray& content, int hops_left )
{
  Fact fact;
  fact.user = contact.user;
  fact.hopsLeft = hops_left;
  bool ok = false;

  switch( static_cast<CompactContentKind>( content_kind ) )
  {
  case CompactContentKind::Text:
  {
    const CompactTextPayload text = CompactTextPayload::fromByteArray( content, &ok );
    if( !ok )
      return std::nullopt;
    // A private text's uuid comes from the pair's K_uuid, whichever envelope carried it: its sender derived the same at compose.
    const CompactPairKeys* keys = m_keys.keysFor( contact.user, contact.identityKey );
    if( keys == nullptr )
      return std::nullopt;
    fact.kind = Fact::Kind::Text;
    fact.messageId = text.messageId();
    fact.messageUuid = CompactMessageUuid::fromPeer( *keys, text.messageId() );
    fact.sentAtSecs = text.sentAtSecs();
    fact.text = text.text();
    return fact;
  }
  case CompactContentKind::Beep:
  {
    const CompactBeepPayload beep = CompactBeepPayload::fromByteArray( content, &ok );
    if( !ok || beep.messageUuid().isNull() )
      return std::nullopt;
    fact.kind = Fact::Kind::Beep;
    fact.messageUuid = beep.messageUuid();
    fact.sentAtSecs = beep.sentAtSecs();
    fact.text = beep.text();
    return fact;
  }
  case CompactContentKind::Ack:
  {
    const CompactAckPayload ack = CompactAckPayload::fromByteArray( content, &ok );
    if( !ok || ack.messageIds().isEmpty() )
      return std::nullopt;
    fact.kind = Fact::Kind::Ack;
    fact.messageIds = ack.messageIds();
    return fact;
  }
  case CompactContentKind::Presence:
  {
    const CompactPresencePayload presence = CompactPresencePayload::fromByteArray( content, &ok );
    if( !ok )
      return std::nullopt;
    const auto last = m_lastPresenceSlot.constFind( contact.user );
    if( last != m_lastPresenceSlot.cend() && presence.counter() < *last )
      return std::nullopt; // an older presence replayed: stale
    m_lastPresenceSlot.insert( contact.user, presence.counter() );
    fact.kind = Fact::Kind::Presence;
    fact.timeSlot = presence.counter();
    fact.validityMinutes = presence.validityMinutes();
    fact.beaconId = presence.beaconId();
    if( presence.hopLimit().has_value() )
      fact.presenceHopLimit = *presence.hopLimit();
    return fact;
  }
  case CompactContentKind::Announcement: // only ever in a Public envelope: a contact's envelope never carries one
  case CompactContentKind::NumCompactContentKinds:
    break;
  }
  return std::nullopt; // a newer build's content
}
