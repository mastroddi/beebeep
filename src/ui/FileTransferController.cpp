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

#include "FileTransferController.h"

#include "AttachmentThumbnailMaker.h"
#include "BluetoothPhotoReducer.h"
#include "ChatTextFormat.h"
#include "CoreClient.h"
#include "FileTransferPolicyWords.h"
#include "Log.h"
#include "LogText.h"
#include "PickedFile.h"
#include "PictureConverter.h"
#include "SafePictureReader.h"
#include "ScreenshotTaker.h"
#include "VoiceRecorder.h"
#include "WindowsDroppedEnding.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QImageReader>
#include <QMimeDatabase>
#include <QPointer>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>
#include <QtConcurrent>

#include <algorithm>

namespace
{

const char* const c_convertUnreadablePicturesSettingsKey = "FileTransfer/ConvertUnreadablePictures";

/** @brief Whether file_path is a picture of more than one frame: a format that animates is asked its count, which reads the file's blocks, not its pixels. */
bool isAnimatedPicture( const QString& file_path )
{
  QImageReader reader( file_path );
  SafePictureReader::prepare( reader );
  return reader.supportsAnimation() && reader.imageCount() != 1;
}

} // anonymous namespace

FileTransferController::FileTransferController( CoreClient& core_client, QSettings* settings, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client ),
   mp_settings( settings )
{
  setObjectName( QStringLiteral( "FileTransferController" ) );

  // The interface's edge: Core's texts travel in English, and are translated here, as QML shows them.
  connect( &m_coreClient, &CoreClient::fileTransferWarning, this, [ this ]( VNumber chat_id, const TranslatableText& text )
  {
    emit fileTransferWarning( chat_id, text.translated() );
  } );
  connect( &m_coreClient, &CoreClient::fileTransferError, this, [ this ]( const QUuid& message_id, VNumber chat_id, const TranslatableText& reason )
  {
    emit fileTransferError( message_id, chat_id, reason.translated() );
    endForwardTurnOf( message_id );
  } );
  connect( &m_coreClient, &CoreClient::fileTransferSameFileAsked, this, [ this ]( const QUuid& action_id, VNumber chat_id, const QString& chat_name, const QStringList& file_names )
  {
    emit sameFileQuestionAsked( action_id.toString( QUuid::WithoutBraces ), chat_id, chat_name, file_names );
  } );
  connect( &m_coreClient, &CoreClient::fileTransferOfferHeld, this, &FileTransferController::endForwardTurnOf ); // what follows a held file goes at once
  connect( &m_coreClient, &CoreClient::chatMessageAdded, this, [ this ]( const ChatMessage& message ) { endForwardTurnOf( message.messageUuid() ); } );
  connect( &m_coreClient, &CoreClient::attachmentForwardSourceAnswered, this, &FileTransferController::onForwardSourceAnswered );
}

QStringList FileTransferController::readableImageMimeTypes()
{
  QStringList names;
  for( const QByteArray& mime_type : QImageReader::supportedMimeTypes() )
  {
    if( SafePictureReader::isAllowedMimeType( mime_type ) )
      names.append( QString::fromLatin1( mime_type ) );
  }
  return names;
}

bool FileTransferController::convertsUnreadablePictures() const
{
  return !mp_settings || mp_settings->value( QLatin1String( c_convertUnreadablePicturesSettingsKey ), true ).toBool();
}

void FileTransferController::setConvertUnreadablePictures( bool convert )
{
  if( !mp_settings || convert == convertsUnreadablePictures() )
    return;
  mp_settings->setValue( QLatin1String( c_convertUnreadablePicturesSettingsKey ), convert );
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( convert ? "converts" : "no longer converts" ) << "the pictures a recipient cannot read";
  emit convertUnreadablePicturesChanged();
}

void FileTransferController::sendFile( VNumber chat_id, const QUrl& file_url )
{
  // Core says it when the chat refuses it (fileTransferWarning()): nothing to wait for here.
  if( file_url.isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "was given no file to send to chat id" << chat_id; // no name to say
    return;
  }
  offerWithQuality( chat_id, PickedFile::pathOf( file_url ), std::nullopt, QUuid::createUuid(), []( const QUuid& ) {} );
}

