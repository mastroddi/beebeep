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

#include "LegacyPeersNotice.h"

#include "CoreClient.h"
#include "Log.h"

#include <QSettings>

namespace
{
constexpr auto c_hiddenSettingsKey = "Network/LegacyUpdateNoticeHidden";
}

LegacyPeersNotice::LegacyPeersNotice( CoreClient& client, QSettings& settings, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_settings( settings )
{
  setObjectName( QStringLiteral( "LegacyPeersNotice" ) );
  connect( &m_client, &CoreClient::userConnected, this, &LegacyPeersNotice::refresh );
  connect( &m_client, &CoreClient::userDisconnected, this, &LegacyPeersNotice::refresh );
  connect( &m_client, &CoreClient::userUpdated, this, &LegacyPeersNotice::refresh );
  connect( &m_client, &CoreClient::pictureApplied, this, &LegacyPeersNotice::refresh );
  refresh();
}

void LegacyPeersNotice::close( bool dont_show_again )
{
  if( dont_show_again )
  {
    m_settings.setValue( QLatin1String( c_hiddenSettingsKey ), true );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "BeeBEEP 5.x notice hidden for good";
  }
  if( !m_due )
    return;
  m_due = false;
  emit dueChanged();
}

void LegacyPeersNotice::refresh()
{
  bool on_network = false;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  for( const User& user : m_client.state().users().remoteUsers() )
  {
    if( user.isLegacy() && user.status() == User::Online )
    {
      on_network = true;
      break;
    }
  }
#endif // a build without the bridge never meets a 5.x user
  if( on_network == m_peersOnNetwork )
    return;
  m_peersOnNetwork = on_network;
  emit peersOnNetworkChanged();

  if( on_network && !m_shownThisRun && !m_settings.value( QLatin1String( c_hiddenSettingsKey ), false ).toBool() )
  {
    m_shownThisRun = true;
    m_due = true;
    emit dueChanged();
  }
}
