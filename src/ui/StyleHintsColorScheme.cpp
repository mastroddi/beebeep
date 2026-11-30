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

#include "StyleHintsColorScheme.h"

#include <QGuiApplication>
#include <QStyleHints>

#if defined( Q_OS_ANDROID )
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace
{

#if defined( Q_OS_ANDROID )
constexpr jint c_uiModeNightMask = 0x30; // Configuration.UI_MODE_NIGHT_MASK
constexpr jint c_uiModeNightYes = 0x20;  // Configuration.UI_MODE_NIGHT_YES

/** Android's own night mode, read from the configuration: QStyleHints still reports a pinned scheme. */
Qt::ColorScheme androidSystemColorScheme()
{
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  if( !context.isValid() )
    return Qt::ColorScheme::Unknown;
  const QJniObject resources = context.callObjectMethod( "getResources", "()Landroid/content/res/Resources;" );
  if( !resources.isValid() )
    return Qt::ColorScheme::Unknown;
  const QJniObject configuration = resources.callObjectMethod( "getConfiguration", "()Landroid/content/res/Configuration;" );
  if( !configuration.isValid() )
    return Qt::ColorScheme::Unknown;
  const jint ui_mode = configuration.getField<jint>( "uiMode" );
  return ( ui_mode & c_uiModeNightMask ) == c_uiModeNightYes ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light;
}
#endif

}

StyleHintsColorScheme::StyleHintsColorScheme( QObject* parent )
 : SystemColorSchemeInterface( parent )
{
  setObjectName( QStringLiteral( "StyleHintsColorScheme" ) );
  if( qGuiApp )
    connect( qGuiApp->styleHints(), &QStyleHints::colorSchemeChanged, this, &SystemColorSchemeInterface::colorSchemeChanged );
}

Qt::ColorScheme StyleHintsColorScheme::colorScheme() const
{
  return qGuiApp ? qGuiApp->styleHints()->colorScheme() : Qt::ColorScheme::Unknown;
}

void StyleHintsColorScheme::requestColorScheme( Qt::ColorScheme scheme )
{
  if( !qGuiApp )
    return;
#if defined( Q_OS_ANDROID )
  // **Deliberately the system's own scheme pinned for a moment before
  // Unknown**: on Android, setColorScheme( Unknown ) lifts the pin but
  // leaves the system bars' light/dark hints as the last pinned scheme set
  // them, so going from Dark back to System on a light phone kept white
  // status bar icons on a light bar. Pinning the scheme the phone has now
  // sets the bars right; Unknown then lifts the pin and leaves them so.
  if( scheme == Qt::ColorScheme::Unknown )
  {
    const Qt::ColorScheme system_scheme = androidSystemColorScheme();
    if( system_scheme != Qt::ColorScheme::Unknown )
      qGuiApp->styleHints()->setColorScheme( system_scheme );
  }
#endif
  qGuiApp->styleHints()->setColorScheme( scheme );
}
