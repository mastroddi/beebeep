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

#include "SmartTopBars.h"
#include "Log.h"

namespace
{
// Every one shown: what is shared or heard is never hidden.
const QStringList c_liveBars = {
  QStringLiteral( "sharingBar" ),
  QStringLiteral( "inCallBar" ),
  QStringLiteral( "miniAppSessionBar" ),
  QStringLiteral( "incomingRingStrip" ),
  QStringLiteral( "callingStrip" ),
};

// The most serious first: someone may be using this profile (critical, it
// ends when the other installation is gone), what stops everything, then
// what loses data or messages, then what only informs. The connection's problems before the
// clock: they hold messages now, while a wrong clock decides nothing by
// itself. The local network refused before "nobody is answering": it is
// that symptom's cause. Colleagues who moved to the new BeeBEEP after every
// connection problem: what they wrote waits for the person, but a
// connection that holds every message comes first; one up all day still
// counts them in its "+N", and closed it lets them through. The person's
// own 5.x open with the same profile just before them: a message may reach
// the 5.x instead, but every connection works.
const QStringList c_states = {
  QStringLiteral( "identityInUseBanner" ),
  QStringLiteral( "networkStartBanner" ),
  QStringLiteral( "offlineBanner" ),
  QStringLiteral( "dataFolderBanner" ),
  QStringLiteral( "settingsFileBanner" ),
  QStringLiteral( "databasePasswordBanner" ),
  QStringLiteral( "databasePasswordUnreadableBanner" ),
  QStringLiteral( "lowDiskBanner" ),
  QStringLiteral( "cacheUnavailableBanner" ),
  QStringLiteral( "localNetworkBanner" ),
  QStringLiteral( "connectionProblemsBanner" ),
  QStringLiteral( "firewallBanner" ),
  QStringLiteral( "bluetoothBanner" ),
  QStringLiteral( "legacyOwnProfileBanner" ),
  QStringLiteral( "firstKeysBanner" ),
  QStringLiteral( "clockBanner" ),
  QStringLiteral( "consoleBanner" ),
};

// The first first: a decision about contacts; who else of the computer may
// read the data, and who may read a copy of it (no keyring); then what can wait,
// the contacts of the old BeeBEEP left to bring, who on this network cannot reach us first, the administrator's old
// beebeep.rc, the update, and last that this is a beta: the update is the one
// with something to do.
const QStringList c_notices = {
  QStringLiteral( "dataFolderNotPrivateNotice" ),
  QStringLiteral( "keyringAbsentNotice" ),
  QStringLiteral( "crashNoticeBanner" ),
  QStringLiteral( "legacyImportOffer" ),
  QStringLiteral( "legacyPeersBanner" ),
  QStringLiteral( "legacyRcNotice" ),
  QStringLiteral( "newerVersionBanner" ),
  QStringLiteral( "betaNotice" ),
};
}

SmartTopBars::SmartTopBars( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "SmartTopBars" ) );
}

QStringList SmartTopBars::knownBars()
{
  return c_liveBars + c_states + c_notices;
}

QStringList SmartTopBars::barsOf( Kind kind )
{
  switch( kind )
  {
  case Kind::Live:
    return c_liveBars;
  case Kind::State:
    return c_states;
  case Kind::Notice:
    return c_notices;
  }
  return {};
}

bool SmartTopBars::setWanted( const QString& bar, bool wanted )
{
  if( !knownBars().contains( bar ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refuses a bar it has no rank for:" << bar;
    return false;
  }
  if( m_wanted.contains( bar ) == wanted )
    return true;
  const QStringList shown_before = shownBars();
  if( wanted )
    m_wanted.append( bar );
  else
  {
    m_wanted.removeAll( bar );
    m_closed.removeAll( bar ); // a new occurrence, if it comes back, is said again
  }
  if( moreStates() == 0 )
    m_statesUnfolded = false;
  const QStringList shown_now = shownBars();
  emit changed();
  if( wanted && c_states.contains( bar ) && !shown_now.contains( bar ) )
    emit stateFolded( bar );
  if( shown_now != shown_before )
    qCDebug( lcUi ) << qPrintable( objectName() ) << "shows" << shown_now;
  return true;
}

bool SmartTopBars::isWanted( const QString& bar ) const
{
  return m_wanted.contains( bar );
}

bool SmartTopBars::close( const QString& bar )
{
  if( !c_states.contains( bar ) && !c_notices.contains( bar ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refuses to close a bar that is no state nor notice:" << bar;
    return false;
  }
  if( !m_wanted.contains( bar ) || m_closed.contains( bar ) )
    return true;
  m_closed.append( bar );
  if( moreStates() == 0 )
    m_statesUnfolded = false;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "closes" << bar << "until its condition ends; shows" << shownBars();
  emit changed();
  return true;
}

bool SmartTopBars::isClosed( const QString& bar ) const
{
  return m_closed.contains( bar );
}

QStringList SmartTopBars::shownBars() const
{
  QStringList shown = openOf( Kind::Live );
  const QStringList states = openOf( Kind::State );
  shown += m_statesUnfolded ? states : states.mid( 0, 1 );
  shown += openOf( Kind::Notice ).mid( 0, 1 );
  return shown;
}

QString SmartTopBars::shownState() const
{
  const QStringList states = openOf( Kind::State );
  return states.isEmpty() ? QString() : states.first();
}

int SmartTopBars::moreStates() const noexcept
{
  int in_force = 0;
  for( const QString& bar : c_states )
    in_force += m_wanted.contains( bar ) && !m_closed.contains( bar ) ? 1 : 0;
  return in_force > 1 ? in_force - 1 : 0;
}

void SmartTopBars::toggleStates()
{
  if( moreStates() == 0 )
    return;
  m_statesUnfolded = !m_statesUnfolded;
  emit changed();
}

bool SmartTopBars::roomForTip() const
{
  return m_wanted.size() == m_closed.size(); // every closed bar is wanted
}

QStringList SmartTopBars::openOf( Kind kind ) const
{
  QStringList open;
  for( const QString& bar : barsOf( kind ) )
  {
    if( m_wanted.contains( bar ) && !m_closed.contains( bar ) )
      open.append( bar );
  }
  return open;
}
