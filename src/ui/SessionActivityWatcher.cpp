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

#include "SessionActivityWatcher.h"
#include "Log.h"
#include "SessionActivityProbe.h"

#include <QEvent>
#include <QGuiApplication>
#include <QQuickWindow>

#include <utility>

SessionActivityWatcher::Windows SessionActivityWatcher::windowsOn( const QString& platform_name )
{
  return platform_name.startsWith( QLatin1String( "wayland" ) ) ? Windows::LeftInPlace : Windows::PutAway;
}

SessionActivityWatcher::SessionActivityWatcher( SessionActivityProbe& probe, Windows windows, QObject* parent )
 : QObject( parent ),
   m_probe( probe ),
   m_windows( windows )
{
  setObjectName( QStringLiteral( "SessionActivityWatcher" ) );
  m_probeSettled = m_probe.isSettled();
  connect( &m_probe, &SessionActivityProbe::activeChanged, this, &SessionActivityWatcher::onProbeActiveChanged );
  connect( &m_probe, &SessionActivityProbe::settled, this, &SessionActivityWatcher::onProbeSettled );
  if( !m_probe.isActive() )
    onProbeActiveChanged();
}

SessionActivityWatcher::~SessionActivityWatcher()
{
  if( !m_sessionActive && m_windows == Windows::PutAway )
    qApp->removeEventFilter( this );
}

bool SessionActivityWatcher::isSessionActive() const noexcept
{
  return m_sessionActive;
}

int SessionActivityWatcher::putAwayCount() const noexcept
{
  int count = 0;
  for( const QPointer<QQuickWindow>& window : m_putAway )
  {
    if( window )
      ++count;
  }
  return count;
}

void SessionActivityWatcher::whenActive( QObject* context, std::function<void()> act )
{
  if( m_sessionActive && m_probeSettled )
  {
    act();
    return;
  }
  m_waitingActs.append( { QPointer<QObject>( context ), std::move( act ) } );
}

bool SessionActivityWatcher::eventFilter( QObject* watched, QEvent* event )
{
  // An unexpose (isExposed() already false) goes through: the render loop must hear it.
  if( !m_sessionActive && event->type() == QEvent::Expose )
  {
    auto* window = qobject_cast<QQuickWindow*>( watched );
    if( window && window->isExposed() )
    {
      putAwayLater( window );
      return true;
    }
  }
  // **A window being put away asks for no frame either**: the platform says it is exposed before its swallowed
  // expose, so an update asked by its show would draw one frame before the hide a turn later. The return's
  // show exposes it again, and that expose asks for the next frame.
  if( !m_sessionActive && event->type() == QEvent::UpdateRequest )
  {
    auto* window = qobject_cast<QQuickWindow*>( watched );
    if( window && m_putAway.contains( window ) )
      return true;
  }
  return QObject::eventFilter( watched, event );
}

void SessionActivityWatcher::onProbeActiveChanged()
{
  const bool active = m_probe.isActive();
  if( active == m_sessionActive )
    return;

  m_sessionActive = active;
  const QString reason = m_probe.reason();
  if( m_windows == Windows::LeftInPlace )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << ( m_sessionActive ? "session active again (" : "session inactive (" ) << qPrintable( reason )
                    << "): windows left in place, the compositor asks for their frames";
  }
  else
  {
    if( m_sessionActive )
      giveBackWindows();
    else
      putAwayWindows();
    qCDebug( lcUi ) << qPrintable( objectName() ) << ( m_sessionActive ? "session active again (" : "session inactive (" ) << qPrintable( reason )
                    << ( m_sessionActive ? "): windows given back" : "): windows put away, nothing drawn until the return" );
  }
  if( m_sessionActive && m_probeSettled )
    runWaitingActs();
  emit sessionActivityChanged( m_sessionActive, reason );
  emit sessionActiveChanged();
}

void SessionActivityWatcher::onProbeSettled()
{
  if( m_probeSettled )
    return;
  m_probeSettled = true;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the session's first answer:" << ( m_sessionActive ? "active" : "inactive -- windows wait for the return" );
  if( m_sessionActive )
    runWaitingActs();
}

void SessionActivityWatcher::runWaitingActs()
{
  const auto waiting_acts = std::exchange( m_waitingActs, {} );
  for( const auto& [ context, act ] : waiting_acts )
  {
    if( context )
      act();
  }
}

void SessionActivityWatcher::putAwayWindows()
{
  qApp->installEventFilter( this );
  for( QWindow* window : QGuiApplication::topLevelWindows() )
  {
    auto* quick_window = qobject_cast<QQuickWindow*>( window );
    if( !quick_window || !quick_window->isVisible() )
      continue; // a widget's window, or one already in the tray
    m_putAway.append( quick_window );
    quick_window->setVisible( false );
  }
}

void SessionActivityWatcher::putAwayLater( QQuickWindow* window )
{
  if( !m_putAway.contains( window ) )
    m_putAway.append( window );
  QMetaObject::invokeMethod( this, [ this, window = QPointer<QQuickWindow>( window ) ]()
  {
    if( window && !m_sessionActive )
      window->setVisible( false );
  }, Qt::QueuedConnection );
}

void SessionActivityWatcher::giveBackWindows()
{
  qApp->removeEventFilter( this );
  const QList<QPointer<QQuickWindow>> put_away = std::exchange( m_putAway, {} );
  for( const QPointer<QQuickWindow>& window : put_away )
  {
    if( !window )
      continue; // gone meanwhile: a ring that ended, a session over
    if( window->isVisible() )
      window->setVisible( false ); // its expose swallowed before its hide could run: shown anew, it is exposed anew
    // setVisible(), not show(): show() may pick the platform's default state, setVisible() keeps the window's own (minimised, maximised).
    window->setVisible( true );
  }
}
