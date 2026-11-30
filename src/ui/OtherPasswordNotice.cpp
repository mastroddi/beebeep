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

#include "OtherPasswordNotice.h"

#include "CoreClient.h"
#include "Log.h"

#include <QStringList>

namespace
{
constexpr int c_titleAddresses = 3; // more would not fit a phone's line: the count says the rest
}

OtherPasswordNotice::OtherPasswordNotice( CoreClient& client, bool allowed, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_allowed( allowed )
{
  setObjectName( QStringLiteral( "OtherPasswordNotice" ) );
  connect( &m_client, &CoreClient::otherPasswordHostsChanged, this, &OtherPasswordNotice::refresh );
  refresh();
}

int OtherPasswordNotice::count() const
{
  return static_cast<int>( m_client.state().app().otherPasswordHosts().size() );
}

QString OtherPasswordNotice::title() const
{
  const QStringList& hosts = m_client.state().app().otherPasswordHosts();
  QString title = hosts.mid( 0, c_titleAddresses ).join( QStringLiteral( ", " ) );
  if( hosts.size() > c_titleAddresses )
    title += QStringLiteral( ", \u2026" );
  return title;
}

void OtherPasswordNotice::close()
{
  if( !m_due )
    return;
  m_closed = true;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "closed: not said again in this run";
  refresh();
}

void OtherPasswordNotice::refresh()
{
  m_due = m_allowed && !m_closed && count() > 0;
  emit changed(); // the list may change while the notice stays due
}
