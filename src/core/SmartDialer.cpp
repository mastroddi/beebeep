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

#include "SmartDialer.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

SmartDialer::SmartDialer( const DialConfig& config, MonotonicClock monotonic_msecs, RandomBelow random_below )
 : m_config( config ),
   m_now( std::move( monotonic_msecs ) ),
   m_randomBelow( std::move( random_below ) ),
   m_prefixes( config )
{
  m_tokens = m_config.burst;
  m_lastRefillMsecs = m_now();
}

void SmartDialer::setConfig( const DialConfig& config )
{
  refill( m_now() );
  m_config = config;
  m_addressStatesExpireFromMsecs = std::numeric_limits<qint64>::min(); // the maximum age may have shrunk
  m_prefixes.setConfig( config );
  m_tokens = std::min<double>( m_tokens, m_config.burst );
}

const DialConfig& SmartDialer::config() const noexcept
{
  return m_config;
}

SmartDialer::Decision SmartDialer::request( const NetworkAddress& address, DialReason reason, DialReason* dialed_reason, const QUuid& peer_uuid )
{
  const qint64 now_msecs = m_now();
  refill( now_msecs );
  dropExpired( now_msecs );
  pruneAddressStates( now_msecs );

  const auto state_it = m_addressStates.constFind( keyOf( address ) );
  const AddressState* state = state_it != m_addressStates.constEnd() ? &state_it.value() : nullptr;
  if( state != nullptr && state->onDemandOnly && isProactive( reason ) )
    return Decision::Dropped; // the backoff reached its cap: only on demand now

  const PrefixReachabilityMemory::Verdict prefix_verdict = prefixVerdictFor( address, reason, now_msecs );
  if( prefix_verdict == PrefixReachabilityMemory::Verdict::Never )
    return Decision::Dropped; // a filtered prefix, its probe not due: only on demand now

  qint64 earliest_msecs = earliestFor( reason, state, now_msecs );
  if( reason == DialReason::Discovery )
    earliest_msecs += discoveryJitterMsecs( now_msecs );

  const int queued_index = indexOf( address );
  if( queued_index >= 0 )
  {
    // Already waiting: a more urgent reason promotes it (a proactive one
    // stays against Discovery: mergedReason()), and it never waits longer
    // than either request asked for -- earliestFor() already made a
    // proactive request respect the address's backoff, so none jumps it.
    Entry& entry = m_queue[ queued_index ];
    entry.reason = mergedReason( entry.reason, reason );
    entry.announced = entry.announced || reason == DialReason::Discovery;
    if( !peer_uuid.isNull() )
      entry.peerUuid = peer_uuid;
    entry.notBeforeMsecs = std::min( entry.notBeforeMsecs, earliest_msecs );
    // A fresh request renews the entry's age from its own due time: merged
    // into an entry postponed for most of its maximum age, it must not be
    // dropped a moment later, unseen.
    entry.firstDueMsecs = std::max( entry.firstDueMsecs, earliest_msecs );

    // Promoted to due, with a token free and nothing as urgent ahead: it
    // dials at once, like any request that finds tokens.
    const DialReason promoted_reason = entry.reason;
    const bool announced = entry.announced;
    const QUuid entry_peer_uuid = entry.peerUuid;
    if( entry.notBeforeMsecs <= now_msecs && hasBudget()
        && prefixVerdictFor( entry, now_msecs ) == PrefixReachabilityMemory::Verdict::Dial )
    {
      m_queue.removeAt( queued_index );
      if( !isDueEntryAhead( promoted_reason, now_msecs ) )
      {
        takeBudget();
        noteDialStarting( address, promoted_reason, now_msecs, false );
        if( dialed_reason != nullptr )
          *dialed_reason = promoted_reason;
        return Decision::DialNow;
      }
      enqueue( address, promoted_reason, now_msecs, false, announced, entry_peer_uuid );
    }
    return Decision::AlreadyQueued;
  }

  // Ten messages in a row to an unreachable peer are one dial.
  if( reason == DialReason::QueuedMessages && earliest_msecs > now_msecs )
    return Decision::Dropped;

  if( earliest_msecs <= now_msecs && prefix_verdict == PrefixReachabilityMemory::Verdict::Dial && hasBudget() && !isDueEntryAhead( reason, now_msecs ) )
  {
    takeBudget();
    noteDialStarting( address, reason, now_msecs, false );
    if( dialed_reason != nullptr )
      *dialed_reason = reason;
    return Decision::DialNow;
  }

  if( !makeRoomFor( reason ) )
    return Decision::Dropped;

  enqueue( address, reason, earliest_msecs, false, false, peer_uuid );
  return Decision::Queued;
}

