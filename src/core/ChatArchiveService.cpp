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

#include "ChatArchiveService.h"
#include "DatabaseCache.h"
#include "DatabaseTaskRunner.h"
#include "Log.h"
#include "LogText.h"
#include "ThreadHandOff.h"

#include <QMetaObject>

ChatArchiveService::ChatArchiveService( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "ChatArchiveService" ) );
  qRegisterMetaType<ChatArchive>();
  qRegisterMetaType<ChatArchiveContent>();
  qRegisterMetaType<ChatArchiveImportResult>();
  qRegisterMetaType<QList<ChatArchive>>();
}

void ChatArchiveService::setTaskRunner( DatabaseTaskRunner* task_runner ) noexcept
{
  mp_taskRunner = task_runner;
  if( !mp_taskRunner )
    m_loaded = false;
}

ChatArchive ChatArchiveService::archive( const QUuid& archive_id ) const
{
  for( const ChatArchive& archive : m_archives )
  {
    if( archive.id == archive_id )
      return archive;
  }
  return ChatArchive();
}

void ChatArchiveService::refresh()
{
  if( !mp_taskRunner )
    return;

  DatabaseTaskRunner* task_runner = mp_taskRunner;
  QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ this, task_runner ]()
  {
    // Runs on the database thread from here on.
    QList<ChatArchive> archives;
    task_runner->executeCacheTask( [ &archives ]( DatabaseCache* cache_db ) { archives = cache_db->loadChatArchives(); } );
    QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this, archives ]() { onListLoaded( archives ); } ), Qt::QueuedConnection );
  } ), Qt::QueuedConnection );
}

void ChatArchiveService::loadContent( const QUuid& archive_id )
{
  if( !mp_taskRunner )
  {
    emit contentLoaded( archive_id, ChatArchiveContent(), {}, false );
    return;
  }

  DatabaseTaskRunner* task_runner = mp_taskRunner;
  QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ this, task_runner, archive_id ]()
  {
    ChatArchiveContent content;
    QHash<QByteArray, QByteArray> thumbnails;
    bool ok = false;
    task_runner->executeCacheTask( [ &content, &thumbnails, &ok, &archive_id ]( DatabaseCache* cache_db )
    {
      content = cache_db->loadChatArchiveContent( archive_id, &ok );
      if( ok )
        thumbnails = cache_db->loadChatArchiveThumbnails( archive_id );
    } );
    QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this, archive_id, content, thumbnails, ok ]()
    {
      emit contentLoaded( archive_id, content, thumbnails, ok );
    } ), Qt::QueuedConnection );
  } ), Qt::QueuedConnection );
}

void ChatArchiveService::remove( const QUuid& archive_id )
{
  if( !mp_taskRunner )
  {
    emit removed( archive_id, false );
    return;
  }

  DatabaseTaskRunner* task_runner = mp_taskRunner;
  QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ this, task_runner, archive_id ]()
  {
    bool ok = false;
    QList<ChatArchive> archives;
    task_runner->executeCacheTask( [ &ok, &archives, &archive_id ]( DatabaseCache* cache_db )
    {
      DeleteMeasure measure = cache_db->beginDelete( DeleteTaskLog::Kind::Archive );
      ok = cache_db->removeChatArchive( archive_id );
      if( ok )
        (void)measure.finish( 1 ); // the archive's pages, given back by the task that freed them
      archives = cache_db->loadChatArchives();
    } );
    QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this, archive_id, ok, archives ]() { onRemoved( archive_id, ok, archives ); } ), Qt::QueuedConnection );
  } ), Qt::QueuedConnection );
}

void ChatArchiveService::store( const QList<ChatArchiveImportItem>& items, const ChatArchiveImportResult& result )
{
  if( !mp_taskRunner )
  {
    ChatArchiveImportResult not_stored = result;
    not_stored.declined += items.size();
    reportImport( not_stored );
    return;
  }

  DatabaseTaskRunner* task_runner = mp_taskRunner;
  QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ this, task_runner, items, result ]()
  {
    ChatArchiveImportResult stored = result;
    QList<ChatArchive> archives;
    task_runner->executeCacheTask( [ &stored, &archives, &items ]( DatabaseCache* cache_db )
    {
      for( const ChatArchiveImportItem& item : items )
      {
        switch( cache_db->saveChatArchive( item ) )
        {
        case DatabaseCache::ArchiveSaveOutcome::Stored:
          ++stored.added;
          break;
        case DatabaseCache::ArchiveSaveOutcome::AlreadyHere:
          ++stored.alreadyHere;
          break;
        case DatabaseCache::ArchiveSaveOutcome::Declined:
        case DatabaseCache::ArchiveSaveOutcome::Failed:
          ++stored.declined;
          break;
        }
      }
      archives = cache_db->loadChatArchives();
    } );
    QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this, stored, archives ]() { onStored( stored, archives ); } ), Qt::QueuedConnection );
  } ), Qt::QueuedConnection );
}

void ChatArchiveService::relinkUser( const QUuid& from_user_uuid, const QUuid& to_user_uuid )
{
  if( !mp_taskRunner )
    return;

  DatabaseTaskRunner* task_runner = mp_taskRunner;
  QMetaObject::invokeMethod( task_runner, ThreadHandOff::wrap( [ this, task_runner, from_user_uuid, to_user_uuid ]()
  {
    int moved = 0;
    QList<ChatArchive> archives;
    task_runner->executeCacheTask( [ &moved, &archives, &from_user_uuid, &to_user_uuid ]( DatabaseCache* cache_db )
    {
      moved = cache_db->relinkUserChatArchives( from_user_uuid, to_user_uuid );
      if( moved > 0 )
        archives = cache_db->loadChatArchives();
    } );
    if( moved <= 0 )
      return; // nothing linked to the user: the list is as it was
    QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this, moved, archives ]()
    {
      qCDebug( lcDatabase ) << qPrintable( objectName() ) << moved << "archive(s) moved with their chat";
      onListLoaded( archives );
    } ), Qt::QueuedConnection );
  } ), Qt::QueuedConnection );
}

void ChatArchiveService::reportImport( const ChatArchiveImportResult& result )
{
  qCDebug( lcDatabase ) << qPrintable( objectName() ) << "import of" << qPrintable( LogText::ownPath( result.sourceFilePath ) ) << "finished: added" << result.added
                        << "already here" << result.alreadyHere << "declined" << result.declined << "error" << result.error;
  emit importFinished( result );
}

void ChatArchiveService::onListLoaded( const QList<ChatArchive>& archives )
{
  m_archives = archives;
  m_loaded = true;
  emit archivesChanged();
}

void ChatArchiveService::onRemoved( const QUuid& archive_id, bool ok, const QList<ChatArchive>& archives )
{
  if( !ok )
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "could not delete the archive" << qPrintable( archive_id.toString( QUuid::WithoutBraces ) );
  onListLoaded( archives );
  emit removed( archive_id, ok );
}

void ChatArchiveService::onStored( const ChatArchiveImportResult& result, const QList<ChatArchive>& archives )
{
  onListLoaded( archives );
  reportImport( result );
}
