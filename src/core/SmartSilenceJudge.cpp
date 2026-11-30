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


#include "SmartSilenceJudge.h"

#include <algorithm>
#include <utility>

SmartSilenceJudge::SmartSilenceJudge( const KeepaliveConfig& config, MonotonicClock monotonic_msecs, RandomBelow random_below )
  : m_config( config )
  , m_monotonicMsecs( std::move( monotonic_msecs ) )
  , m_randomBelow( std::move( random_below ) )
{
}

void SmartSilenceJudge::setConfig( const KeepaliveConfig& config )
{
  m_config = config;
}

SmartSilenceJudge::Step SmartSilenceJudge::probeStarted( quint64 link_id, quint64 peer_id, const QString& interface_name, const QString& prefix,
                                                         qint64 msecs_since_write, const QList<LinkFacts>& interface_links, ProbeOrigin origin )
{
  Step step;
  if( m_judgments.contains( link_id ) )
    return step; // one question per link at a time: the open one goes on

  // Already "me": nobody is asked again -- the interface is what failed,
  // and the first byte read on it clears the state (onTick()).
  if( isMe( interface_name ) )
  {
    step.verdict = Verdict::Me;
    return step;
  }

  // The evidence rule: a byte from another peer on this interface after
  // the write proves our side works. Ages taken at the same instant by
  // the caller -- never stamps of two clocks.
  if( msecs_since_write >= 0 )
  {
    const bool read_after_write = std::ranges::any_of( interface_links, [ link_id, msecs_since_write ]( const LinkFacts& link )
    {
      return link.linkId != link_id && link.msecsSinceLastRead < msecs_since_write;
    } );
    if( read_after_write )
    {
      step.verdict = Verdict::Peer;
      step.isByEvidence = true;
      if( origin == ProbeOrigin::OwnWrite )
        noteReadBackedPeer( link_id, interface_name );
      return step;
    }
  }

  const qint64 now = m_monotonicMsecs();
  Judgment judgment;
  judgment.interfaceName = interface_name;
  judgment.peerId = peer_id;
  judgment.prefix = prefix;
  judgment.firstRoundAtMsecs = now;
  judgment.evidenceSinceMsecs = msecs_since_write >= 0 ? now - msecs_since_write : now;
  judgment.origin = origin;

  const QList<quint64> witnesses = chooseWitnesses( judgment, link_id, interface_links, m_config.witnessCount );
  if( witnesses.isEmpty() )
  {
    // Two peers in all, or nobody fit to ask: "peer", with no witness.
    // "Me" needs somebody to have been asked and to have said nothing.
    step.verdict = Verdict::Peer;
    return step;
  }

  for( quint64 witness : witnesses )
    judgment.asked.insert( witness );
  m_judgments.insert( link_id, judgment );
  step.pingLinks = witnesses;
  return step;
}

SmartSilenceJudge::Step SmartSilenceJudge::silenceConfirmed( quint64 link_id, const QList<LinkFacts>& interface_links )
{
  const auto it = m_judgments.find( link_id );
  if( it == m_judgments.end() )
    return Step();

  it->isSilenceConfirmed = true;
  const Step step = evaluate( link_id, *it, interface_links );
  if( step.verdict != Verdict::Pending )
    m_judgments.remove( link_id ); // a Me verdict has already dropped it with the rest of its interface
  return step;
}

