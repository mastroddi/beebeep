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

#include "TrayHideNotice.h"
#include "Log.h"

#include <QSettings>

#include <utility>

namespace
{
constexpr auto c_shownSettingsKey = "SystemTray/HideNoticeShown";
}

TrayHideNotice::TrayHideNotice( QSettings& settings, ShowFunction show, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_show( std::move( show ) )
{
  setObjectName( QStringLiteral( "TrayHideNotice" ) );
}

bool TrayHideNotice::wasShown() const
{
  return m_settings.value( QLatin1String( c_shownSettingsKey ), false ).toBool();
}

bool TrayHideNotice::windowClosedAway( bool to_tray )
{
  if( !to_tray || wasShown() || !m_show )
    return false;
  switch( m_show( title(), text() ) )
  {
  case Delivery::Shown:
    m_settings.setValue( QLatin1String( c_shownSettingsKey ), true );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "said that BeeBEEP is still running, once";
    return false;
  case Delivery::InWindow:
    qCDebug( lcUi ) << qPrintable( objectName() ) << "the system cannot say that BeeBEEP is still running: the window says it";
    return true;
  case Delivery::Later:
    break;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "could not say that BeeBEEP is still running now: the next close tries again";
  return false;
}

void TrayHideNotice::saidInWindow()
{
  m_settings.setValue( QLatin1String( c_shownSettingsKey ), true );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the window said that BeeBEEP is still running, once";
}

QString TrayHideNotice::title()
{
  return tr( "BeeBEEP is still running" );
}

QString TrayHideNotice::text()
{
#if defined( Q_OS_WIN )
  // **Where the icon is, on Windows**: a new application's tray icon starts under the ^ arrow, out of sight.
  //: Shown once on Windows, the first time the window's close button sends BeeBEEP to the system tray; "^" is the taskbar's arrow that shows the hidden tray icons; "Quit" is the tray icon menu's own entry.
  return tr( "Messages keep arriving. BeeBEEP's icon is next to the clock, sometimes under the ^ arrow: click it to open BeeBEEP, or use Quit in its menu." );
#else
  //: Shown once, the first time the window's close button sends BeeBEEP to the system tray; "Quit" is the tray icon menu's own entry.
  return tr( "Messages keep arriving here. To quit, use Quit in this icon's menu." );
#endif
}