void FileTransferController::sendFiles( VNumber chat_id, const QList<QUrl>& file_urls )
{
  const QUuid action_id = QUuid::createUuid();
  for( const QUrl& file_url : file_urls )
    offerWithQuality( chat_id, PickedFile::pathOf( file_url ), std::nullopt, action_id, []( const QUuid& ) {} );
}

void FileTransferController::answerSameFileQuestion( const QString& action_id, VNumber chat_id, bool cancel_previous )
{
  m_coreClient.answerSameFileQuestion( QUuid::fromString( action_id ), chat_id, cancel_previous );
}

void FileTransferController::offerWithQuality( VNumber chat_id, const QString& local_path, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const OfferDone& done )
{
  // No picture made of it: the copy would be another file's. Core refuses it, and says so.
  if( WindowsDroppedEnding::misleadsHere( local_path ) )
  {
    m_coreClient.sendFile( chat_id, local_path, false, this, done, forwarded_from, action_id );
    return;
  }
  m_coreClient.askAttachmentQuality( chat_id, local_path, readableImageMimeTypes(), isAnimatedPicture( local_path ), convertsUnreadablePictures(), this,
                                     [ this, chat_id, local_path, forwarded_from, action_id, done ]( const SmartAttachmentQuality::Verdict& verdict )
  {
    if( verdict.reduce() )
      offerReducedPhoto( chat_id, local_path, verdict, forwarded_from, action_id, done );
    else if( verdict.convert() )
      offerConvertedPicture( chat_id, local_path, forwarded_from, action_id, done );
    else
      m_coreClient.sendFile( chat_id, local_path, false, this, done, forwarded_from, action_id );
  } );
}

void FileTransferController::forwardMessages( VNumber chat_id, const QVariantList& messages )
{
  ChatForward& forward = m_forwards[ chat_id ];
  for( const QVariant& entry : messages )
  {
    const QVariantMap map = entry.toMap();
    // A forwarded code stays code, in its language.
    const bool is_code = map.value( QStringLiteral( "textKind" ) ).toString() == ChatTextFormat::kindName( ChatTextFormat::Kind::Code );
    ChatForwardItem item{ map.value( QStringLiteral( "text" ) ).toString(), map.value( QStringLiteral( "senderId" ) ).value<VNumber>(), map.value( QStringLiteral( "senderName" ) ).toString(),
                          is_code ? ChatTextFormat::code( map.value( QStringLiteral( "language" ) ).toString() ) : ChatTextFormat() };
    item.attachmentMessageUuid = map.value( QStringLiteral( "attachmentMessageUuid" ) ).toUuid();
    item.isVoiceMessage = map.value( QStringLiteral( "isVoiceMessage" ) ).toBool();
    forward.items.append( item );
  }
  if( !forward.waiting )
    forwardNext( chat_id );
}

void FileTransferController::forwardNext( VNumber chat_id )
{
  const auto it = m_forwards.find( chat_id );
  if( it == m_forwards.end() )
    return;

  it->waiting = false;
  it->awaitedMessageId = QUuid();
  QList<ChatForwardItem> texts;
  while( !it->items.isEmpty() && it->items.first().attachmentMessageUuid.isNull() )
    texts.append( it->items.takeFirst() );
  if( !texts.isEmpty() )
    m_coreClient.forwardChatMessages( chat_id, texts ); // one post: Core keeps the ids of all of them with one write

  if( it->items.isEmpty() )
  {
    m_forwards.erase( it );
    return;
  }

  it->current = it->items.takeFirst();
  it->waiting = true;
  if( it->current.isVoiceMessage )
  {
    const OfferDone done = [ this, chat_id ]( const QUuid& message_id )
    {
      if( message_id.isNull() )
        forwardNext( chat_id );
      else
        m_forwards[ chat_id ].awaitedMessageId = message_id;
    };
    m_coreClient.forwardVaultAttachment( chat_id, it->current.attachmentMessageUuid, it->current.forwardedFromSenderId, it->current.forwardedFromSenderName, true, this, done, it->actionId );
    return;
  }
  m_coreClient.findAttachmentForwardSource( chat_id, it->current.attachmentMessageUuid );
}

