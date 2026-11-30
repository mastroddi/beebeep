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

#include "KeyringAbsentNotice.h"

#include "CoreClient.h"
#include "Log.h"

#include <QCoreApplication>
#include <QSettings>

namespace
{
constexpr auto c_hiddenSettingsKey = "Security/KeyringAbsentNoticeHidden";
}

KeyringAbsentNotice::KeyringAbsentNotice( CoreClient& client, QSettings& settings, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_settings( settings )
{
  setObjectName( QStringLiteral( "KeyringAbsentNotice" ) );
  connect( &m_client, &CoreClient::dataFolderPrivacyChanged, this, &KeyringAbsentNotice::refresh );
  refresh();
}

bool KeyringAbsentNotice::isShownAtStart() const
{
  return !m_settings.value( QLatin1String( c_hiddenSettingsKey ), false ).toBool();
}

void KeyringAbsentNotice::setShownAtStart( bool shown )
{
  if( shown == isShownAtStart() )
    return;
  if( shown )
    m_settings.remove( QLatin1String( c_hiddenSettingsKey ) );
  else
    m_settings.setValue( QLatin1String( c_hiddenSettingsKey ), true );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the notice is" << ( shown ? "shown" : "not shown" ) << "at a start";
  emit shownAtStartChanged();
}

QString KeyringAbsentNotice::text() const
{
  //: The notice when the computer has no keyring (GNOME Keyring, KWallet and the like are the system's password stores). %1 is the application's name.
  return tr( "This computer has no keyring, so %1 keeps the key to your data in your settings file, readable only by you. Whoever copies your data folder can read your messages. "
             "To keep the key in a keyring, install one (such as GNOME Keyring or KWallet) and restart %1." ).arg( QCoreApplication::applicationName() );
}

void KeyringAbsentNotice::close( bool dont_show_again )
{
  if( dont_show_again )
    setShownAtStart( false );
  if( !m_due )
    return;
  m_due = false;
  emit dueChanged();
}

void KeyringAbsentNotice::refresh()
{
  const bool without_keyring = m_client.state().app().isMasterWithoutKeyring();
  if( !without_keyring && !isShownAtStart() )
    setShownAtStart( true ); // a keyring now: if it ever goes, the notice is news again
  if( without_keyring == m_withoutKeyring )
    return;
  m_withoutKeyring = without_keyring;
  emit withoutKeyringChanged();

  if( without_keyring && !m_shownThisRun && isShownAtStart() )
  {
    m_shownThisRun = true;
    m_due = true;
    emit dueChanged();
  }
}
