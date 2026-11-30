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


#include "CompactMeshRouter.h"
#include "CompactContentKind.h"
#include "CompactEnvelopeKind.h"
#include "CompactPublicPayload.h"
#include "CompactSquareHavePayload.h"

#include <QCryptographicHash>
#include <QtEndian>
#include <QHash>

#include <algorithm>

namespace
{

/** The size of a deduplication key. */
constexpr qsizetype c_seenKeySize = 8;

/** An envelope is at least its version and kind bytes. */
constexpr qsizetype c_minEnvelopeSize = 2;

/** The ingress link of this node's own packets, beside the caller's ids. */
constexpr int c_ownLink = -1;

[[nodiscard]] QByteArray frameOf( int hops_left, const QByteArray& envelope )
{
  QByteArray frame;
  frame.reserve( 1 + envelope.size() );
  frame.append( static_cast<char>( hops_left ) );
  frame.append( envelope );
  return frame;
}

[[nodiscard]] bool canTravel( const QByteArray& envelope ) noexcept
{
  return envelope.size() >= c_minEnvelopeSize && envelope.size() <= CompactMeshRouter::c_maxCarriedEnvelopeSize;
}

} // anonymous namespace

CompactMeshRouter::CompactMeshRouter( const MeshConfig& config )
 : m_config( config ),
   m_seenFilter( seenMsecs() )
{
  m_store.setLimits( m_config.meshStoreBytes, m_config.meshStoreLinkPercent );
  m_squareStore.setLimits( m_config.meshPublicStoreBytes, m_config.meshStoreLinkPercent );
}

void CompactMeshRouter::setConfig( const MeshConfig& config )
{
  m_config = config;
  m_seenFilter.setWindowMsecs( seenMsecs() );
  m_store.setLimits( m_config.meshStoreBytes, m_config.meshStoreLinkPercent );
  m_squareStore.setLimits( m_config.meshPublicStoreBytes, m_config.meshStoreLinkPercent );
  for( ByteTokenBucket& bucket : m_linkBuckets )
    bucket.setLimits( m_config.meshLinkBytesBurst, m_config.meshLinkBytesPerSec );
}

bool CompactMeshRouter::isStoredKind( quint8 kind_byte ) noexcept
{
  if( isEphemeralCompactEnvelopeKind( kind_byte ) )
    return false; // worthless to a link that comes later, known to this build or not
  if( !isValidCompactEnvelopeKind( kind_byte ) )
    return true; // a later build's kind, outside the ephemeral range: carried for the links that come later
  // **Every kind this build knows has its verdict here, and no default**: a kind added without one is a warning.
  switch( static_cast<CompactEnvelopeKind>( kind_byte ) )
  {
  case CompactEnvelopeKind::Sealed:   return true;  // a text or an ack to one person, who may come later
  case CompactEnvelopeKind::Fragment: return true;  // a piece of one: a relay cannot tell whose
  case CompactEnvelopeKind::Signed:   return false; // a beep or a presence: flooded fresh
  case CompactEnvelopeKind::Tagged:   return false; // a presence: flooded fresh
  case CompactEnvelopeKind::LinkPresence: return false; // link-local, never routed
  case CompactEnvelopeKind::LinkSquareHave: return false; // link-local, never routed
  case CompactEnvelopeKind::Public:   return false; // to whoever hears it now: flooded fresh
  case CompactEnvelopeKind::PublicUrgent: return false; // ephemeral, as its range
  case CompactEnvelopeKind::NumCompactEnvelopeKinds:
  case CompactEnvelopeKind::NumUrgentCompactEnvelopeKinds:
    break;
  }
  return false;
}

qsizetype CompactMeshRouter::frameUnitsOf( const QByteArray& frame ) noexcept
{
  constexpr qsizetype c_unit = c_maxEnvelopeSize + 1; // a written frame: the envelope and its hop byte
  return std::max<qsizetype>( 1, ( frame.size() + c_unit - 1 ) / c_unit );
}