void FileTransferController::onForwardSourceAnswered( VNumber chat_id, const AttachmentForwardSource& source )
{
  const auto it = m_forwards.find( chat_id );
  if( it == m_forwards.end() || !it->waiting || it->current.attachmentMessageUuid != source.sourceMessageUuid )
    return;
  const OfferDone done = [ this, chat_id ]( const QUuid& message_id )
  {
    if( message_id.isNull() )
      forwardNext( chat_id );
    else
      m_forwards[ chat_id ].awaitedMessageId = message_id;
  };
  if( source.outcome == AttachmentForwardSource::Outcome::InVault )
  {
    // A file BeeBEEP made, sent from here: Core forwards it from the vault, its bytes never here.
    m_coreClient.forwardVaultAttachment( chat_id, it->current.attachmentMessageUuid, it->current.forwardedFromSenderId, it->current.forwardedFromSenderName, false, this, done, it->actionId );
    return;
  }
  if( source.outcome != AttachmentForwardSource::Outcome::Found )
  {
    forwardNext( chat_id ); // Core has said why
    return;
  }

  ForwardedAttachmentOrigin origin;
  origin.senderId = it->current.forwardedFromSenderId;
  origin.senderName = it->current.forwardedFromSenderName;
  origin.fileName = source.fileName;
  origin.mimeType = source.mimeType;
  origin.expectedContentHash = source.contentHash;
  offerWithQuality( chat_id, source.path, origin, it->actionId, done );
}

void FileTransferController::endForwardTurnOf( const QUuid& message_id )
{
  if( message_id.isNull() )
    return;
  for( auto it = m_forwards.cbegin(); it != m_forwards.cend(); ++it )
  {
    if( it->awaitedMessageId == message_id )
    {
      forwardNext( it.key() );
      return;
    }
  }
}

void FileTransferController::offerReducedPhoto( VNumber chat_id, const QString& local_path, const SmartAttachmentQuality::Verdict& verdict, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const OfferDone& done )
{
  auto* watcher = new QFutureWatcher<QByteArray>( this );
  connect( watcher, &QFutureWatcher<QByteArray>::finished, this, [ this, watcher, chat_id, local_path, forwarded_from, action_id, done ]()
  {
    const QByteArray reduced = watcher->result();
    watcher->deleteLater();
    if( !reduced.isEmpty() )
      qCDebug( lcUi ) << qPrintable( objectName() ) << "offers" << qPrintable( LogText::path( local_path ) ) << "reduced for Bluetooth to chat id" << chat_id;
    offerCopyOrOriginal( chat_id, local_path, reduced, VaultKind::Reduced, forwarded_from, action_id, done );
  } );
  watcher->setFuture( QtConcurrent::run( &BluetoothPhotoReducer::reduce, local_path, verdict.longestSide, verdict.smallestSide, verdict.targetBytes ) );
}

void FileTransferController::offerConvertedPicture( VNumber chat_id, const QString& local_path, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const OfferDone& done )
{
  auto* watcher = new QFutureWatcher<QByteArray>( this );
  connect( watcher, &QFutureWatcher<QByteArray>::finished, this, [ this, watcher, chat_id, local_path, forwarded_from, action_id, done ]()
  {
    const QByteArray converted = watcher->result();
    watcher->deleteLater();
    if( !converted.isEmpty() )
      qCDebug( lcUi ) << qPrintable( objectName() ) << "offers" << qPrintable( LogText::path( local_path ) ) << "converted to WebP to chat id" << chat_id << "-- a recipient cannot read its type";
    offerCopyOrOriginal( chat_id, local_path, converted, VaultKind::Converted, forwarded_from, action_id, done );
  } );
  watcher->setFuture( QtConcurrent::run( &PictureConverter::toWebp, local_path ) );
}

