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


#include "ScreenshotTaker.h"
#include "Log.h"
#include "LogText.h"
#include "RemoteFileName.h"
#include "SafePictureReader.h"
#include "ScreenshotBackendInterface.h"

#include <QBuffer>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QMutexLocker>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>
#include <QtConcurrent/QtConcurrent>

#include <algorithm>

namespace
{
const char* const c_keepInPicturesSettingsKey = "Screenshot/KeepInPictures";
constexpr bool c_defaultKeepInPictures = true;
/** Qt's WebP writer is lossless at 100 (a VP8L stream): a screenshot's text stays exact, and smaller than at any lossy quality. */
constexpr int c_losslessQuality = 100;
/** The date and time in a picture's name: a file name's characters on every system, no colon. */
constexpr QLatin1StringView c_nameTimeFormat( "yyyy-MM-dd HH.mm.ss" );
}

ScreenshotTaker::ScreenshotTaker( ScreenshotBackendInterface& backend, QSettings* settings, QObject* parent )
  : QObject( parent )
  , m_backend( backend )
  , mp_settings( settings )
  , m_picturesFolder( defaultPicturesFolder() )
{
  setObjectName( QStringLiteral( "ScreenshotTaker" ) );
  m_pollTimer.setInterval( m_pollMsecs );
  connect( &m_pollTimer, &QTimer::timeout, this, &ScreenshotTaker::onPoll );
}

QString ScreenshotTaker::defaultPicturesFolder()
{
  const QString pictures = QStandardPaths::writableLocation( QStandardPaths::PicturesLocation );
  return pictures.isEmpty() ? QString() : pictures + QLatin1String( "/BeeBEEP" );
}

bool ScreenshotTaker::keepsInPictures() const
{
  return mp_settings && mp_settings->value( QLatin1String( c_keepInPicturesSettingsKey ), c_defaultKeepInPictures ).toBool();
}

void ScreenshotTaker::setKeepInPictures( bool keep )
{
  if( !mp_settings || keep == keepsInPictures() )
    return;
  mp_settings->setValue( QLatin1String( c_keepInPicturesSettingsKey ), keep );
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( keep ? "keeps the screenshots in" : "keeps the screenshots no longer in" ) << qPrintable( LogText::path( m_picturesFolder ) );
  emit keepInPicturesChanged();
}

QString ScreenshotTaker::picturesFolderForDisplay() const
{
  return QDir::toNativeSeparators( m_picturesFolder );
}

void ScreenshotTaker::setPicturesFolder( const QString& folder )
{
  m_picturesFolder = folder;
  emit picturesFolderChanged();
}

bool ScreenshotTaker::isAvailable() const noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return false;
#else
  return true;
#endif
}

QStringList ScreenshotTaker::screens() const
{
  return m_backend.screenNames();
}

int ScreenshotTaker::currentScreen() const
{
  return m_backend.currentScreen();
}

void ScreenshotTaker::setTimings( int poll_msecs, int settle_msecs, int max_wait_msecs )
{
  m_pollMsecs = std::max( 1, poll_msecs );
  m_settleMsecs = std::max( 0, settle_msecs );
  m_maxWaitMsecs = std::max( 0, max_wait_msecs );
  m_pollTimer.setInterval( m_pollMsecs );
}

void ScreenshotTaker::take( int screen_index, QObject* asker )
{
  if( m_busy || !isAvailable() || isFull() || !takeBlockedNote().isEmpty() )
    return;
  const int screens = static_cast<int>( m_backend.screenNames().size() );
  m_screen = screen_index >= 0 && screen_index < screens ? screen_index : m_backend.currentScreen(); // chosen before the windows go
  m_asker = Asker{ asker, asker != nullptr };
  m_busy = true;
  emit busyChanged();
  m_waitedMsecs = 0;
  const auto* asking_item = qobject_cast<const QQuickItem*>( asker );
  m_backend.hideWindows( asking_item ? asking_item->window() : nullptr );
  m_pollTimer.start();
}

void ScreenshotTaker::onPoll()
{
  m_waitedMsecs += m_pollMsecs;
  if( !m_backend.windowsHidden() && m_waitedMsecs < m_maxWaitMsecs )
    return;
  m_pollTimer.stop();
  if( !m_backend.windowsHidden() )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "windows still shown after" << m_waitedMsecs << "ms -- grabbing all the same";
  QTimer::singleShot( m_settleMsecs, this, &ScreenshotTaker::grabNow );
}

void ScreenshotTaker::grabNow()
{
  m_backend.grab( m_screen, [ this ]( const QImage& picture, const QString& error ) {
    m_backend.showWindows();
    save( picture, error, QStringLiteral( "screen %1" ).arg( m_screen ), tr( "The screen could not be captured." ) );
  } );
}