QList<SmartDialer::Dial> SmartDialer::takeDue( const std::function<Recheck( const Dial& )>& recheck )
{
  const qint64 now_msecs = m_now();
  refill( now_msecs );
  dropExpired( now_msecs );

  // Most urgent first, then oldest: the order the queue is served in.
  std::ranges::stable_sort( m_queue, []( const Entry& a, const Entry& b )
  {
    return a.reason != b.reason ? a.reason < b.reason : a.sequence < b.sequence;
  } );

  QList<Dial> due;
  for( auto it = m_queue.begin(); it != m_queue.end(); )
  {
    if( it->notBeforeMsecs > now_msecs )
    {
      ++it; // not its turn yet; it blocks nobody behind it
      continue;
    }

    // The prefix memory first: a filtered prefix drops a proactive entry,
    // an Unknown one with its probe out holds it (it blocks nobody behind).
    const PrefixReachabilityMemory::Verdict prefix_verdict = prefixVerdictFor( *it, now_msecs );
    if( prefix_verdict == PrefixReachabilityMemory::Verdict::Never )
    {
      it = m_queue.erase( it );
      continue;
    }
    if( prefix_verdict == PrefixReachabilityMemory::Verdict::Wait )
    {
      ++it;
      continue;
    }

    const Dial dial{ it->address, it->reason, it->isRetry, it->peerUuid };
    const Recheck verdict = recheck( dial );
    if( verdict == Recheck::Postpone && now_msecs - it->firstDueMsecs < m_config.queueEntryMaxAgeMsecs )
    {
      it->notBeforeMsecs = now_msecs + m_config.busyRetryMinMsecs;
      ++it;
      continue;
    }
    if( verdict != Recheck::Dial )
    {
      it = m_queue.erase( it ); // connected, blocked or retired meanwhile: costs nothing
      continue;
    }

    if( !hasBudget() )
      break;

    takeBudget();
    noteDialStarting( dial.address, dial.reason, now_msecs, dial.isRetry );
    due.append( dial );
    it = m_queue.erase( it );
  }
  return due;
}

std::optional<qint64> SmartDialer::msecsUntilNextDue()
{
  if( m_queue.isEmpty() || m_inFlight >= m_config.maxInFlight )
    return std::nullopt;

  const qint64 now_msecs = m_now();
  refill( now_msecs );

  // An entry the prefix memory holds is not due whatever its time: the
  // end of that prefix's probe re-arms the caller's timer (noteDialEnded()).
  // One it will never let through (the prefix turned Filtered while it
  // waited) goes now, as takeDue() would drop it: left, it would linger
  // until its maximum age with no timer to come back for it.
  m_queue.removeIf( [ this, now_msecs ]( const Entry& entry )
  {
    return prefixVerdictFor( entry, now_msecs ) == PrefixReachabilityMemory::Verdict::Never;
  } );
  std::optional<qint64> earliest;
  for( const Entry& entry : std::as_const( m_queue ) )
  {
    if( prefixVerdictFor( entry, now_msecs ) != PrefixReachabilityMemory::Verdict::Dial )
      continue;
    earliest = earliest.has_value() ? std::min( *earliest, entry.notBeforeMsecs ) : entry.notBeforeMsecs;
  }
  if( !earliest.has_value() )
    return std::nullopt;
  const qint64 earliest_not_before = *earliest;
  qint64 token_at_msecs = now_msecs;
  if( m_tokens < 1.0 )
    token_at_msecs += static_cast<qint64>( std::ceil( ( 1.0 - m_tokens ) * 1000.0 / m_config.refillPerSecond ) );

  return std::max<qint64>( 0, std::max( earliest_not_before, token_at_msecs ) - now_msecs );
}

