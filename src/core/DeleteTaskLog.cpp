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



#include "DeleteTaskLog.h"
#include "Log.h"

#include <algorithm>
#include <utility>

namespace
{

/** @brief bytes as megabytes with one decimal, for a line. */
QString megabytes( qint64 bytes )
{
  return QString::number( static_cast<double>( bytes ) / ( 1024.0 * 1024.0 ), 'f', 1 );
}

} // anonymous namespace

DeleteTaskLog::DeleteTaskLog( MonotonicClock monotonic_msecs, WallClock wall_time )
 : m_now( std::move( monotonic_msecs ) ),
   m_wallTime( std::move( wall_time ) )
{
  m_spanStartedAt = m_now();
  m_span.sinceWallTime = m_wallTime();
}

void DeleteTaskLog::setLogFromMsecs( int msecs ) noexcept
{
  m_logFromMsecs = std::max( 0, msecs );
}

int DeleteTaskLog::logFromMsecs() const noexcept
{
  return m_logFromMsecs;
}

bool DeleteTaskLog::note( const Measured& measured )
{
  m_lastNoted = measured;
  ++m_span.tasks;
  m_span.totalMsecs += measured.msecs;
  m_span.longestMsecs = std::max( m_span.longestMsecs, measured.msecs );
  m_span.pagesFreed += std::max<qint64>( 0, measured.pagesFreed );
  m_span.secureDelete = measured.secureDelete;

  if( measured.msecs < m_logFromMsecs && measured.pagesFreed < c_bigDeletePages )
    return false;
  qCInfo( lcDatabase ) << qPrintable( lineFor( measured ) );
  return true;
}

std::optional<DeleteTaskLog::Summary> DeleteTaskLog::summarizeIfDue()
{
  if( m_now() - m_spanStartedAt < c_summaryEveryMsecs )
    return std::nullopt;
  return closeSpan();
}

std::optional<DeleteTaskLog::Summary> DeleteTaskLog::summarizeNow()
{
  return closeSpan();
}

std::optional<DeleteTaskLog::Summary> DeleteTaskLog::closeSpan()
{
  std::optional<Summary> written;
  if( m_span.tasks > 0 )
  {
    qCInfo( lcDatabase ) << qPrintable( lineFor( m_span ) );
    written = m_span;
  }
  m_span = Summary();
  m_spanStartedAt = m_now();
  m_span.sinceWallTime = m_wallTime();
  return written;
}

QString DeleteTaskLog::lineFor( const Measured& measured )
{
  return QStringLiteral( "deleted %1: %2 row(s) in %3 ms, %4 page(s) freed, secure delete %5, WAL %6 / %7 / %8 MB (before / peak / after)" )
    .arg( QLatin1String( kindName( measured.kind ) ) )
    .arg( measured.rows )
    .arg( measured.msecs )
    .arg( measured.pagesFreed )
    .arg( measured.secureDelete ? QStringLiteral( "on" ) : QStringLiteral( "off" ) )
    .arg( megabytes( measured.walBeforeBytes ), megabytes( measured.walPeakBytes ), megabytes( measured.walAfterBytes ) );
}

QString DeleteTaskLog::lineFor( const Summary& summary )
{
  return QStringLiteral( "deletes since %1: %2 task(s), %3 ms in all, longest %4 ms, %5 page(s) freed, secure delete %6" )
    .arg( summary.sinceWallTime )
    .arg( summary.tasks )
    .arg( summary.totalMsecs )
    .arg( summary.longestMsecs )
    .arg( summary.pagesFreed )
    .arg( summary.secureDelete ? QStringLiteral( "on" ) : QStringLiteral( "off" ) );
}

const char* DeleteTaskLog::kindName( Kind kind ) noexcept
{
  switch( kind )
  {
  case Kind::Conversation:
    return "a conversation";
  case Kind::Message:
    return "a message";
  case Kind::Archive:
    return "a 5.x archive";
  case Kind::VoiceNote:
    return "a voice note";
  case Kind::VaultSweep:
    return "the vault's unnamed entries";
  }
  return "something";
}
