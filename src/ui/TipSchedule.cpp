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

#include "TipSchedule.h"

namespace
{
QString firstNotSeen( const QStringList& tip_ids, const QStringList& seen_ids )
{
  for( const QString& tip_id : tip_ids )
  {
    if( !seen_ids.contains( tip_id ) )
      return tip_id;
  }
  return QString();
}
}

QString TipSchedule::atStart( const QStringList& tip_ids, const QStringList& seen_ids, bool enabled, const QDate& last_shown_day, const QDate& today )
{
  if( !enabled || ( last_shown_day.isValid() && last_shown_day == today ) )
    return QString();
  return firstNotSeen( tip_ids, seen_ids );
}

QString TipSchedule::onDemand( const QStringList& tip_ids, const QStringList& seen_ids, bool* p_all_seen )
{
  const QString next = firstNotSeen( tip_ids, seen_ids );
  const bool all_seen = next.isEmpty() && !tip_ids.isEmpty();
  if( p_all_seen )
    *p_all_seen = all_seen;
  return all_seen ? tip_ids.first() : next;
}