SmartDialer::EndVerdict SmartDialer::noteDialEnded( const NetworkAddress& address, DialReason reason, std::optional<DialOutcome> outcome, quint64 network_generation )
{
  if( m_inFlight > 0 )
    --m_inFlight;

  if( network_generation != m_networkGeneration )
    return EndVerdict::Settled; // started on a network we have left: it teaches nothing here

  // Every outbound dial teaches the prefix memory, whatever its reason --
  // a discovery answer that handshakes marks its prefix Good.
  m_prefixes.noteDialEnded( address, outcome, m_now() );

  if( !outcome.has_value() )
    return EndVerdict::Settled; // we ended it ourselves: it says nothing about the address

  const QString key = keyOf( address );
  if( *outcome == DialOutcome::Handshaked )
  {
    m_addressStates.remove( key ); // reachable: its history no longer matters
    return EndVerdict::Settled;
  }

  if( reason == DialReason::Discovery )
    return EndVerdict::Settled; // the next announcement is its retry

  const qint64 now_msecs = m_now();
  AddressState& state = m_addressStates[ key ];
  state.touchedMsecs = now_msecs;

  qint64 delay_msecs = -1;
  if( *outcome == DialOutcome::ClosedBeforeHello )
  {
    // The busy curve: 1-5 s, 2-10 s, 4-20 s... until its low end reaches
    // the ordinary backoff, where the two merge.
    ++state.busyStreak;
    const qint64 factor = qint64{ 1 } << std::min( state.busyStreak - 1, 30 );
    const qint64 low_msecs = m_config.busyRetryMinMsecs * factor;
    if( low_msecs < m_config.backoffFirstMsecs )
      delay_msecs = jitterBetween( low_msecs, m_config.busyRetryMaxMsecs * factor );
  }
  else
  {
    state.busyStreak = 0;
  }

  if( delay_msecs < 0 )
  {
    // Already given up: an on-demand dial that fails again waits for the
    // next demand, and the backoff stays where it is.
    if( state.onDemandOnly )
      return EndVerdict::Settled;

    state.backoffMsecs = state.backoffMsecs == 0 ? m_config.backoffFirstMsecs : state.backoffMsecs * 2;
    if( state.backoffMsecs > m_config.backoffCapMsecs )
    {
      state.onDemandOnly = true;
      state.retryAtMsecs = 0;
      pruneAddressStates( now_msecs );
      return EndVerdict::GaveUp;
    }
    delay_msecs = jitterBetween( state.backoffMsecs / 2, state.backoffMsecs );
  }

  state.retryAtMsecs = now_msecs + delay_msecs;
  const qint64 retry_at_msecs = state.retryAtMsecs;
  pruneAddressStates( now_msecs );

  if( indexOf( address ) >= 0 )
    return EndVerdict::Settled; // asked for again meanwhile: that entry dials it
  if( !makeRoomFor( reason ) )
    return EndVerdict::Settled;
  enqueue( address, reason, retry_at_msecs, true );
  return EndVerdict::RetryScheduled;
}

void SmartDialer::noteOnlinePeers( int online_peers )
{
  m_onlinePeers = online_peers;
  const qint64 now_msecs = m_now();
  if( online_peers >= m_peakOnlinePeers )
  {
    m_peakOnlinePeers = online_peers;
    m_peakOnlinePeersAtMsecs = now_msecs;
  }
}

void SmartDialer::clearQueue()
{
  m_queue.clear();
}

int SmartDialer::inFlight() const noexcept
{
  return m_inFlight;
}

int SmartDialer::queueDepth() const noexcept
{
  return static_cast<int>( m_queue.size() );
}

quint64 SmartDialer::networkGeneration() const noexcept
{
  return m_networkGeneration;
}

void SmartDialer::forgetNetwork()
{
  m_queue.clear();
  m_addressStates.clear();
  m_prefixes.forget();
  ++m_networkGeneration;
}

void SmartDialer::setOwnSubnets( const QList<QNetworkAddressEntry>& own_subnets )
{
  m_prefixes.setOwnSubnets( own_subnets );
  for( Entry& entry : m_queue )
    entry.prefixKey = m_prefixes.prefixOf( entry.address.hostAddress() ); // the keys follow the subnets (rare)
}

QString SmartDialer::prefixOf( const QHostAddress& address ) const
{
  return m_prefixes.prefixOf( address );
}

PrefixReachabilityMemory::State SmartDialer::prefixStateOf( const QHostAddress& address ) const
{
  return m_prefixes.stateOf( address );
}

int SmartDialer::prefixCount( PrefixReachabilityMemory::State state ) const
{
  return m_prefixes.prefixCount( state );
}

PrefixReachabilityMemory::Verdict SmartDialer::prefixVerdictFor( const NetworkAddress& address, DialReason reason, qint64 now_msecs ) const
{
  return isProactive( reason ) ? m_prefixes.verdictFor( address, now_msecs ) : PrefixReachabilityMemory::Verdict::Dial;
}

PrefixReachabilityMemory::Verdict SmartDialer::prefixVerdictFor( const Entry& entry, qint64 now_msecs ) const
{
  // An announced entry keeps the discovery answer's pass, whatever reason it carries.
  return isProactive( entry.reason ) && !entry.announced ? m_prefixes.verdictForKey( entry.prefixKey, now_msecs ) : PrefixReachabilityMemory::Verdict::Dial;
}

quint64 SmartDialer::prefixComputations() const noexcept
{
  return m_prefixes.prefixComputations();
}

