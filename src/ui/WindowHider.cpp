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

#include "WindowHider.h"
#include "CloseActionSetting.h"
#include "Log.h"
#include "WindowShower.h"

#include <QGuiApplication>
#include <QWindow>

WindowHider::WindowHider( std::function<bool()> tray_available, QObject* parent )
 : QObject( parent ),
   m_trayAvailable( std::move( tray_available ) )
{
  setObjectName( QStringLiteral( "WindowHider" ) );
}

bool WindowHider::isTrayAvailable() const
{
  return m_trayAvailable();
}

void WindowHider::hide( QWindow* window ) const
{
  if( window == nullptr )
    return;
  const bool tray_available = isTrayAvailable();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "hides the window" << ( tray_available ? "to the tray" : "minimized: this desktop has no tray" );
  if( tray_available )
    window->hide();
  else
    showMinimizedAsItWas( window );
}

void WindowHider::showAsItWas( QWindow* window ) const
{
  WindowShower::showAsItWas( window );
}

void WindowHider::showMinimizedAsItWas( QWindow* window ) const
{
  if( window == nullptr )
    return;
  window->setWindowStates( window->windowStates() | Qt::WindowMinimized );
  window->setVisible( true );
}

void WindowHider::setFirstStartPending( std::function<bool()> first_start_pending )
{
  m_firstStartPending = std::move( first_start_pending );
}

QString WindowHider::actionFor( QWindow* window, const QString& action ) const
{
  if( m_firstStartPending && m_firstStartPending() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "the first start is not finished: the window's close ends BeeBEEP";
    return CloseActionSetting::nameOf( CloseAction::Quit );
  }
  const CloseAction chosen = CloseActionSetting::fromName( action ).value_or( CloseActionSetting::defaultAction() );
  if( chosen == CloseAction::Minimize && window != nullptr && window->windowStates().testFlag( Qt::WindowMinimized ) )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "the window is already minimized: its close goes to the tray";
    return CloseActionSetting::nameOf( CloseAction::HideInTray );
  }
  return CloseActionSetting::nameOf( chosen );
}

bool WindowHider::closeWindow( QWindow* window, const QString& action )
{
  const CloseAction chosen = CloseActionSetting::fromName( action ).value_or( CloseActionSetting::defaultAction() );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the window's close button:" << CloseActionSetting::nameOf( chosen );
  switch( chosen )
  {
  case CloseAction::Quit:
    emit quitRequested();
    return false;
  case CloseAction::Minimize:
    showMinimizedAsItWas( window );
    return true;
  default:
    hide( window );
    return true;
  }
}

void WindowHider::endOnlyWhenAsked()
{
  QGuiApplication::setQuitOnLastWindowClosed( false );
  // Queued: the window finishes closing first.
  connect( this, &WindowHider::quitRequested, QCoreApplication::instance(), &QCoreApplication::quit, Qt::QueuedConnection );
}
