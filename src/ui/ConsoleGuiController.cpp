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

#include "ConsoleGuiController.h"
#include "Log.h"
#include "ThemeController.h"

#include <QJsonObject>
#include <QVariant>

namespace
{
/** The console's words for ThemeController's modes, in the case a command is written. */
const QStringList c_themeModes{ QStringLiteral( "light" ), QStringLiteral( "dark" ), QStringLiteral( "system" ) };
/** The one screen outside the Shell's table: FirstRunScreen.qml, up until the profile is confirmed. */
const QString c_firstStartScreen = QStringLiteral( "first-start" );
/** FirstRunScreen.qml's states a tap reaches, the only properties "first-start" sets: folded, on step 1 unless another (0, the first look) is named. */
const QString c_advancedOptionsExpanded = QStringLiteral( "advancedOptionsExpanded" );
const QString c_step = QStringLiteral( "step" );
/** The restore screen, outside the Shell too: BackupRestoreScreen.qml, up while a backup waits for its password. */
const QString c_restoreScreen = QStringLiteral( "restore" );
/** Its two properties: the password in its field, then a press of Restore -- in this order. */
const QString c_typedPassword = QStringLiteral( "typedPassword" );
const QString c_restoreAsked = QStringLiteral( "restoreAsked" );
}

ConsoleGuiController::ConsoleGuiController( ThemeController& theme_controller, bool menu_bar_hidden, QObject* parent )
 : QObject( parent ),
   m_themeController( theme_controller ),
   m_menuBarHidden( menu_bar_hidden )
{
  setObjectName( QStringLiteral( "ConsoleGuiController" ) );
}

bool ConsoleGuiController::isMenuBarHidden() const noexcept
{
  return m_menuBarHidden;
}

bool ConsoleGuiController::isConsoleBannerHidden() const noexcept
{
  return m_consoleBannerHidden;
}

QObject* ConsoleGuiController::shell() const noexcept
{
  return mp_shell.data();
}

void ConsoleGuiController::setShell( QObject* shell )
{
  if( mp_shell == shell )
    return;
  mp_shell = shell;
  emit shellChanged();
}

QObject* ConsoleGuiController::firstStartScreen() const noexcept
{
  return mp_firstStartScreen.data();
}

void ConsoleGuiController::setFirstStartScreen( QObject* screen )
{
  if( mp_firstStartScreen == screen )
    return;
  mp_firstStartScreen = screen;
  emit firstStartScreenChanged();
}

QObject* ConsoleGuiController::restoreScreen() const noexcept
{
  return mp_restoreScreen.data();
}

void ConsoleGuiController::setRestoreScreen( QObject* screen )
{
  if( mp_restoreScreen == screen )
    return;
  mp_restoreScreen = screen;
  emit restoreScreenChanged();
}

void ConsoleGuiController::setMenuBarVisible( bool visible )
{
  if( m_menuBarHidden == !visible )
    return;
  m_menuBarHidden = !visible;
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( visible ? "shows" : "hides" ) << "the menu bar, as the console asked";
  emit menuBarHiddenChanged();
}

void ConsoleGuiController::setConsoleBannerVisible( bool visible )
{
  if( m_consoleBannerHidden == !visible )
    return;
  m_consoleBannerHidden = !visible;
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( visible ? "shows" : "hides" ) << "the console's warnings, as a debug connection asked";
  emit consoleBannerHiddenChanged();
}

QStringList ConsoleGuiController::themeModes() const
{
  return c_themeModes;
}

bool ConsoleGuiController::setThemeMode( const QString& mode )
{
  if( !c_themeModes.contains( mode ) )
    return false;
  // ThemeController's names are capitalized ("Light"): the setting's own words.
  m_themeController.setThemeModeName( mode.left( 1 ).toUpper() + mode.mid( 1 ) );
  return true;
}