void ScreenshotTaker::takeWindow( const QString& window_id, QObject* asker )
{
  if( m_busy || !isAvailable() || isFull() || !takeBlockedNote().isEmpty() )
    return;
  m_asker = Asker{ asker, asker != nullptr };
  m_busy = true;
  emit busyChanged();
  m_backend.grabWindow( window_id, [ this, window_id ]( const QImage& picture, const QString& error ) {
    save( picture, error, QStringLiteral( "window %1" ).arg( window_id ), tr( "The window could not be captured." ) );
  } );
}

void ScreenshotTaker::save( const QImage& picture, const QString& error, const QString& what, const QString& failure )
{
  if( picture.isNull() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no screenshot of" << what << "--" << error;
    finish();
    emit failed( failure, m_asker.object );
    return;
  }
  //: The file name of a screenshot sent in a chat, what the receiver sees; %1 the date and time.
  const QString name = tr( "Screenshot %1" ).arg( QDateTime::currentDateTime().toString( c_nameTimeFormat ) );

  // Kept in the Pictures folder, the person's own file, when asked and it can be made:
  // its name reserved here, an empty file the next picture finds taken; written on the pool.
  QString path;
  // Not while the file types refuse a PNG: then it is held in memory, in the format they allow.
  if( keepsInPictures() && !m_picturesFolder.isEmpty() && allowsType( QStringLiteral( ".png" ) ) )
  {
    if( QDir().mkpath( m_picturesFolder ) )
    {
      path = QDir( m_picturesFolder ).filePath( name + QLatin1String( ".png" ) );
      for( int copy = 2; QFileInfo::exists( path ); ++copy )
        path = QDir( m_picturesFolder ).filePath( QStringLiteral( "%1 (%2).png" ).arg( name ).arg( copy ) );
      QFile reserved( path );
      if( !reserved.open( QIODevice::WriteOnly | QIODevice::NewOnly ) )
      {
        qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot write" << qPrintable( LogText::path( path ) );
        finish();
        emit failed( failure, m_asker.object );
        return;
      }
    }
    else
      qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot make" << qPrintable( LogText::path( m_picturesFolder ) ) << "-- the screenshot is held in memory";
  }

  // Otherwise never on disk: encoded in memory, under a token of its own. Either way on the pool.
  encodeOnPool( picture, name, path, what, failure, m_asker );
  finish(); // the next picture may be taken while this one is encoded
}

bool ScreenshotTaker::holdPasted( const QImage& picture, QObject* asker )
{
  //: What the composer says when a picture pasted from the clipboard cannot be held for sending.
  const QString failure = tr( "The picture could not be pasted." );
  if( picture.isNull() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no pasted picture -- the clipboard's could not be read";
    emit failed( failure, asker );
    return false;
  }
  //: The file name of a picture pasted into a chat, what the receiver sees; %1 the date and time.
  const QString name = tr( "Pasted image %1" ).arg( QDateTime::currentDateTime().toString( c_nameTimeFormat ) );
  return !holdGiven( picture, name, QStringLiteral( "a pasted picture" ), failure, asker ).isEmpty();
}

QString ScreenshotTaker::holdFromMiniApp( const QImage& picture, const QString& app_name, QObject* asker )
{
  // The app's name is its author's: made fit for a file as any name from outside.
  const QString name = RemoteFileName::sanitized( QStringLiteral( "%1 %2" ).arg( app_name, QDateTime::currentDateTime().toString( c_nameTimeFormat ) ) );
  //: What the composer says when a picture made in a Mini App cannot be held for sending.
  return holdGiven( picture, name, QStringLiteral( "a Mini App's picture" ), tr( "The picture could not be added." ), asker );
}

bool ScreenshotTaker::isEncoding( const QString& token ) const
{
  return std::any_of( m_encoding.cbegin(), m_encoding.cend(), [ &token ]( const Encoding& encoding ) { return encoding.token == token; } );
}

QString ScreenshotTaker::holdGiven( const QImage& picture, const QString& name, const QString& what, const QString& failure, QObject* asker )
{
  if( !pasteBlockedNote().isEmpty() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses" << what << "-- the administrator's file types refuse WebP and PNG";
    emit failed( pasteBlockedNote(), asker );
    return QString();
  }
  if( isFull() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses" << what << "--" << c_maxHeld << "already held";
    //: What the composer says when a picture is pasted while the most pictures it holds already wait for Send.
    emit failed( tr( "Too many pictures wait to be sent: send or remove one first." ), asker );
    return QString();
  }
  return encodeOnPool( picture, name, QString(), what, failure, Asker{ asker, asker != nullptr } );
}

