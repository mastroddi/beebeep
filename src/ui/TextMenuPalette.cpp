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

#include "TextMenuPalette.h"
#include "Log.h"

#include <QGuiApplication>
#include <QQuickItem>
#include <QSet>
#include <QVariant>
#include <QWindow>

namespace
{

constexpr char c_paletteProperty[] = "palette";
constexpr char c_windowRole[] = "window";
constexpr char c_editorProperty[] = "editor"; ///< What every style's text menu has, and no menu of ours.

/** Every object below root once: its children, and the items only shown below it, as a page pushed on a stack may be. */
QSet<const QObject*> everythingBelow( const QObject* root )
{
  QSet<const QObject*> found;
  QList<const QObject*> to_visit{ root };
  while( !to_visit.isEmpty() )
  {
    const QObject* object = to_visit.takeLast();
    if( found.contains( object ) )
      continue;
    found.insert( object );
    for( const QObject* child : object->children() )
      to_visit.append( child );
    if( const QQuickItem* item = qobject_cast<const QQuickItem*>( object ) )
    {
      const QList<QQuickItem*> shown = item->childItems();
      for( const QQuickItem* child : shown )
        to_visit.append( child );
    }
  }
  return found;
}

} // anonymous namespace

TextMenuPalette::TextMenuPalette( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "TextMenuPalette" ) );
}

void TextMenuPalette::scheduleRefresh()
{
  // The theme's new colours reach the windows' palettes by bindings, in the same turn as the signal: after them.
  QMetaObject::invokeMethod( this, [ this ]() { (void)refresh(); }, Qt::QueuedConnection );
}

int TextMenuPalette::refresh() const
{
  int refreshed = 0;
  const QWindowList windows = QGuiApplication::allWindows();
  for( const QWindow* window : windows )
  {
    const QObject* window_palette = window->property( c_paletteProperty ).value<QObject*>();
    if( window_palette == nullptr )
      continue; // not a window of QML
    const QSet<const QObject*> objects = everythingBelow( window );
    for( const QObject* menu : objects )
    {
      if( !menu->inherits( "QQuickMenu" ) || !menu->property( c_editorProperty ).isValid() )
        continue;
      if( QObject* menu_palette = menu->property( c_paletteProperty ).value<QObject*>(); menu_palette != nullptr )
      {
        (void)menu_palette->setProperty( c_windowRole, window_palette->property( c_windowRole ) );
        ++refreshed;
      }
    }
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "gave the theme's colours to" << refreshed << "text menu(s)";
  return refreshed;
}