qsizetype CompactMeshRouter::pendingUnitsFrom( int link, bool public_only ) const noexcept
{
  qsizetype units = 0;
  for( const PendingRelay& relay : m_pending )
  {
    if( relay.ingressLink == link && ( !public_only || relay.isPublic ) )
      units += frameUnitsOf( relay.frame );
  }
  return units;
}

int CompactMeshRouter::hopLimitOf( const QByteArray& envelope ) const noexcept
{
  const int all = std::max( m_config.meshHopLimit, 0 );
  const quint8 kind = compactEnvelopeKindByteOf( envelope );
  if( kind == static_cast<quint8>( CompactEnvelopeKind::PublicUrgent ) )
    return std::clamp( m_config.meshSosHopLimit, 0, all );
  if( isPublicEphemeralCompactEnvelopeKind( kind ) )
    return std::clamp( m_config.meshPublicBeepHopLimit, 0, all ); // the square's, whatever a later build says there
  if( kind != static_cast<quint8>( CompactEnvelopeKind::Public ) )
    return all;
  // The content kind in clear at its fixed place: a person's beep, or anything else (a venue's, a later build's).
  const quint8 content_kind = envelope.size() >= CompactPublicPayload::c_overhead ? static_cast<quint8>( envelope.at( CompactPublicPayload::c_overhead - 1 ) ) : 0;
  if( content_kind == static_cast<quint8>( CompactContentKind::Beep ) )
    return std::clamp( m_config.meshPublicBeepHopLimit, 0, all );
  return std::clamp( m_config.meshPublicHopLimit, 0, all );
}

void CompactMeshRouter::setWallClockOffset( std::optional<qint64> offset_msecs ) noexcept
{
  m_wallClockOffsetMsecs = offset_msecs;
}

bool CompactMeshRouter::admitAnnouncement( const QByteArray& envelope, qint64 now_msecs )
{
  bool ok = false;
  const CompactPublicPayload packet = CompactPublicPayload::fromByteArray( envelope, &ok );
  if( !ok || !packet.verify() )
  {
    ++m_stats.droppedForged;
    return false;
  }
  const qint64 cost = std::max( m_config.publicAnnouncementRefillSecs, 1 );
  const qint64 burst = cost * std::max( m_config.publicAnnouncementBurst, 1 );
  auto it = m_venueBuckets.find( packet.publicKey() );
  if( it == m_venueBuckets.end() )
  {
    // The least recently heard goes, never the newcomer: a venue heard often keeps its spent bucket.
    while( !m_venueBuckets.isEmpty() && m_venueBuckets.size() >= std::max( m_config.publicAnnouncementSenders, 1 ) )
    {
      auto oldest = m_venueBuckets.begin();
      for( auto candidate = m_venueBuckets.begin(); candidate != m_venueBuckets.end(); ++candidate )
      {
        if( candidate->lastHeardMsecs < oldest->lastHeardMsecs )
          oldest = candidate;
      }
      m_venueBuckets.erase( oldest );
      ++m_stats.venueBucketsEvicted;
    }
    it = m_venueBuckets.insert( packet.publicKey(), VenueBucket{ ByteTokenBucket( burst, 1, now_msecs ), now_msecs } );
  }
  it->lastHeardMsecs = now_msecs;
  it->bucket.setLimits( burst, 1 );
  if( !it->bucket.tryTake( cost, now_msecs ) )
  {
    ++m_stats.droppedOverSenderRate;
    return false;
  }
  return true;
}

bool CompactMeshRouter::isStale( const QByteArray& envelope, qint64 now_msecs ) const noexcept
{
  if( !m_wallClockOffsetMsecs.has_value() || envelope.size() < CompactPublicPayload::c_overhead )
    return false;
  const quint8 kind = compactEnvelopeKindByteOf( envelope );
  if( kind != static_cast<quint8>( CompactEnvelopeKind::PublicUrgent ) && !isPublicClass( kind ) )
    return false;
  const qint64 sent_msecs = qint64( qFromBigEndian<quint32>( envelope.constData() + CompactPublicPayload::c_sentOffset ) ) * 1000;
  const qint64 wall_msecs = now_msecs + *m_wallClockOffsetMsecs;
  return sent_msecs < wall_msecs - qint64( std::max( m_config.publicFreshnessSecs, 0 ) ) * 1000
         || sent_msecs > wall_msecs + qint64( std::max( m_config.publicFutureSlackSecs, 0 ) ) * 1000;
}

