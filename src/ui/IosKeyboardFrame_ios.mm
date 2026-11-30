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

#include "IosKeyboardFrame.h"

#include "Log.h"

#import <UIKit/UIKit.h>

#include <QGuiApplication>
#include <QWindow>

/** A finger dragged from the page onto the keyboard closes it; the touches still reach the page, which scrolls as ever. */
@interface BeeKeyboardDismissGesture : UIPanGestureRecognizer
@property CGRect keyboardFrame; ///< In the window's coordinates.
@end

@implementation BeeKeyboardDismissGesture

- (instancetype)init
{
  if( self = [super initWithTarget:self action:@selector( moved )] )
  {
    self.cancelsTouchesInView = NO;
    self.delaysTouchesBegan = NO;
    self.delaysTouchesEnded = NO;
    self.keyboardFrame = CGRectZero;
  }
  return self;
}

- (BOOL)canPreventGestureRecognizer:(UIGestureRecognizer*)other
{
  Q_UNUSED( other );
  return NO;
}

- (BOOL)canBePreventedByGestureRecognizer:(UIGestureRecognizer*)other
{
  Q_UNUSED( other );
  return NO;
}

- (void)moved
{
  if( self.state == UIGestureRecognizerStateChanged && CGRectContainsPoint( self.keyboardFrame, [self locationInView:self.view] ) )
    [self.view endEditing:YES];
}

@end

namespace
{

UIWindow* uiWindowOf( QWindow* window )
{
  return window ? ( ( __bridge UIView* )reinterpret_cast<void*>( window->winId() ) ).window : nil;
}

bool removeQtPanGesture( UIWindow* window )
{
  bool found = false;
  for( UIGestureRecognizer* recognizer in [window.gestureRecognizers copy] )
  {
    if( [NSStringFromClass( [recognizer class] ) isEqualToString:@"QIOSKeyboardListener"] )
    {
      [window removeGestureRecognizer:recognizer];
      found = true;
    }
  }
  return found;
}

} // anonymous namespace

IosKeyboardFrame::IosKeyboardFrame( QObject* parent )
  : QObject( parent )
{
  setObjectName( "IosKeyboardFrame" );
  mp_dismissGesture = CFBridgingRetain( [[BeeKeyboardDismissGesture alloc] init] );
  // After Qt's own handler, connected when its input context was built: that one puts the recogniser on the new window.
  connect( qGuiApp, &QGuiApplication::focusWindowChanged, this, &IosKeyboardFrame::adoptWindow );
  id observer = [[NSNotificationCenter defaultCenter] addObserverForName:UIKeyboardWillChangeFrameNotification object:nil queue:nil usingBlock:^( NSNotification* notification )
  {
    const CGRect on_screen = [notification.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
    UIWindow* window = uiWindowOf( QGuiApplication::focusWindow() );
    const CGRect in_window = window ? [window convertRect:on_screen fromCoordinateSpace:window.screen.coordinateSpace] : on_screen;
    ( ( __bridge BeeKeyboardDismissGesture* )mp_dismissGesture ).keyboardFrame = in_window;
    const QRectF frame = QRectF::fromCGRect( in_window );
    if( frame == m_rectangle )
      return;
    m_rectangle = frame;
    emit rectangleChanged();
  }];
  mp_observer = CFBridgingRetain( observer );
}

IosKeyboardFrame::~IosKeyboardFrame()
{
  [[NSNotificationCenter defaultCenter] removeObserver:CFBridgingRelease( mp_observer )];
  BeeKeyboardDismissGesture* gesture = CFBridgingRelease( mp_dismissGesture );
  [gesture.view removeGestureRecognizer:gesture];
}

void IosKeyboardFrame::adoptWindow( QWindow* focus_window )
{
  UIWindow* window = uiWindowOf( focus_window );
  if( !window )
    return;
  if( !removeQtPanGesture( window ) && !m_warnedOfNoPanGesture )
  {
    m_warnedOfNoPanGesture = true;
    qCWarning( lcUi ) << qPrintable( objectName() ) << "Qt's keyboard gesture is not on the window: Qt will pan the window for the keyboard";
  }
  BeeKeyboardDismissGesture* gesture = ( __bridge BeeKeyboardDismissGesture* )mp_dismissGesture;
  if( gesture.view == window )
    return;
  [gesture.view removeGestureRecognizer:gesture];
  [window addGestureRecognizer:gesture];
}