QStringList ConsoleGuiController::screens() const
{
  QStringList names = mp_shell ? mp_shell->property( "screenNames" ).toStringList() : QStringList();
  names.append( c_firstStartScreen );
  names.append( c_restoreScreen );
  return names;
}

QStringList ConsoleGuiController::debugBuildScreens() const
{
  QStringList names = mp_shell ? mp_shell->property( "debugBuildScreenNames" ).toStringList() : QStringList();
  names.append( c_restoreScreen );
  return names;
}

bool ConsoleGuiController::showScreen( const QString& screen, const QJsonObject& arguments )
{
  if( screen == c_firstStartScreen )
    return showFirstStartScreen( arguments );
  if( screen == c_restoreScreen )
    return showRestoreScreen( arguments );
  if( !mp_shell )
    return false;
  QVariant opened;
  if( !QMetaObject::invokeMethod( mp_shell, "showScreen", Q_RETURN_ARG( QVariant, opened ), Q_ARG( QVariant, screen ), Q_ARG( QVariant, arguments.toVariantMap() ) ) )
    return false;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "shows" << screen << "as the console asked:" << opened.toBool();
  return opened.toBool();
}

bool ConsoleGuiController::showFirstStartScreen( const QJsonObject& arguments )
{
  if( !mp_firstStartScreen )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "cannot show" << c_firstStartScreen << "as the console asked: the window is not on the first-run screen";
    return false;
  }
  // Checked whole before anything is set: a refusal leaves the screen as it was.
  bool expanded = false;
  int step = 1;
  const int step_count = mp_firstStartScreen->property( "stepCount" ).toInt();
  const QJsonObject properties = arguments.value( QStringLiteral( "properties" ) ).toObject();
  for( auto it = properties.constBegin(); it != properties.constEnd(); ++it )
  {
    const bool known = ( it.key() == c_advancedOptionsExpanded && it.value().isBool() )
                       || ( it.key() == c_step && it.value().isDouble() && it.value().toInt() >= 0 && it.value().toInt() <= step_count );
    if( !known )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "cannot show" << c_firstStartScreen << "as the console asked:" << it.key() << "is not a state it takes";
      return false;
    }
    if( it.key() == c_advancedOptionsExpanded )
      expanded = it.value().toBool();
    else
      step = it.value().toInt();
  }
  mp_firstStartScreen->setProperty( qPrintable( c_advancedOptionsExpanded ), expanded );
  mp_firstStartScreen->setProperty( qPrintable( c_step ), step );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "shows" << c_firstStartScreen << "as the console asked: step" << step
                  << "advanced options" << ( expanded ? "expanded" : "folded" );
  return true;
}

bool ConsoleGuiController::showRestoreScreen( const QJsonObject& arguments )
{
  if( !mp_restoreScreen )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "cannot show" << c_restoreScreen << "as the console asked: no backup waits for its password";
    return false;
  }
  // Checked whole before anything is set: a refusal types nothing and presses nothing.
  const QJsonObject properties = arguments.value( QStringLiteral( "properties" ) ).toObject();
  for( auto it = properties.constBegin(); it != properties.constEnd(); ++it )
  {
    const bool known = ( it.key() == c_typedPassword && it.value().isString() ) || ( it.key() == c_restoreAsked && it.value().isBool() );
    if( !known )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "cannot show" << c_restoreScreen << "as the console asked:" << it.key() << "is not a state it takes";
      return false;
    }
  }
  // The password first: Restore reads the field it is typed in.
  if( properties.contains( c_typedPassword ) )
    mp_restoreScreen->setProperty( qPrintable( c_typedPassword ), properties.value( c_typedPassword ).toString() );
  const bool restore_asked = properties.value( c_restoreAsked ).toBool();
  if( restore_asked )
    mp_restoreScreen->setProperty( qPrintable( c_restoreAsked ), true );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "shows" << c_restoreScreen << "as the console asked" << ( restore_asked ? "and presses Restore" : "" );
  return true;
}
