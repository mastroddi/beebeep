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

/** A text of the templates, which takes what it does not say from the controls over it and the style. */
[[nodiscard]] bool inheritsItsFont( const QQuickItem* item )
{
  return item->inherits( "QQuickLabel" ) || item->inherits( "QQuickTextField" ) || item->inherits( "QQuickTextArea" );
}

/** A text of Qt Quick alone: it reads the application's font once, as it is made. */
[[nodiscard]] bool isBareText( const QQuickItem* item )
{
  return item->inherits( "QQuickText" ) || item->inherits( "QQuickTextEdit" ) || item->inherits( "QQuickTextInput" );
}

/** Makes one text read again the size it does not say itself. */
void resolveTextFont( QQuickItem* item, qreal previous_points )
{
  QFont font = item->property( "font" ).value<QFont>();
  if( ( font.resolveMask() & QFont::SizeResolved ) != 0 )
    return; // a size of its own: a binding's, which follows by itself
  if( inheritsItsFont( item ) )
  {
    // The only door Qt leaves open: a font asked for that differs makes the item resolve it, and then what it had asked.
    QFont other = font;
    other.setPointSizeF( previous_points + 1 );
    item->setProperty( "font", other );
    item->setProperty( "font", font );
  }
  else if( qFuzzyCompare( font.pointSizeF(), previous_points ) ) // another size came to it from some other item's font
  {
    const uint own = font.resolveMask();
    font.setPointSizeF( QGuiApplication::font().pointSizeF() );
    font.setResolveMask( own );
    item->setProperty( "font", font );
  }
}

void resolveFontsUnder( QQuickItem* item, qreal previous_points )
{
  // A control passes the font it resolves down to the templates' items under it, the sizes they say aside.
  if( auto* control = qobject_cast<QQuickControl*>( item ) )
    QQuickControlPrivate::get( control )->resolveFont();
  else if( isBareText( item ) )
    resolveTextFont( item, previous_points );

  const QList<QQuickItem*> items = item->childItems();
  for( QQuickItem* child : items )
    resolveFontsUnder( child, previous_points );
  // A closed popup is in no window: it hangs from the item that declares it.
  const QObjectList& objects = item->children();
  for( const QObject* child : objects )
  {
    if( !child->inherits( "QQuickPopup" ) )
      continue;
    if( auto* content = child->property( "contentItem" ).value<QQuickItem*>(); content != nullptr && content->window() == nullptr )
      resolveFontsUnder( content, previous_points );
  }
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

  qCDebug( lcUi ) << "QuickStyleFont: the controls of" << style << "take the application's font," << qPrintable( application_font.family() )
                  << application_font.pointSizeF() << "points";
}

void followApplicationFontInOpenWindows( qreal previous_points )
{
  const QList<QWindow*> windows = QGuiApplication::allWindows();
  for( QWindow* window : windows )
    if( auto* quick_window = qobject_cast<QQuickWindow*>( window ) )
      resolveFontsUnder( quick_window->contentItem(), previous_points );
}
