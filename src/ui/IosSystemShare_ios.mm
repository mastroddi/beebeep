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

#include "IosSystemShare.h"
#include "ShareSheetAnchor.h"

#import <UIKit/UIKit.h>

#include <QWindow>

void IosSystemShare::share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
                            std::function<void( const QString& error )> done )
{
  Q_UNUSED( mime_type ) // the system reads the type from the file
  UIView* view = window ? ( __bridge UIView* )reinterpret_cast<void*>( window->winId() ) : nil;
  UIViewController* top = view.window.rootViewController;
  while( top.presentedViewController )
    top = top.presentedViewController;
  if( !top )
  {
    if( done )
      done( view ? QStringLiteral( "no view controller to present from" ) : QStringLiteral( "no window to present from" ) );
    return;
  }

  NSURL* url = [NSURL fileURLWithPath:file_path.toNSString()];
  UIActivityViewController* sheet = [[UIActivityViewController alloc] initWithActivityItems:@[ url ] applicationActivities:nil];
  if( UIPopoverPresentationController* popover = sheet.popoverPresentationController )
  {
    const QRectF source = ShareSheetAnchor::inView( anchor_rect, QSizeF( view.bounds.size.width, view.bounds.size.height ), false );
    popover.sourceView = view;
    popover.sourceRect = source.toCGRect();
    if( source.isEmpty() )
      popover.permittedArrowDirections = 0;
  }
  [top presentViewController:sheet animated:YES completion:^{
    if( done )
      done( QString() );
  }];
}