void FileTransferController::offerCopyOrOriginal( VNumber chat_id, const QString& local_path, const QByteArray& made_bytes, VaultKind made_kind, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const OfferDone& done )
{
  if( made_bytes.isEmpty() )
  {
    m_coreClient.sendFile( chat_id, local_path, false, this, done, forwarded_from, action_id );
    return;
  }
  // The copy is another content, of its own type: only the original's name stays, with the copy's extension. Made
  // in memory, it goes into the vault, never to a file.
  const QString made_name = QFileInfo( forwarded_from && !forwarded_from->fileName.isEmpty() ? forwarded_from->fileName : local_path ).completeBaseName() + QLatin1String( ".webp" );
  std::optional<ForwardedAttachmentOrigin> copy_origin = forwarded_from;
  if( copy_origin )
  {
    copy_origin->fileName = made_name;
    copy_origin->mimeType.clear();
    copy_origin->expectedContentHash.clear();
  }
  thumbnailThenSend( made_bytes, [ this, chat_id, made_name, made_bytes, made_kind, done, copy_origin, action_id, local_path ]()
  {
    m_coreClient.sendCreatedFile( chat_id, made_name, made_bytes, made_kind, 0, QByteArray(), made_kind == VaultKind::Reduced, this, done, copy_origin, action_id, local_path );
  } );
}

void FileTransferController::thumbnailThenSend( const QByteArray& picture_bytes, const std::function<void()>& send )
{
  struct Made
  {
    QByteArray contentHash;
    QByteArray thumbnail;
  };
  auto* watcher = new QFutureWatcher<Made>( this );
  connect( watcher, &QFutureWatcher<Made>::finished, this, [ this, watcher, send ]()
  {
    const Made made = watcher->result();
    watcher->deleteLater();
    // Stored first: Core takes the two in order, so the bubble asking for it finds it.
    if( !made.thumbnail.isEmpty() )
      m_coreClient.storeAttachmentThumbnail( made.contentHash, made.thumbnail );
    else
      qCDebug( lcUi ) << qPrintable( objectName() ) << "could not make a thumbnail of a picture it made";
    send();
  } );
  watcher->setFuture( QtConcurrent::run( [ picture_bytes ]()
  {
    return Made{ QCryptographicHash::hash( picture_bytes, QCryptographicHash::Sha256 ), AttachmentThumbnailMaker::fromBytes( picture_bytes ) };
  } ) );
}

QString FileTransferController::chatRefusal( VNumber chat_id ) const
{
  if( chat_id == ID_DEFAULT_CHAT )
    return QStringLiteral( "defaultChat" );
  const Group group = m_coreClient.state().users().findGroup( chat_id );
  if( group.isValid() && ( !group.hasUser( ID_LOCAL_USER ) || group.usersId().size() < 2 ) )
    return QStringLiteral( "noRecipients" );
  return QString();
}

QString FileTransferController::dropRefusal( VNumber chat_id, const QList<QUrl>& urls ) const
{
  const QString where = chatRefusal( chat_id );
  if( !where.isEmpty() )
    return where;
  if( urls.isEmpty() )
    return QStringLiteral( "noFiles" );
  for( const QUrl& url : urls )
  {
    if( !url.isLocalFile() )
      return QStringLiteral( "notLocal" );
    if( QFileInfo( url.toLocalFile() ).isDir() )
      return QStringLiteral( "folder" );
  }
  // Some allowed: those wait in the strip, and the others are said.
  const bool every_one_refused = std::none_of( urls.cbegin(), urls.cend(), [ this ]( const QUrl& url ) { return allowsFileType( url.fileName() ); } );
  if( every_one_refused )
    return QStringLiteral( "fileType" );
  return QString();
}

QUrl FileTransferController::fileUrl( const QString& path )
{
  return PickedFile::urlOf( path );
}

