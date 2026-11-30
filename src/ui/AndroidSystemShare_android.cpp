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


#include "AndroidSystemShare.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

namespace
{
  constexpr const char* c_shareClass = "net/beebeep/beebeep/BeeShare";
}

void AndroidSystemShare::share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
                                std::function<void( const QString& error )> done )
{
  Q_UNUSED( window )
  Q_UNUSED( anchor_rect )
  const QJniObject error = QJniObject::callStaticObjectMethod( c_shareClass, "share", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;",
                                                              QNativeInterface::QAndroidApplication::context().object<jobject>(),
                                                              QJniObject::fromString( file_path ).object<jstring>(),
                                                              QJniObject::fromString( mime_type ).object<jstring>() );
  QJniEnvironment env;
  if( env.checkAndClearExceptions() )
  {
    if( done )
      done( QStringLiteral( "BeeShare.share() threw" ) );
    return;
  }
  if( done )
    done( error.isValid() ? error.toString() : QStringLiteral( "BeeShare.share() returned nothing" ) );
}
