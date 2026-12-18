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

#include "MessageRetention.h"

#include <array>
#include <limits>

namespace
{
constexpr int c_monthsOfSixMonths = 6;

/** The word of each rule, at its value. */
constexpr std::array<const char*, static_cast<size_t>( MessageRetention::Rule::NumRules )> c_ruleWords = { "Forever", "1Year", "6Months", "1Month", "UntilClose" };

/** How long each rule keeps a message, in days enough to order them: never by the rule's value, which is append-only. */
constexpr std::array<int, static_cast<size_t>( MessageRetention::Rule::NumRules )> c_ruleLengths = { std::numeric_limits<int>::max(), 365, 180, 30, 0 };
}

qint64 MessageRetention::dueBeforeMsecs( Rule rule, Moment moment, const QDateTime& now )
{
  if( moment == Moment::Closed )
    return rule == Rule::UntilClose ? c_everythingDue : c_nothingDue; // no date is read: the clock has no say
  if( !now.isValid() )
    return c_nothingDue;

  switch( rule )
  {
  case Rule::OneYear:
    return now.addYears( -1 ).toMSecsSinceEpoch();
  case Rule::SixMonths:
    return now.addMonths( -c_monthsOfSixMonths ).toMSecsSinceEpoch();
  case Rule::OneMonth:
    return now.addMonths( -1 ).toMSecsSinceEpoch();
  case Rule::Forever:
  case Rule::UntilClose:
  case Rule::NumRules:
    break;
  }
  return c_nothingDue;
}

bool MessageRetention::isPending( const Facts& facts ) noexcept
{
  return facts.isActOwed
      || facts.isFileOffered
      || facts.isInvitationOpen
      || facts.isPollOpen;
}

MessageRetention::Verdict MessageRetention::judge( const Facts& facts, int today_active_day, int pending_term_active_days ) noexcept
{
  if( facts.isUnread )
    return Verdict::Keep;
  if( facts.isUndelivered )
    return Verdict::Keep;
  if( facts.isStarred )
    return Verdict::Keep;
  if( facts.isPinned )
    return Verdict::Keep;
  if( facts.isTransferRunning )
    return Verdict::Keep;

  if( !isPending( facts ) )
    return Verdict::Delete;
  if( facts.pendingSinceActiveDay <= 0 )
    return Verdict::StartPending;
  if( pending_term_active_days > 0 && today_active_day - facts.pendingSinceActiveDay >= pending_term_active_days )
    return Verdict::Delete;
  return Verdict::KeepPending;
}

QString MessageRetention::wordOf( Rule rule )
{
  return QString::fromLatin1( rule < Rule::NumRules ? c_ruleWords.at( static_cast<size_t>( rule ) ) : c_ruleWords.front() );
}

MessageRetention::Rule MessageRetention::ruleFromWord( const QString& word, bool* ok )
{
  const QString wanted = word.trimmed();
  for( size_t i = 0; i < c_ruleWords.size(); ++i )
  {
    if( wanted.compare( QLatin1String( c_ruleWords.at( i ) ), Qt::CaseInsensitive ) != 0 )
      continue;
    if( ok != nullptr )
      *ok = true;
    return static_cast<Rule>( i );
  }
  if( ok != nullptr )
    *ok = false;
  return Rule::Forever;
}

MessageRetention::Rule MessageRetention::effectiveRule( Rule rule, bool is_mobile ) noexcept
{
  return is_mobile && rule == Rule::UntilClose ? Rule::Forever : rule;
}

MessageRetention::Rule MessageRetention::longerOf( Rule a, Rule b, bool is_mobile ) noexcept
{
  if( a >= Rule::NumRules || b >= Rule::NumRules )
    return Rule::Forever; // an error never deletes
  const auto length_of = [ is_mobile ]( Rule rule ) { return c_ruleLengths[ static_cast<size_t>( effectiveRule( rule, is_mobile ) ) ]; };
  return length_of( a ) >= length_of( b ) ? a : b;
}