void CompactMeshRouter::setRelaying( bool is_relaying )
{
  m_isRelaying = is_relaying;
  if( m_isRelaying )
    return;
  m_stats.notRelayedWhileOff += static_cast<quint64>( m_pending.size() );
  m_pending.clear();
  m_stats.squareServedSkipped += static_cast<quint64>( m_paced.size() ); // power saving serves no history either
  m_paced.clear();
}

QList<QByteArray> CompactMeshRouter::linkUp( int link, qint64 now_msecs )
{
  m_links.insert( link );
  expire( now_msecs );

  QList<QByteArray> frames;
  frames.reserve( m_store.size() );
  for( const CompactPacketStore::Entry& stored : m_store.entries() )
    frames.append( stored.frame );
  m_stats.pushedToNewLinks += static_cast<quint64>( frames.size() );
  return frames;
}

void CompactMeshRouter::linkDown( int link )
{
  m_links.remove( link );
  m_linkBuckets.remove( link );
  m_paced.removeIf( [ link ]( const PacedServe& paced ) { return paced.link == link; } );
  m_haveAnswered.remove( link );
}

QByteArray CompactMeshRouter::squareHave( int link, qint64 now_msecs )
{
  Q_UNUSED( link )
  if( m_config.meshSquareHistoryBeeps <= 0 )
    return QByteArray(); // the person takes no earlier BEEPs: no Have, nothing served here
  // Its number already taken within the quarter of an hour: asked, a neighbour would serve what is refused here.
  if( servedTakenWithinFreshness( now_msecs ) >= m_config.meshSquareHistoryBeeps )
    return QByteArray();
  expire( now_msecs );
  QList<QByteArray> keys;
  const QList<CompactPacketStore::Entry>& kept = m_squareStore.entries();
  for( auto it = kept.crbegin(); it != kept.crend() && keys.size() < CompactSquareHavePayload::c_maxKeys; ++it )
    keys.append( it->key ); // newest first: past the list's room, the oldest are the ones asked again
  // Then what this node saw and no longer holds, newest first: the neighbour need not serve it back.
  for( auto it = m_squareSeen.crbegin(); it != m_squareSeen.crend() && keys.size() < CompactSquareHavePayload::c_maxKeys; ++it )
    if( !m_squareStore.contains( it->key ) && !keys.contains( it->key ) )
      keys.append( it->key );
  ++m_stats.squareHaveSent;
  return linkLocalFrame( CompactSquareHavePayload( keys ).toByteArray() );
}

void CompactMeshRouter::answerSquareHave( int link, const QByteArray& envelope, qint64 now_msecs )
{
  ++m_stats.squareHaveReceived;
  if( m_config.meshSquareHistoryBeeps <= 0 )
  {
    ++m_stats.squareHaveNotAnswered; // the person hands on no earlier BEEPs, as they take none
    return;
  }
  if( m_haveAnswered.contains( link ) )
  {
    ++m_stats.squareHaveIgnored; // one answer in a link's life: a peer that keeps pulling shows
    return;
  }
  if( !m_isRelaying )
  {
    ++m_stats.squareHaveWhileOff; // power saving answers no Have; its own Have is still written: asking goes on
    return;
  }
  bool ok = false;
  const CompactSquareHavePayload have = CompactSquareHavePayload::fromByteArray( envelope, &ok );
  if( !ok )
  {
    ++m_stats.malformed;
    return;
  }
  m_haveAnswered.insert( link );
  expire( now_msecs );

  const QSet<QByteArray> held( have.keys().cbegin(), have.keys().cend() );
  // **Deliberately nothing at once**: the whole answer at the pace, the first frame now. Served at once within what the
  // Sealed push left, it emptied a busy receiver's bucket at link-up and live BEEPs went over its rate for a minute
  // after (the simulation's rotation in a lively square: 6 frames, none without the history; paced, none).
  const qint64 rate = std::max<qint64>( 1, qint64( m_config.meshLinkBytesPerSec ) * std::clamp( m_config.meshPublicPushPercent, 1, 100 ) / 100 );
  qint64 due_msecs = now_msecs;
  int queued = 0;
  const QList<CompactPacketStore::Entry>& kept = m_squareStore.entries();
  for( auto it = kept.crbegin(); it != kept.crend() && queued < m_config.meshSquareHistoryBeeps; ++it ) // newest first: a link that drops halfway has the freshest
  {
    if( held.contains( it->key ) )
      continue;
    m_paced.append( PacedServe{ link, it->key, due_msecs } );
    ++queued;
    due_msecs += std::max<qint64>( 1, qint64( servedFrameOf( *it ).size() ) * 1000 / rate );
  }
}

