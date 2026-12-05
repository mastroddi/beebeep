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


#include "AppleUserNotificationCenter.h"
#include "Log.h"

#import <AppKit/AppKit.h>
#import <UserNotifications/UserNotifications.h>

#include <QCoreApplication>
#include <QMetaObject>
#include <QPointer>

namespace
{
NSString* const c_chatIdKey = @"chatId";
NSString* const c_messageUuidKey = @"messageUuid";

UserNotificationCenterInterface::Authorization authorizationOf( UNAuthorizationStatus status )
{
  switch( status )
  {
  case UNAuthorizationStatusNotDetermined:
    return UserNotificationCenterInterface::Authorization::NotDetermined;
  case UNAuthorizationStatusDenied:
    return UserNotificationCenterInterface::Authorization::Denied;
  default:
    return UserNotificationCenterInterface::Authorization::Allowed; // authorized, provisional
  }
}

NSString* identifierOf( const QUuid& message_uuid )
{
  return ( message_uuid.isNull() ? QUuid::createUuid() : message_uuid ).toString( QUuid::WithoutBraces ).toNSString();
}

NSString* threadOf( VNumber chat_id )
{
  return QString::number( chat_id ).toNSString();
}
} // anonymous namespace

/** The framework's delegate: a click on a notification, a notification due while BeeBEEP is in front. */
@interface BeeUserNotificationDelegate : NSObject <UNUserNotificationCenterDelegate>
@property( nonatomic, assign ) AppleUserNotificationCenter* owner; ///< Cleared by the owner's destructor.
@end

@implementation BeeUserNotificationDelegate

- (void)userNotificationCenter:(UNUserNotificationCenter*)center
    didReceiveNotificationResponse:(UNNotificationResponse*)response
             withCompletionHandler:(void ( ^ )( void ))completion_handler
{
  Q_UNUSED( center )
  AppleUserNotificationCenter* owner = self.owner;
  if( owner != nullptr && [response.actionIdentifier isEqualToString:UNNotificationDefaultActionIdentifier] )
  {
    NSDictionary* info = response.notification.request.content.userInfo;
    NSNumber* chat = [info[c_chatIdKey] isKindOfClass:[NSNumber class]] ? info[c_chatIdKey] : nil;
    NSString* uuid = [info[c_messageUuidKey] isKindOfClass:[NSString class]] ? info[c_messageUuidKey] : nil;
    const VNumber chat_id = chat != nil ? static_cast<VNumber>( chat.unsignedLongLongValue ) : ID_INVALID;
    const QUuid message_uuid( uuid != nil ? QString::fromNSString( uuid ) : QString() );
    QMetaObject::invokeMethod( owner, [ owner, chat_id, message_uuid ]() { emit owner->activated( chat_id, message_uuid ); }, Qt::QueuedConnection );
  }
  completion_handler();
}

// **Deliberately shown while BeeBEEP is in front too**: NotificationController
// already decided this notice is due (the window put away, another chat open).
- (void)userNotificationCenter:(UNUserNotificationCenter*)center
       willPresentNotification:(UNNotification*)notification
         withCompletionHandler:(void ( ^ )( UNNotificationPresentationOptions ))completion_handler
{
  Q_UNUSED( center )
  Q_UNUSED( notification )
  completion_handler( UNNotificationPresentationOptionBanner | UNNotificationPresentationOptionList );
}

@end

struct AppleUserNotificationCenter::Private
{
  BeeUserNotificationDelegate* delegate = nil;
  Authorization authorization = Authorization::Unknown;
  bool showsAlerts = false;
  bool statusRead = false;
};

bool AppleUserNotificationCenter::isUsableHere()
{
  NSBundle* bundle = NSBundle.mainBundle;
  return bundle.bundleIdentifier.length > 0 && [bundle.bundlePath hasSuffix:@".app"];
}

AppleUserNotificationCenter::AppleUserNotificationCenter( QObject* parent )
 : UserNotificationCenterInterface( parent ),
   mp( std::make_unique<Private>() )
{
  setObjectName( QStringLiteral( "AppleUserNotificationCenter" ) );
  mp->delegate = [BeeUserNotificationDelegate new];
  mp->delegate.owner = this;
  UNUserNotificationCenter.currentNotificationCenter.delegate = mp->delegate;
  refresh();
}

AppleUserNotificationCenter::~AppleUserNotificationCenter()
{
  mp->delegate.owner = nullptr;
  if( UNUserNotificationCenter.currentNotificationCenter.delegate == mp->delegate )
    UNUserNotificationCenter.currentNotificationCenter.delegate = nil;
}

UserNotificationCenterInterface::Authorization AppleUserNotificationCenter::authorization() const
{
  return mp->authorization;
}

bool AppleUserNotificationCenter::showsAlerts() const
{
  return mp->authorization == Authorization::Allowed && mp->showsAlerts;
}

