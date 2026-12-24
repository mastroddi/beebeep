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

#include "WindowGeometryController.h"
#include "Log.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QScreen>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace
{

/** @brief The screens' available geometries, the primary first. */
QList<QRect> availableAreas()
{
  QList<QRect> areas;
  const QScreen* primary = QGuiApplication::primaryScreen();
  if( primary )
    areas.append( primary->availableGeometry() );
  const QList<QScreen*> screens = QGuiApplication::screens();
  for( const QScreen* screen : screens )
  {
    if( screen != primary )
      areas.append( screen->availableGeometry() );
  }
  return areas;
}

/** @brief What saveWindowGeometry() writes of a window, the last one always. */
constexpr const char* c_savedKeys[] = { "x", "y", "width", "height", "visibility" };

/** @brief The area of r, 0 for an empty rectangle. */
qint64 areaOf( const QRect& r )
{
  return r.isEmpty() ? 0 : static_cast<qint64>( r.width() ) * r.height();
}

}

WindowGeometryController::WindowGeometryController( QSettings& settings, QObject* parent )
 : WindowGeometryController( settings, MonotonicClock(), parent )
{
  m_monotonicClock.start();
  m_monotonicMsecs = [ this ]() { return m_monotonicClock.elapsed(); };
}

WindowGeometryController::WindowGeometryController( QSettings& settings, MonotonicClock monotonic_msecs, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_monotonicClock(),
   m_monotonicMsecs( std::move( monotonic_msecs ) ),
   mp_watchedWindow(),
   m_watchedGroupName(),
   m_lastChangeMsecs( -1 ),
   m_debounceTimer()
{
  setObjectName( "WindowGeometryController" );

  m_debounceTimer.setSingleShot( true );
  connect( &m_debounceTimer, &QTimer::timeout, this, [ this ]()
  {
    if( saveIfSettled() || m_lastChangeMsecs < 0 )
      return;
    // Moved again while the timer ran: wait out what is left of the quiet time.
    const qint64 still_for = m_monotonicMsecs() - m_lastChangeMsecs;
    m_debounceTimer.start( static_cast<int>( std::max<qint64>( 1, c_saveDebounceMsecs - still_for ) ) );
  } );

  if( QCoreApplication::instance() )
    connect( QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &WindowGeometryController::flush );
}

void WindowGeometryController::setReadOnly( bool read_only ) noexcept
{
  m_readOnly = read_only;
}

// The group_name every caller passes, for the backup's table of what travels: settings-key-group: MainWindow
void WindowGeometryController::saveWindowGeometry( QWindow* p_window, const QString& group_name )
{
  if( !p_window || m_readOnly )
    return;

  const QWindow::Visibility visibility = p_window->visibility();
  if( p_window == mp_watchedWindow )
    forgetPendingChange(); // this save covers it, whatever it writes

  if( visibility == QWindow::Hidden || visibility == QWindow::Minimized )
    return;

  if( visibility == QWindow::Windowed || visibility == QWindow::AutomaticVisibility )
  {
    const QPoint frame_position = p_window->framePosition();
    m_settings.setValue( QStringLiteral( "%1/x" ).arg( group_name ), frame_position.x() );
    m_settings.setValue( QStringLiteral( "%1/y" ).arg( group_name ), frame_position.y() );
    m_settings.setValue( QStringLiteral( "%1/width" ).arg( group_name ), p_window->width() );
    m_settings.setValue( QStringLiteral( "%1/height" ).arg( group_name ), p_window->height() );
  }
  m_settings.setValue( QStringLiteral( "%1/visibility" ).arg( group_name ), static_cast<int>( visibility ) );
  m_settings.sync();
}

bool WindowGeometryController::restoreWindowGeometry( QWindow* p_window, const QString& group_name )
{
  if( !p_window )
    return false;

  const QString key_x = QStringLiteral( "%1/x" ).arg( group_name );
  if( !m_settings.contains( key_x ) )
    return false;

  const QPoint frame_position( m_settings.value( key_x ).toInt(), m_settings.value( QStringLiteral( "%1/y" ).arg( group_name ) ).toInt() );
  const QSize client_size( m_settings.value( QStringLiteral( "%1/width" ).arg( group_name ), p_window->width() ).toInt(),
                           m_settings.value( QStringLiteral( "%1/height" ).arg( group_name ), p_window->height() ).toInt() );

  const QMargins frame_margins = knownFrameMargins( p_window );
  const QRect saved_frame = frameRect( frame_position, client_size, frame_margins );
  const QRect frame = clampedFrame( saved_frame, availableAreas() );
  if( frame != saved_frame )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "moves the saved" << qPrintable( group_name ) << "frame" << saved_frame
                    << "to" << frame << "-- it was not all on a screen that exists now";
  }
  applyFrame( p_window, frame, frame_margins );
  return true;
}