CompactMeshRouter::Arrival CompactMeshRouter::receiveServed( int link, const QByteArray& envelope, qint64 now_msecs )
{
  if( !isSquareBeep( envelope ) )
  {
    ++m_stats.droppedSquareFrames; // a served frame holds a public BEEP or nothing
    return Arrival();
  }
  if( isStale( envelope, now_msecs ) )
  {
    ++m_stats.droppedStale;
    return Arrival();
  }
  expire( now_msecs );
  const QByteArray key = seenKeyOf( envelope );
  dropPacedHeard( link, key );
  if( isSeen( key, now_msecs ) )
  {
    ++m_stats.droppedAsSeen;
    return Arrival();
  }
  remember( key, now_msecs );
  noteSquareSeen( envelope, key, now_msecs );
  ++m_stats.squareServedToUs;
  m_servedTakenMsecs.append( now_msecs );

  // **Never relayed and never kept**: the history makes no hops. The neighbour's store holds what reached it live, from
  // as far as each BEEP's limit; served on, a BEEP would go one link further at every hand-over.
  ++m_stats.deliveredLocally;
  Arrival arrival;
  arrival.fresh = true;
  arrival.envelope = envelope;
  return arrival;
}

QByteArray CompactMeshRouter::servedFrameOf( const CompactPacketStore::Entry& entry )
{
  return linkLocalFrame( entry.frame.mid( 1 ) ); // the mark alone: a served BEEP has no hops left
}

void CompactMeshRouter::dropPacedHeard( int link, const QByteArray& key )
{
  m_stats.squareServedSkipped += static_cast<quint64>( m_paced.removeIf( [ link, &key ]( const PacedServe& paced ) { return paced.link == link && paced.key == key; } ) );
}

bool CompactMeshRouter::isSquareBeep( const QByteArray& envelope ) noexcept
{
  return compactEnvelopeKindByteOf( envelope ) == static_cast<quint8>( CompactEnvelopeKind::Public ) && envelope.size() >= CompactPublicPayload::c_overhead
         && static_cast<quint8>( envelope.at( CompactPublicPayload::c_overhead - 1 ) ) == static_cast<quint8>( CompactContentKind::Beep );
}

bool CompactMeshRouter::isPublicClass( quint8 kind_byte ) noexcept
{
  return kind_byte == static_cast<quint8>( CompactEnvelopeKind::Public ) || isPublicEphemeralCompactEnvelopeKind( kind_byte );
}