void SmartDialer::noteDialStarting( const NetworkAddress& address, DialReason reason, qint64 now_msecs, bool is_retry )
{
  noteDialLeaving( address, reason, now_msecs, is_retry );
  if( isProactive( reason ) )
    m_prefixes.noteProbeStarted( address, now_msecs );
}

int SmartDialer::addressStateCount() const noexcept
{
  return static_cast<int>( m_addressStates.size() );
}

bool SmartDialer::isOnDemandOnly( const NetworkAddress& address ) const
{
  const auto it = m_addressStates.constFind( keyOf( address ) );
  return it != m_addressStates.constEnd() && it->onDemandOnly;
}

DialReason SmartDialer::mergedReason( DialReason queued, DialReason asked ) noexcept
{
  if( queued == DialReason::Discovery && isProactive( asked ) )
    return asked;
  if( asked == DialReason::Discovery && isProactive( queued ) )
    return queued;
  return std::min( queued, asked );
}

bool SmartDialer::isProactive( DialReason reason ) noexcept
{
  return reason == DialReason::KnownAddress || reason == DialReason::Gossip || reason == DialReason::Redial;
}

QString SmartDialer::keyOf( const NetworkAddress& address )
{
  return address.toString();
}

qint64 SmartDialer::jitterBetween( qint64 low_msecs, qint64 high_msecs )
{
  if( high_msecs <= low_msecs )
    return low_msecs;
  return low_msecs + m_randomBelow( static_cast<quint32>( std::min<qint64>( high_msecs - low_msecs, std::numeric_limits<quint32>::max() ) ) );
}

qint64 SmartDialer::earliestFor( DialReason reason, const AddressState* state, qint64 now_msecs ) const
{
  switch( reason )
  {
  case DialReason::Manual:
    return now_msecs; // the user asked: no backoff, no floor
  case DialReason::QueuedMessages:
    // The floor climbs with the address's backoff: an address known
    // dead -- on demand only -- gets one such dial per backoff cap,
    // however steadily somebody writes to it -- never less than the
    // ordinary floor, whatever incoherent pair the store kept.
    if( state != nullptr && state->lastOnDemandDialMsecs >= 0 )
      return std::max( now_msecs, state->lastOnDemandDialMsecs + ( state->onDemandOnly ? std::max<qint64>( m_config.backoffCapMsecs, m_config.onDemandMinIntervalMsecs ) : m_config.onDemandMinIntervalMsecs ) );
    return now_msecs;
  case DialReason::Discovery:
    return now_msecs; // request() adds its jitter; no backoff: the peer just announced itself
  case DialReason::LanFromBluetooth:
    return now_msecs; // the peer just told us over Bluetooth; SmartLanFromBluetooth keeps its own memory of what failed
  case DialReason::KnownAddress:
  case DialReason::Gossip:
  case DialReason::Redial:
  case DialReason::NumDialReasons:
    break;
  }
  return state != nullptr ? std::max( now_msecs, state->retryAtMsecs ) : now_msecs;
}

void SmartDialer::noteDialLeaving( const NetworkAddress& address, DialReason reason, qint64 now_msecs, bool is_retry )
{
  if( reason != DialReason::Manual && reason != DialReason::QueuedMessages )
    return;

  AddressState& state = m_addressStates[ keyOf( address ) ];
  state.lastOnDemandDialMsecs = now_msecs;
  state.touchedMsecs = now_msecs;

  // **A dial the user asks for starts its own curve**: whatever gossip or a
  // saved address built up before, the "+" gets the whole busy curve and
  // backoff, never a single attempt and an immediate give-up. Its own
  // retries then climb that curve, so they reset nothing.
  if( reason == DialReason::Manual && !is_retry )
  {
    state.busyStreak = 0;
    state.backoffMsecs = 0;
    state.retryAtMsecs = 0;
    state.onDemandOnly = false;
  }
}

