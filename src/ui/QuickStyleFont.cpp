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

#include "QuickStyleFont.h"
#include "Log.h"

#include <QFont>
#include <algorithm>
#include <array>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QUrl>
#include <QWindow>

#include <QtQuickTemplates2/private/qquickcontrol_p.h>
#include <QtQuickTemplates2/private/qquickcontrol_p_p.h>
#include <QtQuickTemplates2/private/qquicktheme_p.h>

namespace
{
/** The styles that fix a font of their own for their controls: Windows' and Android's. */
constexpr std::array<const char*, 2> c_stylesWithTheirOwnFont{ "FluentWinUI3", "Material" };
/** The smallest import that makes Qt load the style and fill its theme. */
constexpr auto c_controlsImport = "import QtQuick.Controls\nQtObject {}";

bool makeStyleTheme( QQmlEngine& engine )
{
  if( QQuickTheme::instance() != nullptr )
    return true;
  QQmlComponent controls_import( &engine );
  controls_import.setData( c_controlsImport, QUrl() );
  return QQuickTheme::instance() != nullptr;
}

void resolveControlFonts( QQuickItem* item )
{
  // A control passes the font it resolves down to every item under it.
  if( auto* control = qobject_cast<QQuickControl*>( item ) )
  {
    QQuickControlPrivate::get( control )->resolveFont();
    return;
  }
  const QList<QQuickItem*> children = item->childItems();
  for( QQuickItem* child : children )
    resolveControlFonts( child );
}
}

void followApplicationFontInQuickStyle( QQmlEngine& engine )
{
  const QString style = QQuickStyle::name();
  if( std::none_of( c_stylesWithTheirOwnFont.begin(), c_stylesWithTheirOwnFont.end(), [ &style ]( const char* name ) { return style == QLatin1String( name ); } ) )
    return;
  if( !makeStyleTheme( engine ) )
  {
    qCWarning( lcUi ) << "QuickStyleFont: the style" << style << "made no theme: its controls keep its own font";
    return;
  }

  const QFont application_font = QGuiApplication::font();
  if( QQuickTheme::font( QQuickTheme::System ) == application_font )
    return;
  // Every scope, not only the three the style fills today: one font for
  // every control. Tumbler is the last scope.
  QQuickTheme* theme = QQuickTheme::instance();
  for( int scope = QQuickTheme::System; scope <= QQuickTheme::Tumbler; ++scope )
    theme->setFont( static_cast<QQuickTheme::Scope>( scope ), application_font );

  const QList<QWindow*> windows = QGuiApplication::allWindows();
  for( QWindow* window : windows )
    if( auto* quick_window = qobject_cast<QQuickWindow*>( window ) )
      resolveControlFonts( quick_window->contentItem() );
  qCDebug( lcUi ) << "QuickStyleFont: the controls of" << style << "take the application's font," << qPrintable( application_font.family() )
                  << application_font.pointSizeF() << "points";
}