CompactMeshRouter::Arrival CompactMeshRouter::receive( int link, const QByteArray& frame, qint64 now_msecs, quint32 random_draw )
{
  ++m_stats.framesIn;
  // The link's rate, before anything else: over it, nothing of the frame is kept -- not even that it was seen.
  auto bucket = m_linkBuckets.find( link );
  if( bucket == m_linkBuckets.end() )
    bucket = m_linkBuckets.insert( link, ByteTokenBucket( m_config.meshLinkBytesBurst, m_config.meshLinkBytesPerSec, now_msecs ) );
  // Three floors in the one bucket, the class read from two bytes before anything is parsed: Sealed spends it all, live
  // Public keeps above the reserve, a served history frame above the higher floor -- the live band between is the square's.
  const bool is_public_frame = frame.size() > 1 && isPublicClass( compactEnvelopeKindByteOf( frame.mid( 1 ) ) );
  const bool is_history_frame = is_public_frame && ( static_cast<quint8>( frame.at( 0 ) ) & c_linkLocalBits ) != 0
                                && compactEnvelopeKindByteOf( frame.mid( 1 ) ) == static_cast<quint8>( CompactEnvelopeKind::Public );
  const int reserve_percent = std::clamp( m_config.meshLinkSealedReservePercent, 0, 90 );
  const int floor_percent = is_history_frame ? std::clamp( m_config.meshLinkHistoryFloorPercent, reserve_percent, 100 ) : is_public_frame ? reserve_percent : 0;
  // **The person's own number, over every link**: past it, a served frame is refused before it spends the bucket or enters
  // the seen set, so a later live copy still delivers. Three neighbours that each serve their newest do not make it three times.
  if( is_history_frame && servedTakenWithinFreshness( now_msecs ) >= m_config.meshSquareHistoryBeeps )
  {
    ++m_stats.squareServedOverCap;
    return Arrival();
  }
  const bool under_floor = bucket->available( now_msecs ) - frame.size() < qint64( m_config.meshLinkBytesBurst ) * floor_percent / 100;
  if( under_floor || !bucket->tryTake( frame.size(), now_msecs ) )
  {
    ++m_stats.droppedOverRate;
    if( is_history_frame )
      ++m_stats.droppedOverRateHistory;
    else if( is_public_frame )
      ++m_stats.droppedOverRatePublic;
    else
      ++m_stats.droppedOverRateSealed;
    return Arrival();
  }

  const QByteArray envelope = frame.mid( 1 );
  if( frame.isEmpty() || !canTravel( envelope ) )
  {
    ++m_stats.malformed;
    return Arrival();
  }

  const quint8 hop_byte = static_cast<quint8>( frame.at( 0 ) );
  const quint8 kind_byte = compactEnvelopeKindByteOf( envelope );
  if( ( hop_byte & c_linkLocalBits ) != 0 && kind_byte == static_cast<quint8>( CompactEnvelopeKind::LinkSquareHave ) )
  {
    answerSquareHave( link, envelope, now_msecs );
    return Arrival();
  }
  if( ( hop_byte & c_linkLocalBits ) != 0 && kind_byte == static_cast<quint8>( CompactEnvelopeKind::Public ) )
    return receiveServed( link, envelope, now_msecs );
  if( ( hop_byte & c_linkLocalBits ) != 0 )
  {
    // For this node alone, every time: a later build's word to its neighbour.
    ++m_stats.linkLocal;
    ++m_stats.deliveredLocally;
    Arrival arrival;
    arrival.fresh = true;
    arrival.envelope = envelope;
    arrival.linkLocal = true;
    return arrival;
  }

  // A Have travels on its link alone: routed, it is never delivered, relayed nor answered.
  if( kind_byte == static_cast<quint8>( CompactEnvelopeKind::LinkSquareHave ) )
  {
    ++m_stats.droppedSquareFrames;
    return Arrival();
  }
  // The public ephemeral range is judged at Public's offsets: shorter than Public's head, malformed.
  if( isPublicEphemeralCompactEnvelopeKind( kind_byte ) && envelope.size() < CompactPublicPayload::c_overhead )
  {
    ++m_stats.malformed;
    return Arrival();
  }

  if( isStale( envelope, now_msecs ) )
  {
    ++m_stats.droppedStale;
    return Arrival();
  }

  expire( now_msecs );
  const QByteArray key = seenKeyOf( envelope );
  dropPacedHeard( link, key );
  if( isSeen( key, now_msecs ) )
  {
    ++m_stats.droppedAsSeen;
    // A neighbour's copy: that link has it, the relay waiting will not write it there.
    for( PendingRelay& relay : m_pending )
    {
      if( relay.key == key && !relay.heardFrom.contains( link ) )
        relay.heardFrom.append( link );
    }
    return Arrival();
  }
  const bool is_announcement = compactEnvelopeKindByteOf( envelope ) == static_cast<quint8>( CompactEnvelopeKind::Public )
                               && envelope.size() >= CompactPublicPayload::c_overhead
                               && static_cast<quint8>( envelope.at( CompactPublicPayload::c_overhead - 1 ) ) == static_cast<quint8>( CompactContentKind::Announcement );
  if( is_announcement && !admitAnnouncement( envelope, now_msecs ) )
    return Arrival();
  remember( key, now_msecs );
  noteSquareSeen( envelope, key, now_msecs );

  const int hops_left = std::min( static_cast<int>( hop_byte & c_hopsMask ), hopLimitOf( envelope ) );
  const bool is_public = isPublicClass( kind_byte );
  if( hops_left == 0 )
  {
    ++m_stats.notRelayedAtHopZero;
  }
  else if( !m_isRelaying )
  {
    ++m_stats.notRelayedWhileOff;
  }
  else if( pendingUnitsFrom( link ) + frameUnitsOf( frame ) > m_config.meshPendingLinkRelays )
  {
    ++m_stats.notRelayedOverShare;
  }
  else if( is_announcement && !m_relaysVenues )
  {
    ++m_stats.notRelayedVenuesOff;
  }
  else if( is_public
           && pendingUnitsFrom( link, true ) + frameUnitsOf( frame )
                > std::max<qsizetype>( 1, qsizetype( m_config.meshPendingLinkRelays ) * std::clamp( m_config.meshPublicLinkSharePercent, 1, 100 ) / 100 ) )
  {
    ++m_stats.notRelayedOverPublicShare;
  }
  else
  {
    PendingRelay relay;
    relay.key = key;
    relay.frame = frameOf( hops_left - 1, envelope );
    relay.ingressLink = link;
    relay.heardFrom.append( link );
    relay.isPublic = is_public;
    const bool urgent_kind = isUrgentCompactEnvelopeKind( kind_byte );
    if( urgent_kind
        && std::ranges::count_if( m_pending, [ link ]( const PendingRelay& waiting ) { return waiting.urgent && waiting.ingressLink == link; } ) < m_config.meshUrgentLinkRelays )
    {
      relay.urgent = true;
      ++m_stats.urgentFirst;
    }
    // Ephemeral goes soon; an urgent one past its link's share waits in line with the ordinary ones.
    const bool soon = relay.urgent || ( isEphemeralCompactEnvelopeKind( kind_byte ) && !urgent_kind );
    const qint64 jitter_min = std::max( m_config.meshRelayJitterMinMsecs, 0 );
    const int jitter_max = soon ? m_config.meshEphemeralJitterMaxMsecs : m_config.meshRelayJitterMaxMsecs;
    const qint64 jitter_span = std::max<qint64>( jitter_max - jitter_min + 1, 1 );
    relay.dueMsecs = now_msecs + jitter_min + static_cast<qint64>( random_draw % static_cast<quint64>( jitter_span ) );
    storeIfCarried( key, envelope, relay.frame, link, now_msecs );
    m_pending.append( relay );
  }

  ++m_stats.deliveredLocally;
  Arrival arrival;
  arrival.fresh = true;
  arrival.envelope = envelope;
  arrival.hopsLeft = hops_left;
  return arrival;
}

