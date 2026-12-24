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


#include "QtScreenshotBackend.h"
#include "QtWindowFrameGrabber.h"
#include "QuietShow.h"
#if defined( Q_OS_WIN )
#include "WindowsWindowGrabber.h"
#endif

#include <QCoreApplication>
#include <QGuiApplication>
#include <QPixmap>
#include <QScreen>

#include <algorithm>
#include <utility>

namespace
{

[[nodiscard]] bool isWayland()
{
  return QGuiApplication::platformName().startsWith( QLatin1String( "wayland" ) );
}

} // namespace

#if defined( Q_OS_WIN ) || defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
QtScreenshotBackend::QtScreenshotBackend() = default;
#else
QtScreenshotBackend::QtScreenshotBackend()
  : mp_frameGrabber( std::make_unique<QtWindowFrameGrabber>() )
{
}
#endif

QtScreenshotBackend::~QtScreenshotBackend() = default;

QStringList QtScreenshotBackend::screenNames() const
{
  QStringList names;
  for( const QScreen* screen : QGuiApplication::screens() )
    names.append( screen->name() );
  return names;
}

int QtScreenshotBackend::currentScreen() const
{
  const QList<QScreen*> screens = QGuiApplication::screens();
  if( const QWindow* used = QGuiApplication::focusWindow(); used && used->isVisible() )
    return std::max( 0, static_cast<int>( screens.indexOf( used->screen() ) ) );
  for( QWindow* window : QGuiApplication::topLevelWindows() )
  {
    if( window->isVisible() && window->type() == Qt::Window )
      return std::max( 0, static_cast<int>( screens.indexOf( window->screen() ) ) );
  }
  return std::max( 0, static_cast<int>( screens.indexOf( QGuiApplication::primaryScreen() ) ) );
}

void QtScreenshotBackend::hideWindows( QWindow* asking_window )
{
  m_hidden.clear();
  mp_askingWindow = asking_window;
  for( QWindow* window : QGuiApplication::topLevelWindows() )
  {
    if( !window->isVisible() || window->type() == Qt::ToolTip || window->type() == Qt::Popup )
      continue;
    m_hidden.append( Hidden{ window, window->windowStates() } );
    window->hide();
  }
}

bool QtScreenshotBackend::windowsHidden() const
{
  for( const Hidden& hidden : m_hidden )
  {
    if( !hidden.window.isNull() && hidden.window->isExposed() )
      return false;
  }
  return true;
}

void QtScreenshotBackend::showWindows()
{
  const QList<Hidden> hidden = std::exchange( m_hidden, {} );
  auto front = std::ranges::find_if( hidden, [ this ]( const Hidden& one ) { return !one.window.isNull() && one.window == mp_askingWindow; } );
  if( front == hidden.cend() ) // gone meanwhile, or nobody said: the first made, the main one
    front = std::ranges::find_if( hidden, []( const Hidden& one ) { return !one.window.isNull() && !one.states.testFlag( Qt::WindowMinimized ); } );
  for( auto it = hidden.cbegin(); it != hidden.cend(); ++it )
  {
    if( it != front )
      QuietShow::show( it->window, it->states );
  }
  mp_askingWindow.clear();
  if( front == hidden.cend() )
    return;
  front->window->setWindowStates( front->states );
  front->window->setVisible( true );
  front->window->raise();
  front->window->requestActivate();
}

void QtScreenshotBackend::grab( int screen_index, std::function<void( const QImage& picture, const QString& error )> done )
{
  if( isWayland() )
  {
    done( QImage(), QStringLiteral( "the screen of a Wayland session is grabbed through the desktop portal, not built yet" ) );
    return;
  }
  QScreen* screen = QGuiApplication::screens().value( screen_index, QGuiApplication::primaryScreen() );
  if( screen == nullptr )
  {
    done( QImage(), QStringLiteral( "no screen" ) );
    return;
  }
  const QImage picture = screen->grabWindow( 0 ).toImage();
  done( picture, picture.isNull() ? QStringLiteral( "the platform gave no picture of %1" ).arg( screen->name() ) : QString() );
}

bool QtScreenshotBackend::canListWindows() const
{
#if defined( Q_OS_WIN )
  return true;
#else
  return mp_frameGrabber != nullptr && !isWayland() && QtWindowFrameGrabber::isAvailable();
#endif
}

QList<ScreenshotWindow> QtScreenshotBackend::windows()
{
#if defined( Q_OS_WIN )
  return WindowsWindowGrabber::windows( static_cast<quint32>( QCoreApplication::applicationPid() ) );
#else
  return canListWindows() ? mp_frameGrabber->windows() : QList<ScreenshotWindow>();
#endif
}

void QtScreenshotBackend::grabWindow( const QString& window_id, std::function<void( const QImage& picture, const QString& error )> done )
{
#if defined( Q_OS_WIN )
  QString error;
  const QImage picture = WindowsWindowGrabber::grab( window_id, &error );
  done( picture, error );
#else
  if( !canListWindows() )
  {
    done( QImage(), QStringLiteral( "no window can be grabbed here" ) );
    return;
  }
  mp_frameGrabber->grab( window_id, std::move( done ) );
#endif
}
