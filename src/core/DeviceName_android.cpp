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

#include "DeviceName.h"

#include <QCoreApplication>
#include <QJniObject>

namespace DeviceName
{

QString detect()
{
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  if( !context.isValid() )
    return QString();
  const QJniObject resolver = context.callObjectMethod( "getContentResolver", "()Landroid/content/ContentResolver;" );
  const QJniObject key = QJniObject::fromString( QStringLiteral( "device_name" ) ); // Settings.Global.DEVICE_NAME
  const QJniObject name = QJniObject::callStaticObjectMethod( "android/provider/Settings$Global", "getString",
                                                              "(Landroid/content/ContentResolver;Ljava/lang/String;)Ljava/lang/String;",
                                                              resolver.object(), key.object<jstring>() );
  return name.isValid() ? cleaned( name.toString() ) : QString();
}

} // namespace DeviceName
