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

#include "PlatformQuickStyle.h"
#include "Log.h"

#include <QQuickStyle>

namespace
{
/** Qt's own variable for the Quick Controls style. */
constexpr auto c_styleVariable = "QT_QUICK_CONTROLS_STYLE";
}

QString platformQuickStyleName()
{
  // Material reads as native on Android; iOS style on iOS; FluentWinUI3 (which
  // falls back gracefully before Windows 11) renders native-looking controls on
  // Windows. Linux has no such style to pick from (GTK, Plasma and the others
  // are toolkits Qt never mimics), so Fusion stays the desktop-neutral choice
  // there. This is orthogonal to the mobile-first responsive layout, a
  // width-driven concern handled in QML.
  // **Deliberately Fusion on macOS too**: Qt documents the macOS style as not
  // suitable for customizing, and our components customize controls; it lacks
  // ToolButton, so every toolbar icon got Basic's opaque panel (black squares
  // in dark mode).
#if defined( Q_OS_ANDROID )
  return QStringLiteral( "Material" );
#elif defined( Q_OS_IOS )
  return QStringLiteral( "iOS" );
#elif defined( Q_OS_WIN )
  return QStringLiteral( "FluentWinUI3" );
#else
  return QStringLiteral( "Fusion" );
#endif
}

std::optional<QString> quickStyleToApply()
{
  if( !qEnvironmentVariable( c_styleVariable ).trimmed().isEmpty() )
    return std::nullopt;
  return platformQuickStyleName();
}

void applyPlatformQuickStyle()
{
  if( const std::optional<QString> style = quickStyleToApply() )
  {
    QQuickStyle::setStyle( *style );
    qCInfo( lcUi ) << "PlatformQuickStyle: the Quick Controls style is" << qPrintable( *style ) << "-- the platform's";
    return;
  }
  qCInfo( lcUi ) << "PlatformQuickStyle: the Quick Controls style is" << qPrintable( QQuickStyle::name() ) << "-- from" << c_styleVariable << "in place of the platform's"
                 << qPrintable( platformQuickStyleName() );
}