QVariantList FileTransferController::stageableFiles( const QList<QUrl>& urls ) const
{
  const QMimeDatabase mime_database;
  QVariantList files;
  for( const QUrl& url : urls )
  {
    const QFileInfo file( url.toLocalFile() );
    if( !url.isLocalFile() || !file.isFile() || !allowsFileType( file.fileName() ) )
      continue;
    // A picture by its name and by its bytes: the strip draws it, and an SVG under a photo's name is a file.
    const QString mime_type = mime_database.mimeTypeForFile( file, QMimeDatabase::MatchExtension ).name();
    QImageReader reader( file.absoluteFilePath() );
    const bool picture = SafePictureReader::isAllowedMimeType( mime_type.toLatin1() ) && SafePictureReader::prepare( reader );
    files.append( QVariantMap{ { QStringLiteral( "path" ), file.absoluteFilePath() },
                               { QStringLiteral( "name" ), file.fileName() },
                               { QStringLiteral( "url" ), QUrl::fromLocalFile( file.absoluteFilePath() ).toString() },
                               { QStringLiteral( "picture" ), picture } } );
  }
  return files;
}

bool FileTransferController::allowsFileType( const QString& file_name ) const
{
  return m_coreClient.state().settings().fileTransferPolicy().allows( file_name );
}

QString FileTransferController::fileTypeRefusal( const QList<QUrl>& urls ) const
{
  for( const QUrl& url : urls )
  {
    if( !allowsFileType( url.fileName() ) )
      return fileTypeRefusalOf( url.fileName() );
  }
  return QString();
}

QString FileTransferController::pastedImageRefusal( VNumber chat_id ) const
{
  const QString where = chatRefusal( chat_id );
  if( !where.isEmpty() )
    return where;
  if( mp_screenshotTaker && mp_screenshotTaker->heldExtension().isEmpty() )
    return QStringLiteral( "blocked" );
  return QString();
}

void FileTransferController::setScreenshotTaker( ScreenshotTaker* taker )
{
  mp_screenshotTaker = taker;
  if( !taker )
    return;
  // Guarded: a test's taker may outlive this controller; without the rule every type is allowed, as without a list.
  taker->setFileTypeRule( [ controller = QPointer<FileTransferController>( this ) ]( const QString& file_name )
  {
    return !controller || controller->allowsFileType( file_name );
  } );
}

QString FileTransferController::fileTypeRefusalOf( const QString& file_name ) const
{
  return FileTransferPolicyWords::refusedHere( file_name ).translated();
}

QString FileTransferController::fileTypeRefusalThere( const QString& file_name, const QString& peer_name ) const
{
  return FileTransferPolicyWords::refusedThere( file_name, peer_name ).translated();
}

QString FileTransferController::allowedFileTypes() const
{
  const FileTransferPolicy& policy = m_coreClient.state().settings().fileTransferPolicy();
  if( !policy.restricted )
    return QString();
  QStringList types;
  for( const QString& extension : policy.extensions )
    types << extension.toUpper();
  if( policy.allowsNoExtension )
    //: Settings > Preferences, "Allowed file types": after the list, as one more of its items ("PDF, DOCX, files without an extension").
    types << tr( "files without an extension" );
  return types.join( QStringLiteral( ", " ) );
}

bool FileTransferController::fileTypesRestricted() const
{
  return m_coreClient.state().settings().fileTransferPolicy().restricted;
}

QStringList FileTransferController::pickerNameFilters() const
{
  const FileTransferPolicy& policy = m_coreClient.state().settings().fileTransferPolicy();
  if( !policy.restricted || policy.allowsNoExtension || policy.extensions.isEmpty() )
    return QStringList();
  // Both cases: a picker matches a pattern as the system's own file names do, case-sensitive on Linux.
  QStringList patterns;
  for( const QString& extension : policy.extensions )
    patterns << QStringLiteral( "*." ) + extension << QStringLiteral( "*." ) + extension.toUpper();
  //: The file picker's filter, followed by the patterns it shows: "Allowed file types (*.pdf *.docx)".
  return { tr( "Allowed file types" ) + QStringLiteral( " (" ) + patterns.join( QLatin1Char( ' ' ) ) + QLatin1Char( ')' ) };
}

