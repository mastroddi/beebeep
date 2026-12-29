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
#include "WindowDrawing.h"
#include "Log.h"

#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QtGlobal>

#include <rhi/qrhi.h>

void WindowDrawing::paceRedrawsByTimer()
{
#if defined( Q_OS_WIN )
  constexpr auto c_noVBlankThread = "QT_D3D_NO_VBLANK_THREAD";
  if( !qEnvironmentVariableIsSet( c_noVBlankThread ) )
    qputenv( c_noVBlankThread, "1" );
#endif
}

void WindowDrawing::logGraphicsOf( QQuickWindow& window )
{
  // Direct: the device is read on the thread that draws with it.
  QObject::connect( &window, &QQuickWindow::sceneGraphInitialized, &window, [ &window ]()
  {
    const auto* rhi = static_cast<QRhi*>( window.rendererInterface()->getResource( &window, QSGRendererInterface::RhiResource ) );
    if( rhi )
      qCDebug( lcUi ) << "WindowDrawing: drawn with" << rhi->backendName() << "on" << rhi->driverInfo().deviceName.constData();
    else
      qCDebug( lcUi ) << "WindowDrawing: drawn without a graphics device, by software";
  }, Qt::DirectConnection );
}
