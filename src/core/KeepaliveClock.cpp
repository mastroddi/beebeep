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


#include "KeepaliveClock.h"

KeepaliveClock::KeepaliveClock()
{
  reset();
}

void KeepaliveClock::reset() noexcept
{
  m_monotonicClock.start();
  m_lastReadAtMsecs = m_monotonicClock.elapsed();
  m_probeStartedAtMsecs = m_lastReadAtMsecs;
  m_unansweredWriteAtMsecs = -1;
  m_latestActivityDateTime = QDateTime::currentDateTimeUtc();
  m_probeState = ProbeState::Idle;
  m_respondingAgainPending = false;
}

void KeepaliveClock::noteRead() noexcept
{
  m_lastReadAtMsecs = m_monotonicClock.elapsed();
  m_unansweredWriteAtMsecs = -1;
  m_latestActivityDateTime = QDateTime::currentDateTimeUtc();

  // The peer spoke: whatever was being waited for has been answered. A
  // recovery is only worth reporting if the silence was reported first.
  if( m_probeState == ProbeState::NotResponding )
    m_respondingAgainPending = true;

  m_probeState = ProbeState::Idle;
}

void KeepaliveClock::noteAnswerExpectingWrite() noexcept
{
  if( m_unansweredWriteAtMsecs < 0 )
    m_unansweredWriteAtMsecs = m_monotonicClock.elapsed(); // the first one since the last read: later ones never postpone it

  if( m_probeState != ProbeState::Idle )
    return; // a probe is already running: a second question does not restart the first one's deadline

  m_probeState = ProbeState::Armed;
  m_probeStartedAtMsecs = m_monotonicClock.elapsed();
}

void KeepaliveClock::notePingSent() noexcept
{
  // **A Ping does not undo NotResponding**: only the peer can, by
  // speaking. The keepalive re-sends a Ping every pingRetryIntervalMsecs
  // for as long as the silence lasts, so a retry that dropped back into
  // Probing would cross probeSilenceMsecs again and report the same peer
  // not responding every few seconds, for as long as it stays dead.
  if( m_probeState == ProbeState::NotResponding )
    return;

  // Otherwise, whoever sent it -- the probe or the idle keepalive -- the
  // question on the wire is now the Ping, and its own silence is what is
  // being measured.
  m_probeState = ProbeState::Probing;
  m_probeStartedAtMsecs = m_monotonicClock.elapsed();
}

void KeepaliveClock::restartProbe() noexcept
{
  if( m_probeState == ProbeState::Idle )
    return;

  m_probeState = ProbeState::Armed;
  m_probeStartedAtMsecs = m_monotonicClock.elapsed();
}

qint64 KeepaliveClock::msecsSinceLastRead() const noexcept
{
  if( !m_monotonicClock.isValid() )
    return 0;

  return m_monotonicClock.elapsed() - m_lastReadAtMsecs;
}

qint64 KeepaliveClock::msecsSinceUnansweredWrite() const noexcept
{
  if( m_unansweredWriteAtMsecs < 0 || !m_monotonicClock.isValid() )
    return -1;

  return m_monotonicClock.elapsed() - m_unansweredWriteAtMsecs;
}

bool KeepaliveClock::probePingIsDue( qint64 probe_silence_msecs ) const noexcept
{
  if( m_probeState != ProbeState::Armed )
    return false;

  // "Nothing read **since the write**" needs no comparison of stamps:
  // noteRead() leaves every state in Idle, so being in Armed at all is
  // the proof. **Deliberately not `m_lastReadAtMsecs < m_probeStartedAtMsecs`**
  // -- the two are taken from the same millisecond clock and a write
  // issued in the same millisecond as the last read compares equal, which
  // would silently disable the whole probe: never order two events by a
  // millisecond.
  return m_monotonicClock.elapsed() - m_probeStartedAtMsecs >= probe_silence_msecs;
}

bool KeepaliveClock::takeNotRespondingTransition( qint64 probe_silence_msecs ) noexcept
{
  if( m_probeState != ProbeState::Probing )
    return false;

  // Being in Probing is itself "nothing read since the Ping": a Pong, or
  // any other byte, would have taken noteRead()'s path back to Idle. See
  // probePingIsDue() on why this is not a comparison of two stamps.
  if( m_monotonicClock.elapsed() - m_probeStartedAtMsecs < probe_silence_msecs )
    return false;

  m_probeState = ProbeState::NotResponding;
  return true;
}

bool KeepaliveClock::takeRespondingAgainTransition() noexcept
{
  if( !m_respondingAgainPending )
    return false;

  m_respondingAgainPending = false;
  return true;
}