void FileTransferController::sendVoiceMessage( VNumber chat_id, const QUuid& token, qint64 duration_ms, const QByteArray& waveform )
{
  const QString held_name = mp_voiceRecorder ? mp_voiceRecorder->heldName( token ) : QString();
  const QByteArray bytes = mp_voiceRecorder ? mp_voiceRecorder->takeHeld( token ) : QByteArray();
  if( held_name.isEmpty() )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no voice note held as" << token << "-- Core says it could not be sent"; // sendCreatedFile() tells the person
  m_coreClient.sendCreatedFile( chat_id, held_name.isEmpty() ? QStringLiteral( "voice.ogg" ) : held_name, bytes, VaultKind::Voice, duration_ms, waveform, false, this, []( const QUuid& ) {} );
}

bool FileTransferController::sendTextAsFile( VNumber chat_id, const QString& text )
{
  const QByteArray bytes = text.toUtf8();
  if( bytes.size() > c_maxCreatedTextBytes )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses to send" << bytes.size() << "bytes of text as a file -- over" << c_maxCreatedTextBytes;
    return false;
  }
  offerCreatedText( chat_id, createdTextFileName( QStringLiteral( "text" ), QStringLiteral( "txt" ) ), bytes, VaultKind::Text, QStringLiteral( "text" ) );
  return true;
}

bool FileTransferController::sendCodeAsFile( VNumber chat_id, const QString& code, const QString& language )
{
  const QByteArray bytes = ChatTextFormat::normalizedCode( code ).toUtf8();
  if( bytes.size() > c_maxCreatedTextBytes )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses to send" << bytes.size() << "bytes of code as a file -- over" << c_maxCreatedTextBytes;
    return false;
  }
  offerCreatedText( chat_id, createdTextFileName( QStringLiteral( "snippet" ), ChatTextFormat::fileExtensionFor( language ) ), bytes, VaultKind::Code, QStringLiteral( "code" ) );
  return true;
}

void FileTransferController::sendHeldScreenshot( VNumber chat_id, const QString& token )
{
  if( !mp_screenshotTaker )
    return;
  const QString name = mp_screenshotTaker->heldName( token );
  const QByteArray bytes = mp_screenshotTaker->takeHeld( token );
  if( bytes.isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no screenshot held as" << token << "-- nothing sent to chat id" << chat_id;
    return;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "sends a screenshot held in memory," << bytes.size() << "bytes, to chat id" << chat_id;
  thumbnailThenSend( bytes, [ this, chat_id, name, bytes ]()
  {
    m_coreClient.sendCreatedFile( chat_id, name, bytes, VaultKind::Screenshot, 0, QByteArray(), false, this, []( const QUuid& ) {} );
  } );
}

QString FileTransferController::createdTextFileName( const QString& stem, const QString& extension )
{
  return QStringLiteral( "%1-%2.%3" ).arg( stem, QDateTime::currentDateTime().toString( QStringLiteral( "yyyy-MM-dd_HH-mm-ss" ) ), extension );
}

void FileTransferController::acceptFileTransfer( const QUuid& message_id )
{
  m_coreClient.acceptFileTransfer( message_id );
}

void FileTransferController::rejectFileTransfer( const QUuid& message_id )
{
  m_coreClient.rejectFileTransfer( message_id );
}

void FileTransferController::pauseFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  m_coreClient.pauseFileTransfer( message_id, peer_uuid );
}

void FileTransferController::resumeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  m_coreClient.resumeFileTransfer( message_id, peer_uuid );
}

void FileTransferController::retryFileTransfer( const QUuid& message_id )
{
  m_coreClient.retryFileTransfer( message_id );
}

void FileTransferController::cancelFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  m_coreClient.cancelFileTransfer( message_id, peer_uuid );
}

void FileTransferController::offerCreatedText( VNumber chat_id, const QString& file_name, const QByteArray& bytes, VaultKind vault_kind, const QString& kind )
{
  m_coreClient.sendCreatedFile( chat_id, file_name, bytes, vault_kind, 0, QByteArray(), false, this, [ this, chat_id, kind ]( const QUuid& message_id )
  {
    emit sentAsFile( chat_id, kind, !message_id.isNull() );
  } );
}
