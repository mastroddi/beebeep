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


#include "VaultImageResponse.h"
#include "CoreClient.h"
#include "Log.h"
#include "SafePictureReader.h"

#include <QBuffer>
#include <QImageReader>
#include <QMutex>
#include <QMutexLocker>
#include <QQuickTextureFactory>
#include <QSet>
#include <QtConcurrent/QtConcurrentRun>

namespace
{

/** @brief Whether message_uuid is refused for the first time in this run: what keeps a grid's repaints from repeating one log line. */
bool isFirstRefusal( const QUuid& message_uuid )
{
  static QMutex mutex;
  static QSet<QUuid> refused;
  const QMutexLocker lock( &mutex );
  if( refused.contains( message_uuid ) )
    return false;
  refused.insert( message_uuid );
  return true;
}

} // anonymous namespace

VaultImageResponse::VaultImageResponse( CoreClient& client, const QUuid& message_uuid, const QSize& requested_size )
 : QQuickImageResponse(),
   m_client( client ),
   m_messageUuid( message_uuid ),
   m_requestedSize( requested_size )
{
  setObjectName( QStringLiteral( "VaultImageResponse" ) );
  if( m_messageUuid.isNull() )
  {
    // Ended once the engine has connected to finished(), never inside requestImageResponse().
    QMetaObject::invokeMethod( this, [ this ]() { refuse( QStringLiteral( "not a message" ) ); }, Qt::QueuedConnection );
    return;
  }
  // The answer comes on this object's thread; one destroyed meanwhile is never called.
  connect( &m_client, &CoreClient::vaultAttachmentReady, this, &VaultImageResponse::onVaultAttachmentReady, Qt::QueuedConnection );
  m_client.requestVaultAttachment( m_messageUuid );
}

QQuickTextureFactory* VaultImageResponse::textureFactory() const
{
  return m_image.isNull() ? nullptr : QQuickTextureFactory::textureFactoryForImage( m_image );
}

QString VaultImageResponse::errorString() const
{
  return m_errorString;
}

void VaultImageResponse::cancel()
{
  Stage waiting = Stage::Waiting;
  if( !m_stage.compare_exchange_strong( waiting, Stage::Done ) )
    return; // decoding: it says finished() itself; or done already
  disconnect( &m_client, nullptr, this, nullptr );
  m_errorString = QStringLiteral( "cancelled" );
  emit finished();
}

void VaultImageResponse::onVaultAttachmentReady( const QUuid& message_uuid, VaultKind kind, const QByteArray& bytes, bool ok )
{
  if( message_uuid != m_messageUuid )
    return;
  if( !ok )
  {
    refuse( QStringLiteral( "nothing of it in the vault" ) );
    return;
  }
  if( kind != VaultKind::Screenshot )
  {
    refuse( QStringLiteral( "not a screenshot" ) );
    return;
  }
  Stage waiting = Stage::Waiting;
  if( !m_stage.compare_exchange_strong( waiting, Stage::Decoding ) )
    return; // cancelled meanwhile
  disconnect( &m_client, nullptr, this, nullptr );
  // The future is not kept: decode() ends the response, which lives until then.
  ( void )QtConcurrent::run( [ this, bytes ]() { decode( bytes ); } );
}

void VaultImageResponse::refuse( const QString& why )
{
  Stage waiting = Stage::Waiting;
  if( !m_stage.compare_exchange_strong( waiting, Stage::Done ) )
    return;
  disconnect( &m_client, nullptr, this, nullptr );
  if( isFirstRefusal( m_messageUuid ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "shows no picture of message" << m_messageUuid << "--" << qPrintable( why );
  m_errorString = why;
  emit finished();
}

void VaultImageResponse::decode( const QByteArray& bytes )
{
  QBuffer buffer;
  buffer.setData( bytes );
  buffer.open( QIODevice::ReadOnly );
  QImageReader reader( &buffer );
  SafePictureReader::prepare( reader );
  reader.setAutoTransform( true );
  const QSize full_size = reader.size();
  // As an Image's sourceSize: one side given (the other 0) scales by that side alone; never larger than the picture.
  int width = m_requestedSize.width() > 0 ? m_requestedSize.width() : 0;
  int height = m_requestedSize.height() > 0 ? m_requestedSize.height() : 0;
  if( full_size.isValid() && !full_size.isEmpty() && ( width > 0 || height > 0 ) )
  {
    if( width <= 0 )
      width = full_size.width();
    if( height <= 0 )
      height = full_size.height();
    const QSize scaled = full_size.scaled( QSize( width, height ), Qt::KeepAspectRatio );
    if( scaled.width() < full_size.width() && !scaled.isEmpty() )
      reader.setScaledSize( scaled );
  }
  m_image = reader.read();
  if( m_image.isNull() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not decode the screenshot of message" << m_messageUuid << ":" << reader.errorString();
    m_errorString = QStringLiteral( "not a picture" );
  }
  m_stage.store( Stage::Done );
  emit finished();
}
