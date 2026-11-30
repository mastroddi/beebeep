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


#include "IosMediaPickerBackend.h"
#include "MediaPicker.h"

#import <AVFoundation/AVFoundation.h>
#import <ImageIO/ImageIO.h>
#import <PhotosUI/PhotosUI.h>
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <QFileInfo>

#include <memory>
#include <utility>
#include <vector>

namespace
{
// A photo's long side once scaled, and its JPEG quality: WhatsApp's own
// "standard quality", small enough to send at once and still sharp on a phone.
constexpr int c_photoLongSidePixels = 1600;
constexpr double c_photoJpegQuality = 0.8;
// A video's picture in the composer's strip.
constexpr int c_thumbnailLongSidePixels = 300;
constexpr double c_thumbnailJpegQuality = 0.7;

using Done = std::function<void( const QList<PickedMedia>& items, const QString& error )>;

/** The view controller on top, the one the picker is presented from. */
UIViewController* topViewController()
{
  UIWindow* key_window = nil;
  for( UIScene* scene in UIApplication.sharedApplication.connectedScenes )
  {
    if( ![scene isKindOfClass:[UIWindowScene class]] )
      continue;
    for( UIWindow* window in ( (UIWindowScene*)scene ).windows )
    {
      if( window.isKeyWindow )
        key_window = window;
    }
  }
  UIViewController* top = key_window.rootViewController;
  while( top.presentedViewController )
    top = top.presentedViewController;
  return top;
}

bool writeJpeg( CGImageRef image, const QString& path, double quality )
{
  NSURL* url = [NSURL fileURLWithPath:path.toNSString()];
  CGImageDestinationRef destination = CGImageDestinationCreateWithURL( (__bridge CFURLRef)url, (__bridge CFStringRef)UTTypeJPEG.identifier, 1, nullptr );
  if( !destination )
    return false;
  NSDictionary* properties = @{ (__bridge NSString*)kCGImageDestinationLossyCompressionQuality: @( quality ) };
  CGImageDestinationAddImage( destination, image, (__bridge CFDictionaryRef)properties );
  const bool written = CGImageDestinationFinalize( destination );
  CFRelease( destination );
  return written;
}

/** The photo at source, upright and at most long_side pixels on its long side, as a JPEG at path. */
bool writeScaledPhoto( NSURL* source, const QString& path )
{
  CGImageSourceRef image_source = CGImageSourceCreateWithURL( (__bridge CFURLRef)source, nullptr );
  if( !image_source )
    return false;
  NSDictionary* options = @{ (__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways: @YES,
                             (__bridge NSString*)kCGImageSourceCreateThumbnailWithTransform: @YES,
                             (__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize: @( c_photoLongSidePixels ) };
  CGImageRef image = CGImageSourceCreateThumbnailAtIndex( image_source, 0, (__bridge CFDictionaryRef)options );
  CFRelease( image_source );
  if( !image )
    return false;
  const bool written = writeJpeg( image, path, c_photoJpegQuality );
  CGImageRelease( image );
  return written;
}

/** The first frame of the video at source, small, as a JPEG at path; waits for it (called off the main thread). */
bool writeVideoThumbnail( NSURL* source, const QString& path )
{
  AVURLAsset* asset = [AVURLAsset URLAssetWithURL:source options:nil];
  AVAssetImageGenerator* generator = [AVAssetImageGenerator assetImageGeneratorWithAsset:asset];
  generator.appliesPreferredTrackTransform = YES;
  generator.maximumSize = CGSizeMake( c_thumbnailLongSidePixels, c_thumbnailLongSidePixels );
  dispatch_semaphore_t generated = dispatch_semaphore_create( 0 );
  __block bool written = false;
  [generator generateCGImageAsynchronouslyForTime:kCMTimeZero completionHandler:^( CGImageRef image, CMTime, NSError* )
  {
    if( image )
      written = writeJpeg( image, path, c_thumbnailJpegQuality );
    dispatch_semaphore_signal( generated );
  }];
  dispatch_semaphore_wait( generated, DISPATCH_TIME_FOREVER );
  return written;
}

/** The name an item is sent with: the gallery's own ("IMG_1234") when it gives one. */
QString baseNameOf( NSItemProvider* provider, bool video )
{
  NSString* suggested = provider.suggestedName;
  if( suggested.length > 0 )
    return QString::fromNSString( suggested ).replace( QLatin1Char( '/' ), QLatin1Char( '_' ) );
  return video ? QStringLiteral( "Video" ) : QStringLiteral( "Photo" );
}

} // anonymous namespace

/**
 * Holds what one pick needs until the picker answers; keeps itself alive
 * meanwhile (the picker's delegate is weak). The picker swiped away answers
 * nothing of its own: the sheet's dismissal counts as a cancel then, so a
 * pick always ends.
 */
@interface BeeBEEPMediaPickerDelegate : NSObject <PHPickerViewControllerDelegate, UIAdaptivePresentationControllerDelegate>
{
@public
  QString folder;
  Done done;
}
@property( nonatomic, strong ) BeeBEEPMediaPickerDelegate* selfWhilePicking;
@end

@implementation BeeBEEPMediaPickerDelegate

- (void)picker:(PHPickerViewController*)picker didFinishPicking:(NSArray<PHPickerResult*>*)results
{
  [picker dismissViewControllerAnimated:YES completion:nil];
  if( !done )
    return;
  const Done finished = std::exchange( done, nullptr );
  const QString target_folder = folder;
  self.selfWhilePicking = nil;
  if( results.count == 0 )
  {
    finished( {}, QString() ); // cancelled
    return;
  }

  // One slot per item, in the order picked; each filled on whatever queue
  // the provider calls back on, read on the main queue once all are done.
  // The folder is one, so the names are chosen on one serial queue.
  auto copies = std::make_shared<std::vector<PickedMedia>>( results.count );
  auto errors = std::make_shared<QStringList>();
  dispatch_queue_t naming = dispatch_queue_create( "net.beebeep.media-picker.naming", DISPATCH_QUEUE_SERIAL );
  dispatch_group_t group = dispatch_group_create();
  NSUInteger index = 0;
  for( PHPickerResult* result in results )
  {
    NSItemProvider* provider = result.itemProvider;
    const bool video = [provider hasItemConformingToTypeIdentifier:UTTypeMovie.identifier];
    const bool photo = !video && [provider hasItemConformingToTypeIdentifier:UTTypeImage.identifier];
    const NSUInteger slot = index++;
    if( !video && !photo )
    {
      dispatch_sync( naming, ^{ errors->append( QStringLiteral( "item %1 is neither a photo nor a video" ).arg( slot ) ); } );
      continue;
    }
    const QString base_name = baseNameOf( provider, video );
    dispatch_group_enter( group );
    NSString* type = video ? UTTypeMovie.identifier : UTTypeImage.identifier;
    [provider loadFileRepresentationForTypeIdentifier:type completionHandler:^( NSURL* url, NSError* error )
    {
      // The file at url is iOS's, gone once this block returns: copied here.
      PickedMedia item;
      item.video = video;
      QString failure;
      if( !url )
        failure = QStringLiteral( "no file for item %1: %2" ).arg( slot ).arg( QString::fromNSString( error.localizedDescription ) );
      else
      {
        const QString extension = video ? QString::fromNSString( url.pathExtension ).toLower() : QStringLiteral( "jpg" );
        __block QString path;
        __block QString thumbnail_path;
        dispatch_sync( naming, ^{
          path = MediaPicker::freePathFor( target_folder, base_name + QLatin1Char( '.' ) + ( extension.isEmpty() ? QStringLiteral( "mov" ) : extension ) );
          if( video )
            thumbnail_path = MediaPicker::freePathFor( target_folder, QFileInfo( path ).completeBaseName() + QStringLiteral( "-thumbnail.jpg" ) );
          // Taken now, so the next name chosen is another.
          [[NSFileManager defaultManager] createFileAtPath:path.toNSString() contents:nil attributes:nil];
          if( video )
            [[NSFileManager defaultManager] createFileAtPath:thumbnail_path.toNSString() contents:nil attributes:nil];
        } );
        if( video )
        {
          NSURL* target = [NSURL fileURLWithPath:path.toNSString()];
          [[NSFileManager defaultManager] removeItemAtURL:target error:nil];
          NSError* copy_error = nil;
          if( [[NSFileManager defaultManager] copyItemAtURL:url toURL:target error:&copy_error] )
          {
            // A copy keeps the original's date, days old for a video taken
            // last week: the folder's sweep at the next start goes by it.
            [[NSFileManager defaultManager] setAttributes:@{ NSFileModificationDate: [NSDate date] } ofItemAtPath:path.toNSString() error:nil];
            item.path = path;
            if( writeVideoThumbnail( target, thumbnail_path ) )
              item.thumbnailPath = thumbnail_path;
            else
              [[NSFileManager defaultManager] removeItemAtPath:thumbnail_path.toNSString() error:nil];
          }
          else
          {
            [[NSFileManager defaultManager] removeItemAtPath:thumbnail_path.toNSString() error:nil];
            failure = QStringLiteral( "video %1 not copied: %2" ).arg( slot ).arg( QString::fromNSString( copy_error.localizedDescription ) );
          }
        }
        else if( writeScaledPhoto( url, path ) )
          item.path = path;
        else
        {
          [[NSFileManager defaultManager] removeItemAtPath:path.toNSString() error:nil];
          failure = QStringLiteral( "photo %1 not converted" ).arg( slot );
        }
      }
      dispatch_sync( naming, ^{
        if( failure.isEmpty() )
          ( *copies )[ slot ] = item;
        else
          errors->append( failure );
      } );
      dispatch_group_leave( group );
    }];
  }

  dispatch_group_notify( group, dispatch_get_main_queue(), ^{
    QList<PickedMedia> items;
    for( const PickedMedia& item : *copies )
    {
      if( !item.path.isEmpty() )
        items.append( item );
    }
    finished( items, errors->join( QStringLiteral( "; " ) ) );
  } );
}

- (void)presentationControllerDidDismiss:(UIPresentationController*)presentation_controller
{
  Q_UNUSED( presentation_controller );
  if( !done )
    return;
  const Done finished = std::exchange( done, nullptr );
  self.selfWhilePicking = nil;
  finished( {}, QString() ); // swiped away: cancelled
}

@end

void IosMediaPickerBackend::pick( Kind kind, int max_items, const QString& folder, std::function<void( const QList<PickedMedia>& items, const QString& error )> done )
{
  UIViewController* top = topViewController();
  if( !top )
  {
    done( {}, QStringLiteral( "no view controller to present the picker from" ) );
    return;
  }
  PHPickerConfiguration* configuration = [[PHPickerConfiguration alloc] init];
  configuration.selectionLimit = max_items;
  configuration.filter = kind == Kind::Photos
    ? PHPickerFilter.imagesFilter
    : [PHPickerFilter anyFilterMatchingSubfilters:@[ PHPickerFilter.imagesFilter, PHPickerFilter.videosFilter ]];
  // The picker hands the original, never a copy it converts first: the photo is scaled here anyway.
  configuration.preferredAssetRepresentationMode = PHPickerConfigurationAssetRepresentationModeCurrent;
  configuration.selection = PHPickerConfigurationSelectionOrdered;

  BeeBEEPMediaPickerDelegate* delegate = [[BeeBEEPMediaPickerDelegate alloc] init];
  delegate->folder = folder;
  delegate->done = std::move( done );
  delegate.selfWhilePicking = delegate;

  PHPickerViewController* picker = [[PHPickerViewController alloc] initWithConfiguration:configuration];
  picker.delegate = delegate;
  picker.presentationController.delegate = delegate;
  [top presentViewController:picker animated:YES completion:nil];
}
