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



#include "FormFactor.h"
#include "CommandLineOptions.h"
#include "Log.h"

#include <QGuiApplication>
#include <QScreen>
#include <QWindow>

namespace
{

// A screen whose shorter side is under this, in device-independent pixels,
// is a phone's (Android's own "smallest width" line between a phone and a
// tablet): every phone BeeBEEP runs on is 320-450, every tablet 600 or more.
constexpr qreal c_phoneShorterSideLimit = 600.0;
// The narrowest phone's width, in device-independent pixels: the least
// each of the two columns gets, the list and the conversation.
constexpr int c_narrowestColumnWidth = 320;
// The window width from which a tablet or a computer shows two columns:
// Shell.qml's rail (72) and the divider (1), then two columns of the
// narrowest phone's width. Narrower, the conversation was a sliver beside
// a 380-wide list (147 pixels at 600); the iPad mini upright (744) stays
// two columns, its list a little narrower.
constexpr int c_wideBreakpoint = 72 + 1 + 2 * c_narrowestColumnWidth;

} // anonymous namespace

FormFactor::FormFactor( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "FormFactor" ) );
  evaluate(); // right from the first frame: the primary screen until a window is watched
}

FormFactor::Kind FormFactor::detect( bool mobile_platform, const QSizeF& screen_size ) noexcept
{
  if( !mobile_platform )
    return Kind::Desktop;
  return qMin( screen_size.width(), screen_size.height() ) < c_phoneShorterSideLimit ? Kind::Phone : Kind::Tablet;
}

std::optional<FormFactor::Kind> FormFactor::kindFromWord( const QString& word )
{
  // The bootstrap's own list (CommandLineOptions::formFactorWords()), in Kind's order: a word one knows the other knows.
  const qsizetype index = CommandLineOptions::formFactorWords().indexOf( word );
  if( index < 0 )
    return std::nullopt;
  return static_cast<Kind>( index );
}

void FormFactor::setForcedKind( Kind kind )
{
  const bool was_touch = isTouch();
  m_forcedKind = kind;
  evaluate();
  if( was_touch != isTouch() )
    emit isTouchChanged();
}

void FormFactor::watchWindow( QWindow* p_window )
{
  if( mp_window )
    disconnect( mp_window, nullptr, this, nullptr );
  mp_window = p_window;
  if( mp_window )
    connect( mp_window, &QWindow::screenChanged, this, &FormFactor::watchScreen );
  watchScreen();
}

int FormFactor::wideBreakpoint() noexcept
{
  return c_wideBreakpoint;
}

int FormFactor::narrowestColumnWidth() noexcept
{
  return c_narrowestColumnWidth;
}

void FormFactor::watchScreen()
{
  disconnect( m_screenConnection );
  QScreen* p_screen = mp_window ? mp_window->screen() : QGuiApplication::primaryScreen();
  if( p_screen )
    m_screenConnection = connect( p_screen, &QScreen::geometryChanged, this, &FormFactor::evaluate );
  evaluate();
}

void FormFactor::evaluate()
{
  Kind kind = Kind::Desktop;
  if( m_forcedKind )
  {
    kind = *m_forcedKind;
  }
  else
  {
    const QScreen* p_screen = mp_window ? mp_window->screen() : QGuiApplication::primaryScreen();
    kind = detect( isMobilePlatform(), p_screen ? QSizeF( p_screen->size() ) : QSizeF() );
  }
  if( kind == m_kind )
    return;
  const bool was_phone = isPhone();
  m_kind = kind;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the device is now a" << ( kind == Kind::Phone ? "phone" : kind == Kind::Tablet ? "tablet" : "computer" )
                  << ( m_forcedKind ? "(forced by --form-factor)" : "" );
  if( was_phone != isPhone() )
    emit isPhoneChanged();
}