CompactMeshRouter::Transmission CompactMeshRouter::send( const QByteArray& envelope, int hop_limit, qint64 now_msecs )
{
  if( !canTravel( envelope ) )
    return Transmission();

  expire( now_msecs );
  const QByteArray key = seenKeyOf( envelope );
  if( !m_seen.contains( key ) )
    remember( key, now_msecs ); // a neighbour's echo is not delivered back
  noteSquareSeen( envelope, key, now_msecs );

  Transmission transmission;
  transmission.frame = frameOf( std::clamp( hop_limit, 0, hopLimitOf( envelope ) ), envelope );
  transmission.links = m_links.values();
  std::sort( transmission.links.begin(), transmission.links.end() );
  storeIfCarried( key, envelope, transmission.frame, c_ownLink, now_msecs );
  return transmission;
}

QByteArray CompactMeshRouter::linkLocalFrame( const QByteArray& envelope )
{
  if( !canTravel( envelope ) )
    return {};
  QByteArray frame;
  frame.reserve( 1 + envelope.size() );
  frame.append( static_cast<char>( c_linkLocalMark ) );
  frame.append( envelope );
  return frame;
}

QList<CompactMeshRouter::Transmission> CompactMeshRouter::takeDue( qint64 now_msecs )
{
  QList<PendingRelay> due;
  m_pending.removeIf( [ now_msecs, &due ]( const PendingRelay& relay )
  {
    if( relay.dueMsecs > now_msecs )
      return false;
    due.append( relay );
    return true;
  } );
  // The urgent ones first, the public ones last, then by when each was due.
  std::stable_sort( due.begin(), due.end(), []( const PendingRelay& a, const PendingRelay& b )
  {
    if( a.urgent != b.urgent )
      return a.urgent;
    if( a.isPublic != b.isPublic )
      return b.isPublic;
    return a.dueMsecs < b.dueMsecs;
  } );

  QList<Transmission> transmissions;
  for( const PendingRelay& relay : std::as_const( due ) )
  {
    Transmission transmission;
    transmission.frame = relay.frame;
    bool skipped_a_copy = false;
    for( const int link : std::as_const( m_links ) )
    {
      if( !relay.heardFrom.contains( link ) )
        transmission.links.append( link );
      else if( link != relay.ingressLink )
        skipped_a_copy = true;
    }
    if( transmission.links.isEmpty() )
    {
      if( skipped_a_copy )
        ++m_stats.relaysCancelled; // every link up had sent it already
      continue;
    }
    std::sort( transmission.links.begin(), transmission.links.end() );
    ++m_stats.relayed;
    transmissions.append( transmission );
  }

  // The square's history, after every relay: one frame each, to its link alone.
  expire( now_msecs );
  QList<PacedServe> paced_due;
  m_paced.removeIf( [ now_msecs, &paced_due ]( const PacedServe& paced )
  {
    if( paced.dueMsecs > now_msecs )
      return false;
    paced_due.append( paced );
    return true;
  } );
  for( const PacedServe& paced : std::as_const( paced_due ) )
  {
    const CompactPacketStore::Entry* kept = m_squareStore.find( paced.key );
    if( kept == nullptr || !m_links.contains( paced.link ) )
    {
      ++m_stats.squareServedSkipped; // gone from the store by its turn
      continue;
    }
    ++m_stats.squareServed;
    transmissions.append( Transmission{ servedFrameOf( *kept ), { paced.link } } );
  }
  return transmissions;
}

