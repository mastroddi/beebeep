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

#include "WindowsQuietProbe.h"
#include "Log.h"
#include "SmartWindowsQuietJudge.h"
#include "WindowsQuietReaderInterface.h"

WindowsQuietProbe::WindowsQuietProbe( WindowsQuietReaderInterface& reader, qint64 cache_msecs, QObject* parent )
 : QObject( parent ),
   m_reader( reader ),
   m_cacheMsecs( cache_msecs )
{
  setObjectName( QStringLiteral( "WindowsQuietProbe" ) );
}

bool WindowsQuietProbe::isQuiet()
{
  readIfOld();
  return m_isQuiet;
}

bool WindowsQuietProbe::isPersonAway()
{
  readIfOld();
  return m_isPersonAway;
}

void WindowsQuietProbe::readIfOld()
{
  if( m_sinceLastRead.isValid() && m_sinceLastRead.elapsed() < m_cacheMsecs )
    return;

  const WindowsQuietFacts facts = m_reader.read();
  m_sinceLastRead.start();
  m_isQuiet = SmartWindowsQuietJudge::isQuiet( facts );
  m_isPersonAway = SmartWindowsQuietJudge::isPersonAway( facts );

  const QString summary = facts.summary();
  if( summary != m_lastSummary )
  {
    m_lastSummary = summary;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "reads" << qPrintable( summary ) << "->" << ( m_isQuiet ? "quiet" : "sound allowed" );
  }
}
