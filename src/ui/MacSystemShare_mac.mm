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

#include "MacSystemShare.h"
#include "ShareSheetAnchor.h"

#import <AppKit/AppKit.h>

#include <QWindow>

void MacSystemShare::share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
                            std::function<void( const QString& error )> done )
{
  Q_UNUSED( mime_type ) // the system reads the type from the file
  NSView* view = window ? ( __bridge NSView* )reinterpret_cast<void*>( window->winId() ) : nil;
  if( !view || !view.window )
  {
    if( done )
      done( QStringLiteral( "no window to show the picker in" ) );
    return;
  }

  NSURL* url = [NSURL fileURLWithPath:file_path.toNSString()];
  NSSharingServicePicker* picker = [[NSSharingServicePicker alloc] initWithItems:@[ url ]];
  const QRectF anchor = ShareSheetAnchor::inView( anchor_rect, QSizeF( view.bounds.size.width, view.bounds.size.height ), !view.isFlipped );
  [picker showRelativeToRect:anchor.toCGRect() ofView:view preferredEdge:NSRectEdgeMinY];
  if( done )
    done( QString() );
}