qint64 CompactMeshRouter::nextDueMsecs() const noexcept
{
  qint64 next = -1;
  for( const PendingRelay& relay : m_pending )
  {
    if( next < 0 || relay.dueMsecs < next )
      next = relay.dueMsecs;
  }
  for( const PacedServe& paced : m_paced )
  {
    if( next < 0 || paced.dueMsecs < next )
      next = paced.dueMsecs;
  }
  return next;
}

QByteArray CompactMeshRouter::seenKeyOf( const QByteArray& envelope )
{
  return QCryptographicHash::hash( envelope, QCryptographicHash::Sha256 ).left( c_seenKeySize );
}

void CompactMeshRouter::expire( qint64 now_msecs )
{
  const qint64 seen_msecs = seenMsecs();
  while( !m_seenOrder.isEmpty() && now_msecs - m_seenOrder.constFirst().atMsecs >= seen_msecs )
    m_seen.remove( m_seenOrder.takeFirst().key );
  m_store.expireKeptBefore( now_msecs - static_cast<qint64>( m_config.meshStoreSecs ) * 1000 );
  m_squareStore.expire( now_msecs );
  const qint64 square_msecs = static_cast<qint64>( m_config.publicFreshnessSecs ) * 1000;
  while( !m_squareSeen.isEmpty() && now_msecs - m_squareSeen.constFirst().atMsecs >= square_msecs )
    m_squareSeen.removeFirst();
}

