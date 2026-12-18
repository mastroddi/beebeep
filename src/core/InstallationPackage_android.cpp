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

#include "InstallationPackage.h"

#include <QCoreApplication>
#include <QJniObject>

namespace InstallationPackage
{

QString detect()
{
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  if( !context.isValid() )
    return QStringLiteral( "other" );
  const QJniObject manager = context.callObjectMethod( "getPackageManager", "()Landroid/content/pm/PackageManager;" );
  const QJniObject name = context.callObjectMethod( "getPackageName", "()Ljava/lang/String;" );
  if( !manager.isValid() || !name.isValid() )
    return QStringLiteral( "other" );
  // **Deliberately getInstallerPackageName()**: deprecated since API 30, still answered on every version BeeBEEP runs on,
  // where getInstallSourceInfo() would need two paths. Null for adb.
  const QJniObject installer = manager.callObjectMethod( "getInstallerPackageName", "(Ljava/lang/String;)Ljava/lang/String;", name.object<jstring>() );
  return fromAndroidInstaller( installer.isValid() ? installer.toString() : QString() );
}

} // namespace InstallationPackage