void AppleUserNotificationCenter::refresh()
{
  QPointer<AppleUserNotificationCenter> self( this );
  [UNUserNotificationCenter.currentNotificationCenter getNotificationSettingsWithCompletionHandler:^( UNNotificationSettings* settings ) {
    const Authorization authorization = authorizationOf( settings.authorizationStatus );
    const bool shows_alerts = settings.alertSetting == UNNotificationSettingEnabled && settings.alertStyle != UNAlertStyleNone;
    QMetaObject::invokeMethod( qApp, [ self, authorization, shows_alerts ]() {
      if( self )
        self->takeStatus( authorization, shows_alerts );
    }, Qt::QueuedConnection );
  }];
}

void AppleUserNotificationCenter::requestAuthorization()
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "asks macOS to allow notifications, sounds and badges";
  QPointer<AppleUserNotificationCenter> self( this );
  const UNAuthorizationOptions options = UNAuthorizationOptionAlert | UNAuthorizationOptionSound | UNAuthorizationOptionBadge;
  [UNUserNotificationCenter.currentNotificationCenter requestAuthorizationWithOptions:options completionHandler:^( BOOL granted, NSError* error ) {
    if( error != nil )
      qCWarning( lcUi ) << "AppleUserNotificationCenter: macOS' question failed:" << QString::fromNSString( error.localizedDescription );
    else
      qCInfo( lcUi ) << "AppleUserNotificationCenter: macOS answered" << ( granted ? "allowed" : "not allowed" );
    QMetaObject::invokeMethod( qApp, [ self ]() {
      if( self )
        self->refresh();
    }, Qt::QueuedConnection );
  }];
}

void AppleUserNotificationCenter::post( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid, bool with_sound )
{
  UNMutableNotificationContent* content = [UNMutableNotificationContent new];
  content.title = title.toNSString();
  content.body = text.toNSString();
  content.threadIdentifier = threadOf( chat_id );
  if( with_sound )
    content.sound = [UNNotificationSound defaultSound]; // the person chose the system's sound: BeeBEEP's beep stays silent
  content.userInfo = @{ c_chatIdKey: @( static_cast<unsigned long long>( chat_id ) ),
                        c_messageUuidKey: message_uuid.toString( QUuid::WithoutBraces ).toNSString() };
  UNNotificationRequest* request = [UNNotificationRequest requestWithIdentifier:identifierOf( message_uuid ) content:content trigger:nil];
  [UNUserNotificationCenter.currentNotificationCenter addNotificationRequest:request withCompletionHandler:^( NSError* error ) {
    if( error != nil )
      qCWarning( lcUi ) << "AppleUserNotificationCenter: macOS refused a notification:" << QString::fromNSString( error.localizedDescription );
  }];
}

void AppleUserNotificationCenter::remove( const QUuid& message_uuid )
{
  if( message_uuid.isNull() )
    return;
  NSArray<NSString*>* identifiers = @[ identifierOf( message_uuid ) ];
  [UNUserNotificationCenter.currentNotificationCenter removeDeliveredNotificationsWithIdentifiers:identifiers];
  [UNUserNotificationCenter.currentNotificationCenter removePendingNotificationRequestsWithIdentifiers:identifiers];
}

void AppleUserNotificationCenter::removeChat( VNumber chat_id )
{
  NSString* thread = threadOf( chat_id );
  [UNUserNotificationCenter.currentNotificationCenter getDeliveredNotificationsWithCompletionHandler:^( NSArray<UNNotification*>* delivered ) {
    NSMutableArray<NSString*>* identifiers = [NSMutableArray array];
    for( UNNotification* notification in delivered )
    {
      if( [notification.request.content.threadIdentifier isEqualToString:thread] )
        [identifiers addObject:notification.request.identifier];
    }
    if( identifiers.count > 0 )
      [UNUserNotificationCenter.currentNotificationCenter removeDeliveredNotificationsWithIdentifiers:identifiers];
  }];
}

bool AppleUserNotificationCenter::openSystemSettings()
{
  NSString* page = [@"x-apple.systempreferences:com.apple.Notifications-Settings.extension?id=" stringByAppendingString:NSBundle.mainBundle.bundleIdentifier];
  NSURL* url = [NSURL URLWithString:page];
  return url != nil && [NSWorkspace.sharedWorkspace openURL:url];
}

void AppleUserNotificationCenter::takeStatus( Authorization authorization, bool shows_alerts )
{
  if( mp->statusRead && authorization == mp->authorization && shows_alerts == mp->showsAlerts )
    return;
  mp->statusRead = true;
  mp->authorization = authorization;
  mp->showsAlerts = shows_alerts;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "macOS' answer:"
                  << ( authorization == Authorization::Allowed ? "allowed" : authorization == Authorization::Denied ? "denied" : "not asked yet" )
                  << ( shows_alerts ? "with banners" : "without banners" );
  emit statusChanged();
}
