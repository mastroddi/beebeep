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


#include "SmartOutbox.h"

SmartOutbox::SmartOutbox( const OutboxConfig& config )
  : m_config( config )
{
}

SmartOutbox::Verdict SmartOutbox::post( VNumber recipient_id, const Message& message, Kind kind, Reach reach, std::optional<SmartSendClass::Class> send_class_hint )
{
  // A state is owed once, the newest, where the older copy was queued --
  // see the class comment.
  const auto same_type = [ &message ]( const Message& queued ) { return queued.type() == message.type(); };
  if( !isState( message ) || !m_queues.replaceFirst( recipient_id, OutboxEntry{ message, send_class_hint }, same_type ) )
    m_queues.enqueue( recipient_id, message, send_class_hint );

  // The whole rule, and the only place it is written: one recipient who
  // can be reached right now, with somebody waiting for this, goes now;
  // everything else waits for the tick. See the class comment for what
  // each of the three kinds means and what the alternatives cost.
  if( kind == Kind::Fresh && reach == Reach::Direct )
    return Verdict::SendNow;

  // Through a relay, now as well -- while this tick's budget lasts, and
  // still asking for the dial that would make the recipient direct. The
  // whole queue leaves with it, in order, so a message over the budget is
  // never overtaken by a later one to the same recipient.
  if( kind == Kind::Fresh && reach == Reach::ThroughRelay )
  {
    // Charged by what reaches the hop: the recipient's whole queue.
    const int envelopes = m_queues.countFor( recipient_id );
    if( m_relayedFreshSendsThisTick + envelopes <= m_config.maxRelayedFreshSendsPerTick )
    {
      m_relayedFreshSendsThisTick += envelopes;
      return Verdict::SendNowAndDial;
    }

    // Over the budget, somebody is still waiting on it: first in line at
    // the next tick, never behind every fan-out queued before it -- that
    // queue is the wait this rule exists to remove.
    m_queues.requeueFront( recipient_id, m_queues.takeEntriesFor( recipient_id ) );
    return Verdict::QueuedAndDial;
  }

  // Not reachable directly now: only new demand is worth a dial. Backlog
  // is catch-up -- its retries would dial for ever.
  return reach != Reach::Direct && kind != Kind::Backlog ? Verdict::QueuedAndDial : Verdict::Queued;
}

void SmartOutbox::sentOutside( VNumber recipient_id, const Message& message )
{
  // The exchange states our current preferences too, by their digest: the
  // peer holds them already or is sent them whole on its answer.
  const Message::Type stated = message.type() == Message::Type::PreferencesExchange ? Message::Type::UserPreferences : message.type();
  if( isState( Message( stated ) ) )
    m_queues.removeIf( recipient_id, [ stated ]( const Message& queued ) { return queued.type() == stated; } );
}

bool SmartOutbox::isState( const Message& message ) noexcept
{
  return message.type() == Message::Type::UserPreferences;
}

SmartOutbox::Verdict SmartOutbox::recipientReached( VNumber recipient_id, bool by_a_dial_for_its_queue ) const
{
  return by_a_dial_for_its_queue && m_queues.countFor( recipient_id ) > 0 ? Verdict::SendNow : Verdict::Queued;
}

void SmartOutbox::startTick() noexcept
{
  m_relayedFreshSendsThisTick = 0;
}

int SmartOutbox::drainForTick( const std::function<bool( VNumber )>& deliver_to )
{
  int served = 0;

  // recipientsToServe() is a snapshot: deliver_to() empties queues and
  // may add to others (a receipt written while draining), and iterating
  // the live order while it changes underneath would be undefined.
  const QList<VNumber> order = recipientsToServe();
  for( VNumber recipient_id : order )
  {
    if( served >= m_config.maxUsersDrainedPerTick )
      break;

    // Only a recipient really served counts: one that cannot be drained
    // keeps its place, and the next tick finds it in the same spot --
    // see the class comment on why counting attempts instead would let
    // a few offline peers block everyone behind them.
    if( deliver_to( recipient_id ) )
      ++served;
  }

  return served;
}