SmartSilenceJudge::TickOutcome SmartSilenceJudge::onTick( const LinksOn& links_on )
{
  TickOutcome outcome;
  QHash<QString, QList<LinkFacts>> facts_by_interface;
  const auto facts_of = [ & ]( const QString& interface_name ) -> const QList<LinkFacts>&
  {
    auto it = facts_by_interface.find( interface_name );
    if( it == facts_by_interface.end() )
      it = facts_by_interface.insert( interface_name, links_on( interface_name ) );
    return *it;
  };

  const qint64 now = m_monotonicMsecs();

  // "Me" ends at the first byte read from anyone on the interface.
  const QStringList me_interfaces = m_meSinceMsecs.keys();
  for( const QString& interface_name : me_interfaces )
  {
    const qint64 msecs_in_me = now - m_meSinceMsecs.value( interface_name );
    const QList<LinkFacts>& links = facts_of( interface_name );
    if( std::ranges::any_of( links, [ msecs_in_me ]( const LinkFacts& link ) { return link.msecsSinceLastRead < msecs_in_me; } ) )
    {
      m_meSinceMsecs.remove( interface_name );
      outcome.interfacesCleared.append( interface_name );
    }
  }

  const QList<quint64> open_links = m_judgments.keys();
  for( quint64 link_id : open_links )
  {
    const auto it = m_judgments.find( link_id );
    if( it == m_judgments.end() )
      continue; // settled Me with its interface by an earlier one in this loop
    const QString interface_name = it->interfaceName;
    const Step step = evaluate( link_id, *it, facts_of( interface_name ) );
    if( step.verdict == Verdict::Pending )
    {
      outcome.pingLinks.append( step.pingLinks );
      continue;
    }

    m_judgments.remove( link_id );
    outcome.settled.append( Settled{ link_id, step.verdict } );
    if( step.verdict == Verdict::Me )
      outcome.interfacesEntered.append( interface_name );
  }

  // The second Ping's silence. Its own link must still be there and
  // must have read nothing since that Ping -- a byte from X ends it
  // (forget() usually has already, on its "responding again").
  const QList<quint64> confirming = m_confirmations.keys();
  for( quint64 link_id : confirming )
  {
    const auto it = m_confirmations.find( link_id );
    if( it == m_confirmations.end() || it->secondPingAtMsecs < 0 )
      continue;
    const qint64 msecs_since_ping = now - it->secondPingAtMsecs;
    if( msecs_since_ping < m_config.hintConfirmMsecs )
      continue;

    const QList<LinkFacts>& links = facts_of( it->interfaceName );
    const auto link = std::ranges::find_if( links, [ link_id ]( const LinkFacts& facts ) { return facts.linkId == link_id; } );
    if( link != links.end() && link->msecsSinceLastRead >= msecs_since_ping )
      outcome.confirmed.append( link_id );
    m_confirmations.erase( it );
  }
  return outcome;
}

bool SmartSilenceJudge::reportGiven( quint64 link_id )
{
  const auto it = m_confirmations.find( link_id );
  if( it == m_confirmations.end() || it->secondPingAtMsecs >= 0 )
    return false;
  it->secondPingAtMsecs = m_monotonicMsecs();
  return true;
}

bool SmartSilenceJudge::isConfirming( quint64 link_id ) const noexcept
{
  return m_confirmations.contains( link_id );
}

void SmartSilenceJudge::noteReadBackedPeer( quint64 link_id, const QString& interface_name )
{
  // Sending hints off: nothing to confirm, and no second Ping either.
  if( m_config.hintMaxRecipients <= 0 )
    return;
  m_confirmations.insert( link_id, Confirmation{ interface_name, -1 } );
}

SmartSilenceJudge::Step SmartSilenceJudge::evaluate( quint64 link_id, Judgment& judgment, const QList<LinkFacts>& interface_links )
{
  Step step;
  const qint64 now = m_monotonicMsecs();

  // **A read is a read**: any byte on the interface since the write --
  // a witness's Pong, whoever asked it, or any other peer's traffic.
  const qint64 msecs_since_evidence_start = now - judgment.evidenceSinceMsecs;
  const bool anything_read = std::ranges::any_of( interface_links, [ link_id, msecs_since_evidence_start ]( const LinkFacts& link )
  {
    return link.linkId != link_id && link.msecsSinceLastRead < msecs_since_evidence_start;
  } );
  if( anything_read )
  {
    step.verdict = Verdict::Peer;
    if( judgment.origin == ProbeOrigin::OwnWrite )
      noteReadBackedPeer( link_id, judgment.interfaceName );
    return step;
  }

  // X may still answer: nothing is decided before its own silence is.
  if( !judgment.isSilenceConfirmed )
    return step;

  if( judgment.secondRoundAtMsecs < 0 )
  {
    if( now - judgment.firstRoundAtMsecs < m_config.witnessTimeoutMsecs )
      return step;

    // The first round said nothing. "Me" silences everybody, so it gets
    // the most evidence there is: a second, larger round first.
    const QList<quint64> witnesses = chooseWitnesses( judgment, link_id, interface_links, m_config.witnessSecondRoundSize );
    if( !witnesses.isEmpty() )
    {
      for( quint64 witness : witnesses )
        judgment.asked.insert( witness );
      judgment.secondRoundAtMsecs = now;
      step.pingLinks = witnesses;
      return step;
    }
  }
  else if( now - judgment.secondRoundAtMsecs < m_config.witnessTimeoutMsecs )
  {
    return step;
  }

  // A copy: enterMe() drops this very judgment, and the name with it.
  const QString interface_name = judgment.interfaceName;
  enterMe( interface_name );
  step.verdict = Verdict::Me;
  return step;
}

