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


#include "SystemShare.h"
#include "Log.h"
#include "LogText.h"
#include "SystemShareInterface.h"

#include <QFileInfo>
#include <QMimeDatabase>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>

SystemShare::SystemShare( SystemShareInterface* backend, QObject* parent )
 : QObject( parent ),
   mp_backend( backend )
{
  setObjectName( QStringLiteral( "SystemShare" ) );
}

bool SystemShare::isAvailable() const
{
  return mp_backend && mp_backend->isAvailable();
}

void SystemShare::share( const QString& path, const QString& mime_type, QQuickItem* anchor )
{
  if( !isAvailable() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no share sheet on this system";
    return;
  }
  const QFileInfo file( path );
  if( !file.isFile() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "not shared, no longer there:" << qPrintable( LogText::path( path ) );
    emit failed( tr( "The file is no longer available." ) );
    return;
  }
  const QString type = mime_type.isEmpty() ? QMimeDatabase().mimeTypeForFile( file ).name() : mime_type;
  QWindow* window = anchor ? anchor->window() : nullptr;
  const QRectF anchor_rect = window ? anchor->mapRectToScene( anchor->boundingRect() ) : QRectF();
  QPointer<SystemShare> guard( this );
  mp_backend->share( file.absoluteFilePath(), type, window, anchor_rect, [ guard, path ]( const QString& error )
  {
    if( !guard )
      return;
    if( error.isEmpty() )
    {
      qCDebug( lcUi ) << qPrintable( guard->objectName() ) << "sheet opened on" << qPrintable( LogText::path( path ) );
      return;
    }
    qCWarning( lcUi ) << qPrintable( guard->objectName() ) << "sheet not opened on" << qPrintable( LogText::path( path ) ) << "--" << error;
    emit guard->failed( tr( "The file could not be shared." ) );
  } );
}