QString ScreenshotTaker::heldExtension() const
{
  const QByteArray format = heldFormat();
  return format.isEmpty() ? QString() : QLatin1Char( '.' ) + QString::fromLatin1( format );
}

QByteArray ScreenshotTaker::heldFormat() const
{
  if( QImageWriter::supportedImageFormats().contains( m_heldFormat ) && allowsType( QLatin1Char( '.' ) + QString::fromLatin1( m_heldFormat ) ) )
    return m_heldFormat;
  if( allowsType( QStringLiteral( ".png" ) ) )
    return QByteArrayLiteral( "png" );
  return QByteArray();
}

bool ScreenshotTaker::allowsType( const QString& extension ) const
{
  return !m_allowsFileType || m_allowsFileType( QStringLiteral( "picture" ) + extension );
}

void ScreenshotTaker::setFileTypeRule( std::function<bool( const QString& file_name )> allows )
{
  m_allowsFileType = std::move( allows );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "holds pictures as" << ( heldFormat().isEmpty() ? QByteArray( "nothing: the file types refuse WebP and PNG" ) : heldFormat() );
  emit administratorChanged();
}

void ScreenshotTaker::setAllowedByAdministrator( bool allowed )
{
  if( allowed == m_allowedByAdministrator )
    return;
  m_allowedByAdministrator = allowed;
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( allowed ? "takes screenshots" : "takes no screenshot: beebeep.rc turns them off" );
  emit administratorChanged();
}

QString ScreenshotTaker::takeBlockedNote() const
{
  //: Under a menu entry an administrator turned off (the composer's Screenshot, Paste image).
  return m_allowedByAdministrator && !heldFormat().isEmpty() ? QString() : tr( "Blocked by the administrator" );
}

QString ScreenshotTaker::pasteBlockedNote() const
{
  //: Under a menu entry an administrator turned off (the composer's Screenshot, Paste image).
  return heldFormat().isEmpty() ? tr( "Blocked by the administrator" ) : QString();
}

QString ScreenshotTaker::encodeOnPool( const QImage& picture, const QString& name, const QString& path, const QString& what, const QString& failure, const Asker& asker )
{
  const QString token = QUuid::createUuid().toString( QUuid::WithoutBraces );
  m_encoding.append( Encoding{ token, name, path, picture.size(), what, failure, asker, false, Encoded() } );
  if( path.isEmpty() )
    emit heldChanged(); // counted as held: full may have changed
  auto* watcher = new QFutureWatcher<Encoded>( this );
  connect( watcher, &QFutureWatcherBase::finished, this, [ this, watcher, token ]()
  {
    onEncoded( token, watcher->result() );
    watcher->deleteLater();
  } );
  if( path.isEmpty() )
    watcher->setFuture( QtConcurrent::run( &ScreenshotTaker::encode, picture, heldFormat() ) );
  else
    watcher->setFuture( QtConcurrent::run( &ScreenshotTaker::writePng, picture, path ) );
  return token;
}

ScreenshotTaker::Encoded ScreenshotTaker::writePng( const QImage& picture, const QString& path )
{
  Encoded written;
  QFile file( path );
  if( file.open( QIODevice::WriteOnly | QIODevice::Truncate ) && picture.save( &file, "PNG" ) && file.flush() )
  {
    written.extension = QStringLiteral( ".png" );
    written.ok = true;
  }
  return written;
}

ScreenshotTaker::Encoded ScreenshotTaker::encode( const QImage& picture, const QByteArray& format )
{
  Encoded encoded;
  {
    QBuffer buffer( &encoded.bytes );
    buffer.open( QIODevice::WriteOnly );
    QImageWriter writer( &buffer, format );
    writer.setQuality( c_losslessQuality );
    if( writer.write( picture ) )
    {
      encoded.extension = QLatin1Char( '.' ) + QString::fromLatin1( format );
      encoded.ok = true;
      return encoded;
    }
    qCWarning( lcUi ) << "ScreenshotTaker: cannot write" << format << "--" << qPrintable( writer.errorString() ) << "-- the screenshot is held as PNG";
  }
  encoded.bytes.clear();
  QBuffer buffer( &encoded.bytes );
  buffer.open( QIODevice::WriteOnly );
  if( !picture.save( &buffer, "PNG" ) )
    return Encoded();
  encoded.extension = QStringLiteral( ".png" );
  encoded.ok = true;
  return encoded;
}