void SmartSilenceJudge::enterMe( const QString& interface_name )
{
  if( !m_meSinceMsecs.contains( interface_name ) )
    m_meSinceMsecs.insert( interface_name, m_monotonicMsecs() );

  // Every other open question on the interface has the same answer: the
  // caller holds their reports for as long as "me" lasts. And nobody is
  // sure of anything on it any more.
  m_judgments.removeIf( [ &interface_name ]( const QHash<quint64, Judgment>::iterator& it ) { return it->interfaceName == interface_name; } );
  m_confirmations.removeIf( [ &interface_name ]( const QHash<quint64, Confirmation>::iterator& it ) { return it->interfaceName == interface_name; } );
}

QList<quint64> SmartSilenceJudge::chooseWitnesses( const Judgment& judgment, quint64 link_id, const QList<LinkFacts>& interface_links, int how_many )
{
  QList<const LinkFacts*> candidates;
  for( const LinkFacts& link : interface_links )
  {
    if( link.linkId == link_id || link.peerId == judgment.peerId || link.isSilent || link.msecsSinceLastRead > m_config.witnessRecentReadMsecs
        || judgment.asked.contains( link.linkId ) || m_judgments.contains( link.linkId ) )
      continue;
    candidates.append( &link );
  }

  // **Diverse, then random**: the first witness from X's own prefix when
  // there is one, every next one from a prefix not used yet while any is
  // on offer -- a failure shared by one switch or one subnet must not
  // look like "me" -- and at random within that, so the same peers are
  // not everybody's witnesses.
  QList<quint64> chosen;
  QSet<QString> used_prefixes;
  while( chosen.size() < how_many && !candidates.isEmpty() )
  {
    QList<qsizetype> pool;
    for( qsizetype i = 0; i < candidates.size(); ++i )
    {
      const bool preferred = chosen.isEmpty() ? candidates.at( i )->prefix == judgment.prefix : !used_prefixes.contains( candidates.at( i )->prefix );
      if( preferred )
        pool.append( i );
    }
    if( pool.isEmpty() )
    {
      for( qsizetype i = 0; i < candidates.size(); ++i )
        pool.append( i );
    }

    const qsizetype picked = pool.at( static_cast<qsizetype>( m_randomBelow( static_cast<quint32>( pool.size() ) ) ) );
    chosen.append( candidates.at( picked )->linkId );
    used_prefixes.insert( candidates.at( picked )->prefix );
    candidates.removeAt( picked );
  }
  return chosen;
}

bool SmartSilenceJudge::forget( quint64 link_id )
{
  m_confirmations.remove( link_id );
  return m_judgments.remove( link_id );
}

int SmartSilenceJudge::forgiveLateTick()
{
  // We were not looking: nobody can be sure of anybody either.
  m_confirmations.clear();
  const int dropped = static_cast<int>( m_judgments.size() );
  m_judgments.clear();
  return dropped;
}

bool SmartSilenceJudge::forgetInterface( const QString& interface_name )
{
  m_judgments.removeIf( [ &interface_name ]( const QHash<quint64, Judgment>::iterator& it ) { return it->interfaceName == interface_name; } );
  m_confirmations.removeIf( [ &interface_name ]( const QHash<quint64, Confirmation>::iterator& it ) { return it->interfaceName == interface_name; } );
  return m_meSinceMsecs.remove( interface_name );
}

QStringList SmartSilenceJudge::reset()
{
  const QStringList was_me = m_meSinceMsecs.keys();
  m_judgments.clear();
  m_confirmations.clear();
  m_meSinceMsecs.clear();
  return was_me;
}

bool SmartSilenceJudge::hasOpenJudgment( quint64 link_id ) const noexcept
{
  return m_judgments.contains( link_id );
}

bool SmartSilenceJudge::hasOpenJudgmentOn( const QString& interface_name ) const noexcept
{
  return std::ranges::any_of( m_judgments, [ &interface_name ]( const Judgment& judgment ) { return judgment.interfaceName == interface_name; } );
}

bool SmartSilenceJudge::isMe( const QString& interface_name ) const noexcept
{
  return m_meSinceMsecs.contains( interface_name );
}

QStringList SmartSilenceJudge::meInterfaces() const
{
  return m_meSinceMsecs.keys();
}

int SmartSilenceJudge::openJudgmentCount() const noexcept
{
  return static_cast<int>( m_judgments.size() );
}

QList<quint64> SmartSilenceJudge::openJudgmentLinks() const
{
  return m_judgments.keys();
}