void SmartDialer::pruneAddressStates( qint64 now_msecs )
{
  // **Deliberately not a full pass per call**: request() runs this for every
  // announcement and every gossip entry. A state is only ever touched
  // forward in time and a new one is touched now, so the oldest touch of
  // the last pass bounds when the next state can age out; until then the
  // age pass has nothing to find.
  if( now_msecs > m_addressStatesExpireFromMsecs )
  {
    qint64 oldest_touched_msecs = now_msecs;
    m_addressStates.removeIf( [ this, now_msecs, &oldest_touched_msecs ]( const QHash<QString, AddressState>::iterator& it )
    {
      if( now_msecs - it->touchedMsecs > m_config.addressStateMaxAgeMsecs )
        return true;
      oldest_touched_msecs = std::min( oldest_touched_msecs, it->touchedMsecs );
      return false;
    } );
    m_addressStatesExpireFromMsecs = oldest_touched_msecs + m_config.addressStateMaxAgeMsecs;
  }

  if( m_addressStates.size() <= m_config.addressStateMaxEntries )
    return;

  // Over the bound: the least recently used go first.
  QList<std::pair<qint64, QString>> by_age;
  by_age.reserve( m_addressStates.size() );
  for( auto it = m_addressStates.cbegin(); it != m_addressStates.cend(); ++it )
    by_age.append( { it->touchedMsecs, it.key() } );
  std::ranges::sort( by_age );
  const qsizetype excess = m_addressStates.size() - m_config.addressStateMaxEntries;
  for( qsizetype index = 0; index < excess; ++index )
    m_addressStates.remove( by_age.at( index ).second );
}

bool SmartDialer::makeRoomFor( DialReason reason )
{
  if( m_queue.size() < m_config.queueMaxEntries )
    return true;

  // Full: the least urgent, oldest entry makes room, but only for a dial
  // that matters more than it does.
  const auto least = std::ranges::max_element( m_queue, []( const Entry& a, const Entry& b )
  {
    return a.reason != b.reason ? a.reason < b.reason : a.sequence > b.sequence;
  } );
  if( least == m_queue.end() || !( reason < least->reason ) )
    return false;
  m_queue.erase( least );
  return true;
}

void SmartDialer::enqueue( const NetworkAddress& address, DialReason reason, qint64 not_before_msecs, bool is_retry, bool announced, const QUuid& peer_uuid )
{
  m_queue.append( Entry{ address, reason, not_before_msecs, not_before_msecs, m_nextSequence++, is_retry,
                         announced || reason == DialReason::Discovery, m_prefixes.prefixOf( address.hostAddress() ), peer_uuid } );
}

void SmartDialer::refill( qint64 now_msecs )
{
  const qint64 elapsed_msecs = std::max<qint64>( 0, now_msecs - m_lastRefillMsecs );
  m_lastRefillMsecs = now_msecs;
  m_tokens = std::min<double>( m_config.burst, m_tokens + elapsed_msecs * m_config.refillPerSecond / 1000.0 );
}

bool SmartDialer::hasBudget() const noexcept
{
  return m_tokens >= 1.0 && m_inFlight < m_config.maxInFlight;
}

void SmartDialer::takeBudget() noexcept
{
  m_tokens -= 1.0;
  ++m_inFlight;
}

void SmartDialer::dropExpired( qint64 now_msecs )
{
  // Aged from the first moment it could leave, not from its request: a
  // discovery answer jittered by more than the maximum age (N above ~1300),
  // or a retry a whole backoff away, must not expire before its own turn.
  // Nor from notBeforeMsecs, which a postponement keeps pushing forward.
  m_queue.removeIf( [ this, now_msecs ]( const Entry& entry ) { return now_msecs - entry.firstDueMsecs > m_config.queueEntryMaxAgeMsecs; } );
}

qint64 SmartDialer::discoveryJitterMsecs( qint64 now_msecs )
{
  // A peak older than its window has lapsed: what is online now counts.
  if( now_msecs - m_peakOnlinePeersAtMsecs > m_config.discoveryJitterPeakWindowMsecs )
  {
    m_peakOnlinePeers = m_onlinePeers;
    m_peakOnlinePeersAtMsecs = now_msecs;
  }
  const int above = m_peakOnlinePeers - m_config.discoveryJitterAbovePeers;
  if( above <= 0 )
    return 0;

  const qint64 window_msecs = static_cast<qint64>( above ) * 1000 / m_config.discoveryJitterHandshakesPerSecond;
  if( window_msecs <= 0 )
    return 0;
  return m_randomBelow( static_cast<quint32>( std::min<qint64>( window_msecs, std::numeric_limits<quint32>::max() ) ) );
}

int SmartDialer::indexOf( const NetworkAddress& address ) const
{
  for( int index = 0; index < m_queue.size(); ++index )
  {
    if( m_queue.at( index ).address == address )
      return index;
  }
  return -1;
}

bool SmartDialer::isDueEntryAhead( DialReason reason, qint64 now_msecs ) const
{
  return std::ranges::any_of( m_queue, [ this, reason, now_msecs ]( const Entry& entry )
  {
    return entry.notBeforeMsecs <= now_msecs && !( reason < entry.reason )
        && prefixVerdictFor( entry, now_msecs ) == PrefixReachabilityMemory::Verdict::Dial;
  } );
}
