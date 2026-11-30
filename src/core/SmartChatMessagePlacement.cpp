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


#include "SmartChatMessagePlacement.h"

#include <QTimeZone>

#include <algorithm>

namespace
{

constexpr qint64 c_msecsPerDay = 24LL * 60 * 60 * 1000;

} // anonymous namespace

SmartChatMessagePlacement::SmartChatMessagePlacement( int max_plausible_age_days ) noexcept
  : m_maxPlausibleAgeDays( std::max( 0, max_plausible_age_days ) )
{
}

void SmartChatMessagePlacement::setMaxPlausibleAgeDays( int days ) noexcept
{
  m_maxPlausibleAgeDays = std::max( 0, days );
}

void SmartChatMessagePlacement::noteMessage( VNumber chat_id, const QDateTime& placed_at )
{
  if( !placed_at.isValid() )
    return;

  const qint64 placed_msecs = placed_at.toMSecsSinceEpoch();
  auto it = m_newestMsecsByChatId.find( chat_id );
  if( it == m_newestMsecsByChatId.end() )
    m_newestMsecsByChatId.insert( chat_id, placed_msecs );
  else if( placed_msecs > it.value() )
    it.value() = placed_msecs;
}

QDateTime SmartChatMessagePlacement::placeWritten( VNumber chat_id, const QDateTime& now )
{
  const QDateTime placed_at = arrival( chat_id, now );
  noteMessage( chat_id, placed_at );
  return placed_at;
}

QDateTime SmartChatMessagePlacement::placeReceived( VNumber chat_id, const QDateTime& now, const QDateTime& transmitted_at, const QDateTime& written_at )
{
  // The age comes off the arrival, floor included: on a machine whose own
  // clock is behind its history, a message that waited two hours still
  // lands two hours before one that did not.
  const QDateTime placed_at = arrival( chat_id, now ).addMSecs( -plausibleAgeMsecs( transmitted_at, written_at ) );
  noteMessage( chat_id, placed_at );
  return placed_at;
}

QDateTime SmartChatMessagePlacement::placeChange( const QDateTime& now, const QDateTime& transmitted_at, const QDateTime& changed_at, const QDateTime& floor ) const
{
  const QDateTime placed_at = now.addMSecs( -plausibleAgeMsecs( transmitted_at, changed_at ) );
  if( floor.isValid() && placed_at < floor )
    return floor;
  return placed_at;
}

QDateTime SmartChatMessagePlacement::arrival( VNumber chat_id, const QDateTime& now ) const
{
  const qint64 now_msecs = now.toMSecsSinceEpoch();
  const auto it = m_newestMsecsByChatId.constFind( chat_id );
  if( it == m_newestMsecsByChatId.constEnd() || now_msecs > it.value() )
    return now;

  return QDateTime::fromMSecsSinceEpoch( it.value() + 1, now.timeZone() ); // in the caller's own time zone: only the instant is this class's business
}

qint64 SmartChatMessagePlacement::plausibleAgeMsecs( const QDateTime& transmitted_at, const QDateTime& written_at ) const noexcept
{
  if( !transmitted_at.isValid() || !written_at.isValid() )
    return 0;

  // Both stamps are a peer's: their difference is taken unsigned, where any two have one.
  const qint64 transmitted_msecs = transmitted_at.toMSecsSinceEpoch();
  const qint64 written_msecs = written_at.toMSecsSinceEpoch();
  if( transmitted_msecs <= written_msecs )
    return 0; // a clock that jumped back between writing and transmitting -- see the class comment
  const quint64 age_msecs = static_cast<quint64>( transmitted_msecs ) - static_cast<quint64>( written_msecs );
  if( age_msecs > static_cast<quint64>( m_maxPlausibleAgeDays ) * static_cast<quint64>( c_msecsPerDay ) )
    return 0; // a clock that jumped forward -- see the class comment

  return static_cast<qint64>( age_msecs );
}
