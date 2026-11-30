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


#include "DataFolderPrivacyNotice.h"

#include "CoreClient.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace
{
constexpr auto c_closedForSettingsKey = "DataFolder/NotPrivateNoticeClosedFor";
}

DataFolderPrivacyNotice::DataFolderPrivacyNotice( CoreClient& client, QSettings& settings, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_settings( settings ),
   m_folder( QDir::cleanPath( QFileInfo( settings.fileName() ).absolutePath() ) )
{
  setObjectName( QStringLiteral( "DataFolderPrivacyNotice" ) );
  connect( &m_client, &CoreClient::dataFolderPrivacyChanged, this, &DataFolderPrivacyNotice::refresh );
  refresh();
}

QString DataFolderPrivacyNotice::folder() const
{
  return QDir::toNativeSeparators( m_folder );
}

void DataFolderPrivacyNotice::close()
{
  if( !m_due )
    return;
  m_settings.setValue( QLatin1String( c_closedForSettingsKey ), m_folder );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "closed for" << qPrintable( LogText::ownPath( m_folder ) ) << "-- not said again while it stays not private";
  m_due = false;
  emit dueChanged();
}

void DataFolderPrivacyNotice::refresh()
{
  const bool not_private = m_client.state().app().isDataFolderNotPrivate();
  m_keyKeptWithData = m_client.state().app().isMasterKeptWithData();
  const bool said = not_private || m_keyKeptWithData;
  const QString closed_for = m_settings.value( QLatin1String( c_closedForSettingsKey ) ).toString();
  if( !said && !closed_for.isEmpty() )
    m_settings.remove( QLatin1String( c_closedForSettingsKey ) ); // private in between: a later failure is news again

  const bool due = said && closed_for != m_folder;
  if( due == m_due )
    return;
  m_due = due;
  emit dueChanged();
}
