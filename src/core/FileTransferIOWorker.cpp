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

#include "FileTransferIOWorker.h"
#include "ChatMessageAttachment.h"
#include "FileTransferDestination.h"

#include "Log.h"
#include "LogText.h"
#include "SendSourceCheck.h"

#include <QBuffer>
#include <QFile>

#include <algorithm>

FileTransferIOWorker::FileTransferIOWorker( QObject* parent )
  : QObject( parent )
{
  setObjectName( "FileTransferIOWorker" );
}

FileTransferIOWorker::~FileTransferIOWorker()
{
  qDeleteAll( m_sendDevices );
  qDeleteAll( m_receiveFiles );
}

void FileTransferIOWorker::openSendFile( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, FileSizeType size, qint64 modified_msecs )
{
  const SendKey key( message_id, peer_uuid );
  dropSendDevice( key ); // replaces any leftover handle for the same session -- see this method's own doc comment

  if( modified_msecs != 0 )
  {
    const SendSourceCheck::Verdict verdict = SendSourceCheck::verdict( local_path, size, modified_msecs );
    if( verdict == SendSourceCheck::Verdict::Changed )
    {
      emit sendSourceChanged( message_id, peer_uuid );
      return;
    }
    if( verdict == SendSourceCheck::Verdict::Missing )
    {
      emit sendFileOpenFailed( message_id, peer_uuid, QStringLiteral( "the file is no longer there" ) );
      return;
    }
  }

  auto* file = new QFile( local_path );
  if( !file->open( QIODevice::ReadOnly ) )
  {
    const QString error_message = file->errorString();
    delete file;
    emit sendFileOpenFailed( message_id, peer_uuid, error_message );
    return;
  }

  m_sendDevices.insert( key, file );
  if( modified_msecs != 0 )
    m_sendSources.insert( key, SendSource{ local_path, size, modified_msecs } );
}

void FileTransferIOWorker::openSendBytes( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& content_hash, const QByteArray& bytes )
{
  const SendKey key( message_id, peer_uuid );
  // Held first: a replaced buffer over the same bytes must not let them go in between.
  ++m_sendBytesHolds[ content_hash ];
  dropSendDevice( key );

  auto* buffer = new QBuffer();
  buffer->setData( bytes );
  buffer->open( QIODevice::ReadOnly );
  m_sendDevices.insert( key, buffer );
  m_sendBytesHashes.insert( key, content_hash );
}

void FileTransferIOWorker::closeSendFile( const QUuid& message_id, const QUuid& peer_uuid )
{
  dropSendDevice( SendKey( message_id, peer_uuid ) );
}

void FileTransferIOWorker::dropSendDevice( const SendKey& key )
{
  delete m_sendDevices.take( key );
  m_sendSources.remove( key );
  const auto hash_it = m_sendBytesHashes.constFind( key );
  if( hash_it == m_sendBytesHashes.constEnd() )
    return;
  const QByteArray content_hash = hash_it.value();
  m_sendBytesHashes.erase( hash_it );
  const auto hold_it = m_sendBytesHolds.find( content_hash );
  if( hold_it == m_sendBytesHolds.end() || --hold_it.value() > 0 )
    return;
  m_sendBytesHolds.erase( hold_it );
  emit sendBytesReleased( content_hash );
}

void FileTransferIOWorker::readChunk( const QUuid& message_id, const QUuid& peer_uuid, FileSizeType offset, qint64 size )
{
  const SendKey key( message_id, peer_uuid );
  QIODevice* device = m_sendDevices.value( key, nullptr );
  if( device == nullptr )
  {
    emit chunkReadCompleted( message_id, peer_uuid, offset, QByteArray(), false );
    return;
  }

  // Once more before the last bytes leave: an edit during the stream
  // would end in a file that matches neither version.
  if( const auto source = m_sendSources.constFind( key ); source != m_sendSources.constEnd() && offset + size >= source->size
      && SendSourceCheck::verdict( source->path, source->size, source->modifiedMsecs ) != SendSourceCheck::Verdict::Same )
  {
    dropSendDevice( key );
    emit sendSourceChanged( message_id, peer_uuid );
    return;
  }

  device->seek( offset );
  const QByteArray data = device->read( size );
  emit chunkReadCompleted( message_id, peer_uuid, offset, data, data.size() == size );
}

