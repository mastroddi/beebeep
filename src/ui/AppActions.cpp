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


#include "AppActions.h"
#include "ShortcutSettings.h"

#include <QCoreApplication>

AppActions::AppActions( QObject* parent )
 : QObject( parent ),
   //: A button: the verb.
   mp_show( new AppAction( tr( "Show" ), QKeySequence::UnknownKey, this ) ),
   mp_settings( new AppAction( tr( "Settings..." ), QKeySequence::Preferences, this ) ),
   mp_about( new AppAction( tr( "About %1" ).arg( QCoreApplication::applicationName() ), QKeySequence::UnknownKey, this ) ),
   //: The "?" menu's entry ("Help" on macOS): shows the next tip on the Chats list now, tips on or off.
   mp_tipOfTheDay( new AppAction( tr( "Tip of the day" ), QKeySequence::UnknownKey, this ) ),
   mp_importLegacy( new AppAction( tr( "Import from BeeBEEP 5.x..." ), QKeySequence::UnknownKey, this ) ),
   //: The File menu's and Settings > Data's entry: opens the backup's dialog.
   mp_backUp( new AppAction( tr( "Back up..." ), QKeySequence::UnknownKey, this ) ),
   //: The File menu's and Settings > Data's entry: picks a backup file to restore.
   mp_restoreBackup( new AppAction( tr( "Restore from a backup file..." ), QKeySequence::UnknownKey, this ) ),
   mp_fileTransfers( new AppAction( tr( "File transfers" ), QKeySequence::UnknownKey, this ) ),
   mp_openResourceFolder( new AppAction( tr( "Open resource folder" ), QKeySequence::UnknownKey, this ) ),
   mp_openDataFolder( new AppAction( tr( "Open data folder" ), QKeySequence::UnknownKey, this ) ),
   mp_find( new AppAction( tr( "Find..." ), QKeySequence::Find, this ) ),
   mp_presetMessages( new AppAction( tr( "Preset messages" ), QKeySequence(), this ) ), // no key until applyShortcuts() gives one
   mp_hide( new AppAction( tr( "Hide %1" ).arg( QCoreApplication::applicationName() ), QKeySequence(), this ) ), // no key until applyShortcuts() gives one
   //: The macOS menu bar's File entry, as every Mac application names it: closes the window, BeeBEEP stays.
   mp_closeWindow( new AppAction( tr( "Close Window" ), QKeySequence::Close, this ) ),
   mp_quit( new AppAction( tr( "Quit" ), QKeySequence::Quit, this ) )
{
  setObjectName( QStringLiteral( "AppActions" ) );
  // The menu bar's icons, one per command, from the app's own set.
  mp_show->setIconName( QStringLiteral( "eye" ) );
  mp_settings->setIconName( QStringLiteral( "settings" ) );
  mp_about->setIconName( QStringLiteral( "info" ) );
  mp_tipOfTheDay->setIconName( QStringLiteral( "bulb" ) );
  mp_importLegacy->setIconName( QStringLiteral( "arrow-down" ) );
  mp_backUp->setIconName( QStringLiteral( "file" ) );
  mp_restoreBackup->setIconName( QStringLiteral( "unarchive" ) );
  mp_fileTransfers->setIconName( QStringLiteral( "transfer" ) );
  mp_openResourceFolder->setIconName( QStringLiteral( "folder" ) );
  mp_openDataFolder->setIconName( QStringLiteral( "folder" ) );
  mp_find->setIconName( QStringLiteral( "search" ) );
  mp_presetMessages->setIconName( QStringLiteral( "preset-message" ) );
  mp_hide->setIconName( QStringLiteral( "eye-off" ) );
  mp_closeWindow->setIconName( QStringLiteral( "close" ) );
  mp_quit->setIconName( QStringLiteral( "close" ) );
  updateEnabled();
}

void AppActions::setShellReady( bool ready )
{
  if( m_shellReady == ready )
    return;

  m_shellReady = ready;
  updateEnabled();
  emit shellReadyChanged();
}

void AppActions::setLegacyImportAvailable( bool available )
{
  if( m_legacyImportAvailable == available )
    return;

  m_legacyImportAvailable = available;
  updateEnabled();
  emit legacyImportAvailableChanged();
}

void AppActions::setBackupAvailable( bool available )
{
  if( m_backupAvailable == available )
    return;

  m_backupAvailable = available;
  updateEnabled();
  emit backupAvailableChanged();
}

void AppActions::setBackupRunning( bool running )
{
  if( m_backupRunning == running )
    return;

  m_backupRunning = running;
  updateEnabled();
}

void AppActions::applyShortcuts( const ShortcutSettings& shortcuts )
{
  mp_hide->setKeySequence( shortcuts.isEnabled() ? shortcuts.key( QLatin1String( ShortcutSettings::c_hideToTray ) ) : QKeySequence() );
  mp_presetMessages->setKeySequence( shortcuts.isEnabled() ? shortcuts.key( QLatin1String( ShortcutSettings::c_presetMessages ) ) : QKeySequence() );
}

void AppActions::requestApp( const QString& plugin_id, bool with_others )
{
  if( m_shellReady && !plugin_id.isEmpty() )
    emit appRequested( plugin_id, with_others );
}

void AppActions::updateEnabled()
{
  mp_show->setEnabled( true );
  mp_hide->setEnabled( true );
  mp_closeWindow->setEnabled( true );
  mp_quit->setEnabled( true );
  mp_openResourceFolder->setEnabled( true );
  mp_openDataFolder->setEnabled( true );
  mp_settings->setEnabled( m_shellReady );
  mp_about->setEnabled( m_shellReady );
  mp_tipOfTheDay->setEnabled( m_shellReady );
  mp_find->setEnabled( m_shellReady );
  mp_presetMessages->setEnabled( m_shellReady );
  mp_fileTransfers->setEnabled( m_shellReady );
  mp_importLegacy->setEnabled( m_shellReady && m_legacyImportAvailable );
  mp_backUp->setEnabled( m_shellReady && m_backupAvailable );
  mp_restoreBackup->setEnabled( m_shellReady && m_backupAvailable && !m_backupRunning );
}