void WindowGeometryController::forgetGroup( const QString& group_name )
{
  if( !m_readOnly )
    m_settings.remove( group_name );
}

bool WindowGeometryController::hasSavedGeometry( const QString& group_name ) const
{
  return m_settings.contains( group_name + QLatin1Char( '/' ) + QLatin1String( c_savedKeys[ std::size( c_savedKeys ) - 1 ] ) );
}

void WindowGeometryController::restoreMaximized( QWindow* p_window, const QString& group_name )
{
  if( p_window && m_settings.value( QStringLiteral( "%1/visibility" ).arg( group_name ) ).toInt() == QWindow::Maximized )
    p_window->setWindowStates( p_window->windowStates() | Qt::WindowMaximized );
}

void WindowGeometryController::centerWindow( QWindow* p_window )
{
  if( !p_window )
    return;

  const QScreen* screen = p_window->screen() ? p_window->screen() : QGuiApplication::primaryScreen();
  if( !screen )
    return;

  const QMargins frame_margins = knownFrameMargins( p_window );
  applyFrame( p_window, centeredFrame( p_window->size().grownBy( frame_margins ), screen->availableGeometry() ), frame_margins );
}

void WindowGeometryController::fitWindowToContent( QWindow* p_window, const QSize& content, const QSize& chrome )
{
  if( !p_window || content.isEmpty() )
    return;

  const QScreen* screen = p_window->screen() ? p_window->screen() : QGuiApplication::primaryScreen();
  if( !screen )
    return;

  const QMargins frame_margins = knownFrameMargins( p_window );
  const QSize client_size = fittedClientSize( content, chrome, frame_margins, screen->availableGeometry() );
  if( client_size.isEmpty() )
    return;
  const QSize frame_size = client_size.expandedTo( p_window->minimumSize() ).grownBy( frame_margins );
  applyFrame( p_window, centeredFrame( frame_size, screen->availableGeometry() ), frame_margins );
}

void WindowGeometryController::resetWindows()
{
  qCInfo( lcUi ) << qPrintable( objectName() ) << "puts every window back to its first place and size";
  forgetSavedPlaces();
  emit windowsReset();
}

void WindowGeometryController::forgetSavedPlaces()
{
  forgetPendingChange();
  if( m_readOnly )
    return;

  const QString last_key = QLatin1Char( '/' ) + QLatin1String( c_savedKeys[ std::size( c_savedKeys ) - 1 ] );
  const QStringList keys = m_settings.allKeys(); // every depth: a chat's window has its group inside another
  for( const QString& saved_key : keys )
  {
    if( !saved_key.endsWith( last_key ) )
      continue;
    const QString group_name = saved_key.chopped( last_key.size() );
    for( const char* key : c_savedKeys )
      m_settings.remove( group_name + QLatin1Char( '/' ) + QLatin1String( key ) );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "forgot the place of" << qPrintable( group_name );
  }
  m_settings.sync();
}

void WindowGeometryController::resetWindow( QWindow* p_window, const QSize& first_size, const QSize& content, const QSize& chrome )
{
  if( !p_window )
    return;

  const Qt::WindowStates large_states = Qt::WindowMaximized | Qt::WindowFullScreen;
  const bool was_large = p_window->windowStates().testAnyFlags( large_states );
  if( was_large )
    p_window->setWindowStates( p_window->windowStates() & ~large_states );

  const auto place = [ this, p_window, first_size, content, chrome ]()
  {
    if( !content.isEmpty() )
    {
      fitWindowToContent( p_window, content, chrome );
      return;
    }
    const QScreen* screen = p_window->screen() ? p_window->screen() : QGuiApplication::primaryScreen();
    if( !screen )
      return;
    const QMargins frame_margins = knownFrameMargins( p_window );
    const QSize frame_size = first_size.expandedTo( p_window->minimumSize() ).grownBy( frame_margins );
    applyFrame( p_window, centeredFrame( frame_size, screen->availableGeometry() ), frame_margins );
  };
  place();
  if( was_large )
    QTimer::singleShot( c_leaveLargeMsecs, p_window, place ); // p_window its context: nothing once it is gone
}

void WindowGeometryController::watchWindow( QWindow* p_window, const QString& group_name )
{
  if( mp_watchedWindow )
    disconnect( mp_watchedWindow, nullptr, this, nullptr );

  mp_watchedWindow = p_window;
  m_watchedGroupName = group_name;
  forgetPendingChange();
  if( !p_window )
    return;

  connect( p_window, &QWindow::xChanged, this, &WindowGeometryController::onWatchedWindowChanged );
  connect( p_window, &QWindow::yChanged, this, &WindowGeometryController::onWatchedWindowChanged );
  connect( p_window, &QWindow::widthChanged, this, &WindowGeometryController::onWatchedWindowChanged );
  connect( p_window, &QWindow::heightChanged, this, &WindowGeometryController::onWatchedWindowChanged );
  connect( p_window, &QWindow::visibilityChanged, this, &WindowGeometryController::onWatchedWindowChanged );
}