void FileTransferIOWorker::openReceiveFile( const QUuid& message_id, const QString& local_path )
{
  delete m_receiveFiles.take( message_id ); // replaces any leftover handle for the same message id

  auto* file = new QFile( local_path );
  if( !file->open( QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Unbuffered ) ) // see writeChunk()'s doc: nothing reported written stays in this process
  {
    const QString error_message = file->errorString();
    delete file;
    emit receiveFileOpenFailed( message_id, error_message );
    return;
  }

  m_receiveFiles.insert( message_id, file );
}

void FileTransferIOWorker::openReceiveFileForResume( const QUuid& message_id, const QString& local_path, FileSizeType truncate_to_offset )
{
  delete m_receiveFiles.take( message_id );

  auto* file = new QFile( local_path );
  if( !file->open( QIODevice::ReadWrite | QIODevice::Unbuffered ) ) // unbuffered, as openReceiveFile()
  {
    const QString error_message = file->errorString();
    delete file;
    emit receiveFileOpenFailed( message_id, error_message );
    return;
  }

  // Never past the bytes on disk: a resize up to the checkpoint would pad a short file with zeros.
  const FileSizeType offset = std::min( truncate_to_offset, static_cast<FileSizeType>( file->size() ) );
  if( !file->resize( offset ) )
  {
    const QString error_message = file->errorString();
    delete file;
    emit receiveFileOpenFailed( message_id, error_message );
    return;
  }

  m_receiveFiles.insert( message_id, file );
  emit receiveFileOpenedForResume( message_id, offset );
}

void FileTransferIOWorker::openReceiveBuffer( const QUuid& message_id, FileSizeType size )
{
  closeReceiveFile( message_id );
  if( size < 0 || size > ChatMessageAttachment::c_maxVoiceMessageBytes )
  {
    emit receiveFileOpenFailed( message_id, QStringLiteral( "a note of %1 bytes is not held in memory" ).arg( size ) );
    return;
  }
  m_receiveBuffers.insert( message_id, QByteArray( static_cast<qsizetype>( size ), '\0' ) );
}

void FileTransferIOWorker::takeReceiveBuffer( const QUuid& message_id )
{
  emit receiveBufferTaken( message_id, m_receiveBuffers.take( message_id ) );
}

void FileTransferIOWorker::closeReceiveFile( const QUuid& message_id )
{
  m_receiveBuffers.remove( message_id ); // what was received in memory goes with it
  QFile* file = m_receiveFiles.take( message_id );
  if( file == nullptr )
    return;

  file->close();
  delete file;
}

void FileTransferIOWorker::discardReceiveFile( const QUuid& message_id, const QString& local_path )
{
  closeReceiveFile( message_id );
  if( !FileTransferDestination::isPartialPath( local_path ) )
  {
    if( !local_path.isEmpty() )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "not removing" << qPrintable( LogText::path( local_path ) ) << "-- not a partial this side wrote";
    return;
  }
  if( QFile::exists( local_path ) && !QFile::remove( local_path ) )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "could not remove the failed download" << qPrintable( LogText::path( local_path ) );
}

void FileTransferIOWorker::writeChunk( const QUuid& message_id, FileSizeType offset, const QByteArray& data, bool is_last )
{
  if( const auto buffer = m_receiveBuffers.find( message_id ); buffer != m_receiveBuffers.end() )
  {
    // At its place, past a gap too; never past the size it was opened at.
    const bool fits = offset >= 0 && offset + data.size() <= buffer.value().size();
    if( fits )
      std::copy( data.cbegin(), data.cend(), buffer.value().begin() + static_cast<qsizetype>( offset ) );
    else
      qCWarning( lcCore ) << qPrintable( objectName() ) << "a chunk at" << offset << "of" << data.size() << "bytes is past the" << buffer.value().size() << "bytes of message" << message_id;
    emit chunkWriteCompleted( message_id, offset, fits ? data.size() : 0, fits, is_last );
    return;
  }

  QFile* file = m_receiveFiles.value( message_id, nullptr );
  if( file == nullptr )
  {
    emit chunkWriteCompleted( message_id, offset, 0, false, is_last );
    return;
  }

  const bool ok = file->seek( offset ) && file->write( data ) == data.size();
  emit chunkWriteCompleted( message_id, offset, ok ? data.size() : 0, ok, is_last );
}