void ScreenshotTaker::onEncoded( const QString& token, const Encoded& encoded )
{
  const auto it = std::find_if( m_encoding.begin(), m_encoding.end(), [ & ]( const Encoding& encoding ) { return encoding.token == token; } );
  if( it == m_encoding.end() )
    return;
  it->ended = true;
  it->encoded = encoded;
  // In the order taken: a picture whose encode ended waits for the ones taken before it.
  while( !m_encoding.isEmpty() && m_encoding.constFirst().ended )
  {
    const Encoding done = m_encoding.takeFirst();
    if( !done.path.isEmpty() )
    {
      if( !done.encoded.ok )
      {
        qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot write" << qPrintable( LogText::path( done.path ) );
        QFile::remove( done.path ); // the name it reserved, never a file of someone else's
        emit failed( done.failure, done.asker.object );
        continue;
      }
      qCDebug( lcUi ) << qPrintable( objectName() ) << "screenshot of" << done.what << done.size << "in" << qPrintable( LogText::path( done.path ) );
      emit taken( done.path, done.size, done.asker.object );
      continue;
    }
    if( !done.encoded.ok )
    {
      qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot encode the screenshot of" << done.what;
      emit heldChanged();
      emit failed( done.failure, done.asker.object );
      continue;
    }
    if( done.asker.isGone() )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "lets the screenshot of" << done.what << "go: the conversation it was for is closed";
      emit heldChanged();
      continue;
    }
    const QString name = done.name + done.encoded.extension;
    {
      const QMutexLocker locker( &m_heldMutex );
      m_held.insert( done.token, Held{ name, done.encoded.bytes } );
    }
    qCDebug( lcUi ) << qPrintable( objectName() ) << "screenshot of" << done.what << done.size << "held in memory," << done.encoded.bytes.size() << "bytes as" << qPrintable( done.encoded.extension );
    emit heldChanged();
    emit held( done.token, name, done.size, done.asker.object );
  }
}

void ScreenshotTaker::finish()
{
  m_busy = false;
  emit busyChanged();
}

void ScreenshotTaker::discard( const QString& path_or_token )
{
  bool was_held = false;
  {
    const QMutexLocker locker( &m_heldMutex );
    was_held = m_held.remove( path_or_token );
  }
  if( was_held )
  {
    emit heldChanged();
    return;
  }
  const QFileInfo file( path_or_token );
  const bool in_pictures = !m_picturesFolder.isEmpty() && file.absolutePath() == QFileInfo( m_picturesFolder ).absoluteFilePath()
                           && file.fileName().endsWith( QLatin1String( ".png" ) );
  if( !in_pictures )
    return; // never a file outside the folder it writes
  QFile::remove( file.absoluteFilePath() );
}

QString ScreenshotTaker::heldName( const QString& token ) const
{
  const QMutexLocker locker( &m_heldMutex );
  return m_held.value( token ).name;
}

QByteArray ScreenshotTaker::takeHeld( const QString& token )
{
  QByteArray bytes;
  {
    const QMutexLocker locker( &m_heldMutex );
    bytes = m_held.take( token ).bytes;
  }
  if( !bytes.isEmpty() )
    emit heldChanged();
  return bytes;
}

QImage ScreenshotTaker::heldImage( const QString& token, const QSize& requested ) const
{
  QByteArray bytes;
  {
    const QMutexLocker locker( &m_heldMutex );
    bytes = m_held.value( token ).bytes;
  }
  if( bytes.isEmpty() )
    return QImage();
  QBuffer buffer( &bytes );
  buffer.open( QIODevice::ReadOnly );
  QImageReader reader( &buffer ); // WebP or PNG, by its bytes
  SafePictureReader::prepare( reader );
  const QSize stored = reader.size();
  // As an Image's sourceSize: one side given (the other 0, the strip's) scales by that side alone; never larger than the picture.
  const int width = requested.width() > 0 ? requested.width() : stored.width();
  const int height = requested.height() > 0 ? requested.height() : stored.height();
  if( stored.isValid() && !stored.isEmpty() )
  {
    const QSize scaled = stored.scaled( QSize( width, height ), Qt::KeepAspectRatio );
    if( scaled.width() < stored.width() && !scaled.isEmpty() )
      reader.setScaledSize( scaled );
  }
  return reader.read();
}

bool ScreenshotTaker::isFull() const
{
  const QMutexLocker locker( &m_heldMutex );
  const auto encoding_held = std::count_if( m_encoding.cbegin(), m_encoding.cend(), []( const Encoding& encoding ) { return encoding.path.isEmpty(); } );
  return m_held.size() + encoding_held >= c_maxHeld;
}