qsizetype CompactMeshRouter::servedTakenWithinFreshness( qint64 now_msecs )
{
  const qint64 square_msecs = static_cast<qint64>( m_config.publicFreshnessSecs ) * 1000;
  while( !m_servedTakenMsecs.isEmpty() && now_msecs - m_servedTakenMsecs.constFirst() >= square_msecs )
    m_servedTakenMsecs.removeFirst();
  return m_servedTakenMsecs.size();
}

void CompactMeshRouter::noteSquareSeen( const QByteArray& envelope, const QByteArray& key, qint64 now_msecs )
{
  if( !isSquareBeep( envelope ) )
    return;
  m_squareSeen.removeIf( [ &key ]( const Seen& seen ) { return seen.key == key; } );
  m_squareSeen.append( Seen{ key, now_msecs } );
  while( m_squareSeen.size() > CompactSquareHavePayload::c_maxKeys )
    m_squareSeen.removeFirst();
}

void CompactMeshRouter::remember( const QByteArray& key, qint64 now_msecs )
{
  while( !m_seenOrder.isEmpty() && m_seenOrder.size() >= m_config.meshSeenEntries )
    m_seen.remove( m_seenOrder.takeFirst().key );
  m_seen.insert( key );
  m_seenOrder.append( Seen{ key, now_msecs } );
  m_seenFilter.insert( key, now_msecs );
}

bool CompactMeshRouter::isSeen( const QByteArray& key, qint64 now_msecs )
{
  if( m_seen.contains( key ) )
    return true;
  if( m_store.contains( key ) || m_squareStore.contains( key ) )
    return true;
  return m_seenFilter.contains( key, now_msecs );
}

qint64 CompactMeshRouter::seenMsecs() const noexcept
{
  // Never shorter than either store: a packet one gives back must still be known.
  const int square_secs = std::max( m_config.publicFreshnessSecs, 0 ) + std::max( m_config.publicFutureSlackSecs, 0 );
  return static_cast<qint64>( std::max( { m_config.meshSeenSecs, m_config.meshStoreSecs, square_secs } ) ) * 1000;
}

void CompactMeshRouter::storeIfCarried( const QByteArray& key, const QByteArray& envelope, const QByteArray& frame, int ingress_link, qint64 now_msecs )
{
  if( isSquareBeep( envelope ) )
  {
    keepInSquare( key, envelope, frame, ingress_link, now_msecs );
    return;
  }
  if( isEphemeralCompactEnvelopeKind( compactEnvelopeKindByteOf( envelope ) ) )
  {
    ++m_stats.notStoredEphemeral; // worthless to a link that comes later
    return;
  }
  if( !isStoredKind( compactEnvelopeKindByteOf( envelope ) ) )
    return;
  // **Bytes, never a count**: what a store push costs at every link that comes up. A frame larger than the whole
  // store is relayed and not kept, and takes nothing out.
  if( m_store.add( CompactPacketStore::Entry{ key, frame, ingress_link, now_msecs, now_msecs + qint64( m_config.meshStoreSecs ) * 1000 } ) )
    ++m_stats.stored;
}

void CompactMeshRouter::keepInSquare( const QByteArray& key, const QByteArray& envelope, const QByteArray& frame, int ingress_link, qint64 now_msecs )
{
  // **One time for the square**: kept exactly as long as a receiver accepts it, so nothing is pushed only to die stale.
  const qint64 freshness_msecs = qint64( std::max( m_config.publicFreshnessSecs, 0 ) ) * 1000;
  qint64 expires_at_msecs = now_msecs + freshness_msecs;
  if( m_wallClockOffsetMsecs.has_value() )
  {
    const qint64 sent_msecs = qint64( qFromBigEndian<quint32>( envelope.constData() + CompactPublicPayload::c_sentOffset ) ) * 1000;
    expires_at_msecs = sent_msecs - *m_wallClockOffsetMsecs + freshness_msecs;
  }
  if( expires_at_msecs <= now_msecs )
    return;
  if( m_squareStore.add( CompactPacketStore::Entry{ key, frame, ingress_link, now_msecs, expires_at_msecs } ) )
    ++m_stats.squareKept;
}