bool WindowGeometryController::saveIfSettled()
{
  if( !mp_watchedWindow )
    forgetPendingChange(); // gone before it settled: nothing left to save, and nothing to wait for
  if( m_lastChangeMsecs < 0 )
    return false;

  if( m_monotonicMsecs() - m_lastChangeMsecs < c_saveDebounceMsecs )
    return false;

  return flush();
}

bool WindowGeometryController::flush()
{
  if( !mp_watchedWindow )
    forgetPendingChange();
  if( m_lastChangeMsecs < 0 )
    return false;

  saveWindowGeometry( mp_watchedWindow, m_watchedGroupName );
  return true;
}

QRect WindowGeometryController::clampedFrame( const QRect& frame, const QList<QRect>& available_areas )
{
  if( available_areas.isEmpty() )
    return frame;

  QRect area = available_areas.first();
  qint64 best_overlap = 0;
  for( const QRect& candidate : available_areas )
  {
    const qint64 overlap = areaOf( candidate.intersected( frame ) );
    if( overlap > best_overlap )
    {
      best_overlap = overlap;
      area = candidate;
    }
  }

  const int width = std::min( frame.width(), area.width() );
  const int height = std::min( frame.height(), area.height() );
  const int x = std::clamp( frame.x(), area.x(), area.x() + area.width() - width );
  const int y = std::clamp( frame.y(), area.y(), area.y() + area.height() - height );
  return QRect( x, y, width, height );
}

QRect WindowGeometryController::centeredFrame( const QSize& frame_size, const QRect& available_area )
{
  const int width = std::min( frame_size.width(), available_area.width() );
  const int height = std::min( frame_size.height(), available_area.height() );
  return QRect( available_area.x() + ( available_area.width() - width ) / 2, available_area.y() + ( available_area.height() - height ) / 2, width, height );
}

QSize WindowGeometryController::fittedClientSize( const QSize& content, const QSize& chrome, const QMargins& frame_margins, const QRect& available_area )
{
  if( content.isEmpty() || available_area.isEmpty() )
    return QSize();

  const QSize extra = chrome.expandedTo( QSize( 0, 0 ) ); // a default QSize is -1 x -1
  // The room for the client inside the area, the decoration kept inside it too.
  const QSize room = available_area.size().shrunkBy( frame_margins );
  int max_width = room.width();
  int max_height = room.height();
  // The short side's share, chrome included: a landscape screen limits the height, a portrait one the width.
  if( available_area.width() >= available_area.height() )
    max_height = std::min( max_height, static_cast<int>( available_area.height() * c_contentShortSideShare ) );
  else
    max_width = std::min( max_width, static_cast<int>( available_area.width() * c_contentShortSideShare ) );

  const double scale_width = static_cast<double>( max_width - extra.width() ) / content.width();
  const double scale_height = static_cast<double>( max_height - extra.height() ) / content.height();
  const double scale = std::min( { 1.0, scale_width, scale_height } );
  if( scale <= 0.0 )
    return QSize();
  return QSize( static_cast<int>( std::lround( content.width() * scale ) ) + extra.width(), static_cast<int>( std::lround( content.height() * scale ) ) + extra.height() );
}

QRect WindowGeometryController::frameRect( const QPoint& frame_position, const QSize& client_size, const QMargins& frame_margins )
{
  return QRect( frame_position, client_size.grownBy( frame_margins ) );
}

QMargins WindowGeometryController::knownFrameMargins( QWindow* p_window )
{
  // **Created first, if need be**: a window with no platform window yet has
  // no decoration, so every frame computed from it would be the client's.
  if( !p_window->handle() )
    p_window->create();
  return p_window->frameMargins();
}

void WindowGeometryController::applyFrame( QWindow* p_window, const QRect& frame, const QMargins& frame_margins )
{
  p_window->resize( frame.size().shrunkBy( frame_margins ) );
  p_window->setFramePosition( frame.topLeft() );
}

void WindowGeometryController::forgetPendingChange()
{
  m_lastChangeMsecs = -1;
  m_debounceTimer.stop();
}

void WindowGeometryController::onWatchedWindowChanged()
{
  m_lastChangeMsecs = m_monotonicMsecs();
  if( !m_debounceTimer.isActive() )
    m_debounceTimer.start( c_saveDebounceMsecs );
}
