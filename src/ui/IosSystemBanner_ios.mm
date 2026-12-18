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
#include "IosSystemBanner.h"

#include "Log.h"

#import <UIKit/UIKit.h>

#include <QGuiApplication>
#include <QWindow>

/** A label that tells a tap on itself through a block. */
@interface BeeBannerLabel : UILabel
@property (copy) void ( ^onTapped )( void );
@end

@implementation BeeBannerLabel

- (void)wasTapped
{
  if( self.onTapped )
    self.onTapped();
}

@end

namespace
{
  constexpr CGFloat c_margin = 8;
  constexpr CGFloat c_padding = 12;
  constexpr CGFloat c_iconSide = 32;
  constexpr CGFloat c_touchSide = 44;
  constexpr CGFloat c_maximumWidth = 480;
  constexpr NSInteger c_maximumLines = 4;

  UIColor* uiColorOf( const QColor& color )
  {
    return [UIColor colorWithRed:color.redF() green:color.greenF() blue:color.blueF() alpha:color.alphaF()];
  }

  /** The application's icon as the system packed it; nil when the bundle names none. */
  UIImage* applicationIcon()
  {
    NSDictionary* icons = [NSBundle mainBundle].infoDictionary[@"CFBundleIcons"];
    NSString* name = [icons[@"CFBundlePrimaryIcon"][@"CFBundleIconFiles"] lastObject];
    return name ? [UIImage imageNamed:name] : nil;
  }

  UIWindow* applicationWindow()
  {
    QWindow* window = QGuiApplication::focusWindow();
    if( !window && !QGuiApplication::topLevelWindows().isEmpty() )
      window = QGuiApplication::topLevelWindows().constFirst();
    return window ? ( ( __bridge UIView* )reinterpret_cast<void*>( window->winId() ) ).window : nil;
  }
}

IosSystemBanner::IosSystemBanner( QObject* parent )
 : SystemBanner( parent )
{
  setObjectName( QStringLiteral( "IosSystemBanner" ) );
}

IosSystemBanner::~IosSystemBanner()
{
  erase();
}

void IosSystemBanner::draw( const QString& text, const QString& action_text, const QString& close_name, const QColor& background, const QColor& ink )
{
  erase();
  UIWindow* window = applicationWindow();
  if( !window )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no window to show a notice in";
    return;
  }
  UIColor* ink_color = uiColorOf( ink );

  UIView* card = [[UIView alloc] init];
  card.translatesAutoresizingMaskIntoConstraints = NO;
  card.backgroundColor = uiColorOf( background );
  card.layer.cornerRadius = 16;
  card.layer.shadowOpacity = 0.35f;
  card.layer.shadowRadius = 12;
  card.layer.shadowOffset = CGSizeMake( 0, 4 );

  BeeBannerLabel* label = [[BeeBannerLabel alloc] init];
  label.text = text.toNSString();
  label.textColor = ink_color;
  label.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody]; // the person's own text size
  label.adjustsFontForContentSizeCategory = YES;
  label.numberOfLines = c_maximumLines;
  label.userInteractionEnabled = YES;
  label.onTapped = ^{ emit tapped(); };
  [label addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:label action:@selector( wasTapped )]];

  UIStackView* words = [[UIStackView alloc] initWithArrangedSubviews:@[ label ]];
  words.axis = UILayoutConstraintAxisVertical;
  words.alignment = UIStackViewAlignmentLeading;
  if( !action_text.isEmpty() )
  {
    UIAction* act = [UIAction actionWithTitle:action_text.toNSString() image:nil identifier:nil handler:^( UIAction* ) { emit actionTriggered(); }];
    UIButton* button = [UIButton buttonWithType:UIButtonTypeSystem primaryAction:act];
    button.tintColor = ink_color;
    button.titleLabel.font = [UIFont preferredFontForTextStyle:UIFontTextStyleHeadline];
    [button.heightAnchor constraintGreaterThanOrEqualToConstant:c_touchSide].active = YES;
    [words addArrangedSubview:button];
  }

  UIAction* close = [UIAction actionWithTitle:@"" image:[UIImage systemImageNamed:@"xmark"] identifier:nil handler:^( UIAction* ) { hide(); }];
  UIButton* cross = [UIButton buttonWithType:UIButtonTypeSystem primaryAction:close];
  cross.tintColor = ink_color;
  cross.accessibilityLabel = close_name.toNSString();
  [cross.widthAnchor constraintEqualToConstant:c_touchSide].active = YES;
  [cross.heightAnchor constraintEqualToConstant:c_touchSide].active = YES;

  UIStackView* row = [[UIStackView alloc] init];
  row.translatesAutoresizingMaskIntoConstraints = NO;
  row.axis = UILayoutConstraintAxisHorizontal;
  row.alignment = UIStackViewAlignmentCenter;
  row.spacing = c_padding;
  if( UIImage* icon = applicationIcon() )
  {
    UIImageView* icon_view = [[UIImageView alloc] initWithImage:icon];
    icon_view.layer.cornerRadius = 7;
    icon_view.clipsToBounds = YES;
    [icon_view.widthAnchor constraintEqualToConstant:c_iconSide].active = YES;
    [icon_view.heightAnchor constraintEqualToConstant:c_iconSide].active = YES;
    [row addArrangedSubview:icon_view];
  }
  [row addArrangedSubview:words];
  [row addArrangedSubview:cross];
  [card addSubview:row];
  [window addSubview:card];

  UILayoutGuide* safe = window.safeAreaLayoutGuide;
  NSLayoutConstraint* full_width = [card.widthAnchor constraintEqualToAnchor:safe.widthAnchor constant:-2 * c_margin];
  full_width.priority = UILayoutPriorityDefaultHigh; // less on a tablet, whose banner stops at the width below
  [NSLayoutConstraint activateConstraints:@[
    [card.topAnchor constraintEqualToAnchor:safe.topAnchor constant:c_margin], [card.centerXAnchor constraintEqualToAnchor:safe.centerXAnchor],
    full_width, [card.widthAnchor constraintLessThanOrEqualToConstant:c_maximumWidth],
    [row.topAnchor constraintEqualToAnchor:card.topAnchor constant:c_padding], [row.bottomAnchor constraintEqualToAnchor:card.bottomAnchor constant:-c_padding],
    [row.leadingAnchor constraintEqualToAnchor:card.leadingAnchor constant:c_padding], [row.trailingAnchor constraintEqualToAnchor:card.trailingAnchor constant:-4]
  ]];
  mp_view = CFBridgingRetain( card );

  if( !UIAccessibilityIsReduceMotionEnabled() )
  {
    [window layoutIfNeeded];
    card.transform = CGAffineTransformMakeTranslation( 0, -CGRectGetMaxY( card.frame ) );
    [UIView animateWithDuration:0.25 delay:0 options:UIViewAnimationOptionCurveEaseOut | UIViewAnimationOptionAllowUserInteraction
                     animations:^{ card.transform = CGAffineTransformIdentity; } completion:nil];
  }
  UIAccessibilityPostNotification( UIAccessibilityAnnouncementNotification, label.text ); // the focus stays where it is
}

void IosSystemBanner::erase()
{
  UIView* card = CFBridgingRelease( mp_view );
  mp_view = nullptr;
  [card removeFromSuperview];
}
