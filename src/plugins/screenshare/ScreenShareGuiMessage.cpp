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

#include "ScreenShareGuiMessage.h"
#include "ScreenShareCaptureHandle.h"

#include <QVariantMap>

#include <algorithm>

namespace
{

const QString c_kindKey = QStringLiteral( "kind" );
const QString c_framesPerSecondKey = QStringLiteral( "framesPerSecond" );
const QString c_ready = QStringLiteral( "ready" );
const QString c_startCapture = QStringLiteral( "startCapture" );
const QString c_stopCapture = QStringLiteral( "stopCapture" );
const QString c_picture = QStringLiteral( "picture" );
const QString c_shown = QStringLiteral( "shown" );
const QString c_pictureKey = QStringLiteral( "picture" );
const QString c_cursorKey = QStringLiteral( "cursor" );

} // namespace

namespace ScreenShareGuiMessage
{

QVariant ready()
{
  return QVariantMap{ { c_kindKey, c_ready } };
}

QVariant startCapture( int frames_per_second )
{
  return QVariantMap{ { c_kindKey, c_startCapture }, { c_framesPerSecondKey, frames_per_second } };
}

QVariant stopCapture()
{
  return QVariantMap{ { c_kindKey, c_stopCapture } };
}

QVariant picture( const QImage& picture, const QPoint& cursor )
{
  return QVariantMap{ { c_kindKey, c_picture }, { c_pictureKey, picture }, { c_cursorKey, cursor } };
}

QVariant shown()
{
  return QVariantMap{ { c_kindKey, c_shown } };
}

Kind kindOf( const QVariant& message )
{
  if( message.metaType() == QMetaType::fromType<ScreenShareCaptureHandle>() )
    return Kind::Capture;
  if( message.metaType() != QMetaType::fromType<QVariantMap>() )
    return Kind::Unknown;
  const QString kind = message.toMap().value( c_kindKey ).toString();
  if( kind == c_ready )
    return Kind::Ready;
  if( kind == c_startCapture )
    return Kind::StartCapture;
  if( kind == c_stopCapture )
    return Kind::StopCapture;
  if( kind == c_picture )
    return Kind::Picture;
  if( kind == c_shown )
    return Kind::Shown;
  return Kind::Unknown;
}

int framesPerSecond( const QVariant& message )
{
  return std::max( 1, message.toMap().value( c_framesPerSecondKey ).toInt() );
}

QImage pictureOf( const QVariant& message )
{
  if( kindOf( message ) != Kind::Picture )
    return QImage();
  return message.toMap().value( c_pictureKey ).value<QImage>();
}

QPoint cursorOf( const QVariant& message )
{
  if( kindOf( message ) != Kind::Picture )
    return QPoint( -1, -1 );
  return message.toMap().value( c_cursorKey, QPoint( -1, -1 ) ).toPoint();
}

} // namespace ScreenShareGuiMessage
