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

#include "BackupExport.h"
#include "BackupCopies.h"
#include "BackupEntryKind.h"
#include "BackupFileFormat.h"
#include "BackupFileWriter.h"
#include "BackupInfoPayload.h"
#include "BackupSecretsPayload.h"
#include "BackupSettingsPayload.h"
#include "DiskSpace.h"
#include "DiskSync.h"
#include "Log.h"
#include "LogText.h"
#include "SecretBytes.h"

#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QSaveFile>
#include <QStorageInfo>
#include <QThread>

namespace
{

/** What a sealed chunk adds: its tag. */
constexpr qint64 c_sealOverheadPerChunk = 16;
/** The header, the entries' headers, Info and the End, generously. */
constexpr qint64 c_fileOverhead = 64 * 1024;

/** The bytes of path and of its -wal beside it; 0 for what does not exist. */
qint64 sizeWithJournal( const QString& path )
{
  if( path.isEmpty() )
    return 0;
  return QFileInfo( path ).size() + QFileInfo( path + QStringLiteral( "-wal" ) ).size();
}

/** The root of the volume holding path, or of its folder when path does not exist yet. */
QString volumeOf( const QString& path )
{
  const QFileInfo info( path );
  return QStorageInfo( info.exists() ? path : info.absolutePath() ).rootPath();
}

} // anonymous namespace

/** One entry the writing thread streams. */
struct StreamedEntry
{
  BackupEntryKind kind;
  QString path;      /**< A file to stream, or empty for bytes. */
  QByteArray bytes;  /**< The content when path is empty; wiped once written. */
  bool removeAfter;  /**< A copy: deleted once its entry is written. */
};

struct BackupExport::Shared
{
  std::atomic<bool> cancelled{ false };
  std::atomic<int> result{ int( BackupExportResult::WriteFailed ) };
};

BackupExport::BackupExport( QObject* parent ) :
    QObject( parent ),
    m_freeSpace( &DiskSpace::availableBytes )
{
  setObjectName( QStringLiteral( "BackupExport" ) );
}

BackupExport::~BackupExport()
{
  stopAndWait();
}

void BackupExport::setDatabaseCopy( DatabaseCopy copy )
{
  m_databaseCopy = std::move( copy );
}

void BackupExport::setLegacyCopy( LegacyCopy copy )
{
  m_legacyCopy = std::move( copy );
}

void BackupExport::setTakeKeys( TakeKeys take )
{
  m_takeKeys = std::move( take );
}

void BackupExport::setFreeSpace( FreeSpace free_space )
{
  m_freeSpace = std::move( free_space );
}

bool BackupExport::start( Request&& request )
{
  if( m_running || !m_databaseCopy || !m_takeKeys || request.dataFolderReadOnly )
  {
    qCDebug( lcDatabase ) << qPrintable( objectName() ) << "refused:" << ( m_running ? "one already runs" : request.dataFolderReadOnly ? "the data folder is read-only for this run" : "not wired" );
    SecretBytes::wipe( request.password );
    request.password.clear();
    return false;
  }

  m_running = true;
  m_request = std::move( request );
  mp_shared = std::make_shared<Shared>();
  m_cacheCopied = false;
  m_legacyCopied = false;

  if( !BackupCopies::make( m_request.dataFolder ) )
  {
    finish( BackupExportResult::CopyFailed );
    return true;
  }

  // The copies on the data folder's volume, keeping its own floor; the file on the target's; both when one volume.
  qint64 databases = 0;
  for( const QString& path : m_request.liveDatabases )
    databases += sizeWithJournal( path );
  const qint64 copies_need = databases + DiskSpace::c_minimumFreeBytes;
  const qint64 target_need = neededOnTarget();
  const QString data_volume = volumeOf( m_request.dataFolder );
  const QString target_volume = volumeOf( m_request.targetPath );
  const bool one_volume = !data_volume.isEmpty() && data_volume == target_volume;
  const qint64 data_free = m_freeSpace( m_request.dataFolder );
  const qint64 target_free = m_freeSpace( QFileInfo( m_request.targetPath ).absolutePath() );
  const qint64 data_need = one_volume ? copies_need + target_need : copies_need;
  if( data_free >= 0 && data_free < data_need )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "refused: the data folder's volume has" << data_free << "bytes free," << data_need << "needed";
    finish( BackupExportResult::NotEnoughSpace, data_need );
    return true;
  }
  if( !one_volume && target_free >= 0 && target_free < target_need )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "refused: the target's volume has" << target_free << "bytes free," << target_need << "needed";
    finish( BackupExportResult::NotEnoughSpace, target_need );
    return true;
  }

  emit progress( Step::Copying, -1 );
  const QPointer<BackupExport> self( this );
  const quint64 generation = m_generation;
  m_databaseCopy( BackupCopies::copyPath( m_request.dataFolder, BackupFileFormat::entryName( BackupEntryKind::MainDatabase ) ),
                  BackupCopies::copyPath( m_request.dataFolder, BackupFileFormat::entryName( BackupEntryKind::CacheDatabase ) ),
                  [ self, generation ]( bool copied, bool cache_copied )
  {
    QMetaObject::invokeMethod( self.data(), [ self, generation, copied, cache_copied ]()
    {
      if( self && self->m_generation == generation )
        self->onDatabasesCopied( copied, cache_copied );
    }, Qt::QueuedConnection );
  } );
  return true;
}

qint64 BackupExport::neededOnTarget() const
{
  qint64 content = 0;
  for( const QString& path : m_request.liveDatabases )
    content += sizeWithJournal( path );
  content += sizeWithJournal( m_request.avatarPath );
  const qint64 chunks = content / BackupFileFormat::c_chunkBytes + 1 + m_request.liveDatabases.size() + 4;
  return content + chunks * c_sealOverheadPerChunk + c_fileOverhead;
}

void BackupExport::onDatabasesCopied( bool copied, bool cache_copied )
{
  if( !copied )
  {
    finish( BackupExportResult::CopyFailed );
    return;
  }
  m_cacheCopied = cache_copied;
  if( mp_shared->cancelled )
  {
    finish( BackupExportResult::Cancelled );
    return;
  }
  if( !m_legacyCopy )
  {
    onLegacyCopied( false );
    return;
  }

  const QPointer<BackupExport> self( this );
  const quint64 generation = m_generation;
  m_legacyCopy( BackupCopies::copyPath( m_request.dataFolder, BackupFileFormat::entryName( BackupEntryKind::LegacyDatabase ) ), [ self, generation ]( bool legacy_copied )
  {
    QMetaObject::invokeMethod( self.data(), [ self, generation, legacy_copied ]()
    {
      if( self && self->m_generation == generation )
        self->onLegacyCopied( legacy_copied );
    }, Qt::QueuedConnection );
  } );
}

void BackupExport::onLegacyCopied( bool copied )
{
  m_legacyCopied = copied;
  if( mp_shared->cancelled )
  {
    finish( BackupExportResult::Cancelled );
    return;
  }

  // After the copies, never before: they are the moment.
  QVariantMap settings;
  QMap<QString, QByteArray> secrets;
  if( !m_takeKeys( &settings, &secrets ) )
  {
    for( auto it = secrets.begin(); it != secrets.end(); ++it )
      SecretBytes::wipe( it.value() );
    finish( BackupExportResult::CopyFailed );
    return;
  }
  const BackupSettingsPayload settings_payload( settings );
  if( settings_payload.droppedCount() > 0 )
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "leaves out" << settings_payload.droppedCount() << "setting(s) of a type a backup does not carry";
  QByteArray secrets_bytes;
  {
    const BackupSecretsPayload secrets_payload( secrets );
    for( auto it = secrets.begin(); it != secrets.end(); ++it )
      SecretBytes::wipe( it.value() );
    secrets_bytes = secrets_payload.toByteArray();
  }

  QList<StreamedEntry> entries;
  const auto copy_of = [ this ]( BackupEntryKind kind ) { return BackupCopies::copyPath( m_request.dataFolder, BackupFileFormat::entryName( kind ) ); };
  entries.append( { BackupEntryKind::MainDatabase, copy_of( BackupEntryKind::MainDatabase ), QByteArray(), true } );
  if( m_cacheCopied )
    entries.append( { BackupEntryKind::CacheDatabase, copy_of( BackupEntryKind::CacheDatabase ), QByteArray(), true } );
  if( m_legacyCopied )
    entries.append( { BackupEntryKind::LegacyDatabase, copy_of( BackupEntryKind::LegacyDatabase ), QByteArray(), true } );
  if( !m_request.avatarPath.isEmpty() && QFileInfo( m_request.avatarPath ).isFile() )
    entries.append( { BackupEntryKind::Avatar, m_request.avatarPath, QByteArray(), false } );
  entries.append( { BackupEntryKind::Settings, QString(), settings_payload.toByteArray(), false } );
  entries.append( { BackupEntryKind::Secrets, QString(), std::move( secrets_bytes ), false } ); // wiped by the writing thread once written

  qint64 total = 0;
  for( const StreamedEntry& entry : entries )
    total += entry.path.isEmpty() ? entry.bytes.size() : QFileInfo( entry.path ).size();

  const std::shared_ptr<Shared> shared = mp_shared;
  const QString target = m_request.targetPath;
  QString password = std::move( m_request.password );
  const BackupInfoPayload info( m_request.createdUtcSeconds, m_request.applicationVersion );

  emit progress( Step::Writing, 0 );
  mp_writer = QThread::create( [ this, shared, target, password = std::move( password ), info, entries = std::move( entries ), total ]() mutable
  {
    QSaveFile file( target );
    file.setDirectWriteFallback( false );
    // **The owner's alone, before open()**: an unsealed file holds every key in clear, and a new file would take the
    // umask's group and others (0644), a replaced one what it allowed. On Windows the file takes its folder's ACL.
    file.setPermissions( QFileDevice::ReadOwner | QFileDevice::WriteOwner );
    bool good = file.open( QIODevice::WriteOnly );
    BackupFileWriter writer( &file );
    good = good && writer.begin( password, info );
    SecretBytes::wipe( password );
    password.clear();
    qint64 written = 0;
    int last_percent = 0;
    const auto report = [ & ]()
    {
      const int percent = total > 0 ? int( written * 100 / total ) : 100;
      if( percent != last_percent )
      {
        last_percent = percent;
        emit progress( Step::Writing, percent );
      }
    };
    for( StreamedEntry& entry : entries )
    {
      if( !good || shared->cancelled )
        break;
      if( entry.path.isEmpty() )
      {
        good = writer.beginEntry( entry.kind, quint64( entry.bytes.size() ) ) && writer.write( entry.bytes ) && writer.endEntry();
        written += entry.bytes.size();
        SecretBytes::wipe( entry.bytes );
        report();
        continue;
      }
      QFile source( entry.path );
      good = source.open( QIODevice::ReadOnly ) && writer.beginEntry( entry.kind, quint64( source.size() ) );
      while( good && !source.atEnd() && !shared->cancelled )
      {
        const QByteArray chunk = source.read( BackupFileFormat::c_chunkBytes );
        good = !chunk.isEmpty() && writer.write( chunk );
        written += chunk.size();
        report();
      }
      good = good && !shared->cancelled && writer.endEntry();
      source.close();
      if( entry.removeAfter )
        QFile::remove( entry.path );
    }
    for( StreamedEntry& entry : entries )
      SecretBytes::wipe( entry.bytes );

    if( shared->cancelled )
    {
      file.cancelWriting();
      shared->result = int( BackupExportResult::Cancelled );
      return;
    }
    if( good && writer.finish() && file.commit() )
    {
      // The file's bytes are synced by its commit; its name too, or a power cut after "Done" could take the backup.
      if( !DiskSync::folder( QFileInfo( target ).absolutePath() ) )
        qCWarning( lcDatabase ) << "BackupExport cannot sync the folder of" << LogText::ownPath( target ) << "to the disk";
      shared->result = int( BackupExportResult::Done );
      return;
    }
    file.cancelWriting();
    shared->result = int( BackupExportResult::WriteFailed );
  } );
  connect( mp_writer, &QThread::finished, this, &BackupExport::onWritten );
  mp_writer->setObjectName( QStringLiteral( "BackupExportWriter" ) );
  mp_writer->start();
}

void BackupExport::onWritten()
{
  if( !m_running || mp_shared == nullptr )
    return;
  const BackupExportResult result = BackupExportResult( mp_shared->result.load() );
  if( result == BackupExportResult::WriteFailed )
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "could not write" << qPrintable( LogText::ownPath( m_request.targetPath ) );
  finish( result );
}

void BackupExport::cancel() noexcept
{
  if( mp_shared != nullptr )
    mp_shared->cancelled = true;
}

void BackupExport::stopAndWait()
{
  if( !m_running )
    return;
  cancel();
  if( mp_writer != nullptr )
  {
    mp_writer->disconnect( this );
    mp_writer->wait();
  }
  ++m_generation; // a copy still posted calls back into nothing
  m_running = false;
  delete mp_writer;
  mp_writer = nullptr;
  SecretBytes::wipe( m_request.password );
  m_request.password.clear();
  mp_shared.reset();
  qCDebug( lcDatabase ) << qPrintable( objectName() ) << "stopped by the teardown; what a copy still under way leaves, the next start sweeps";
}

void BackupExport::finish( BackupExportResult result, qint64 needed_bytes )
{
  if( mp_writer != nullptr )
  {
    mp_writer->wait();
    delete mp_writer;
    mp_writer = nullptr;
  }
  ++m_generation;
  m_running = false;
  SecretBytes::wipe( m_request.password );
  m_request.password.clear();
  mp_shared.reset();
  if( !BackupCopies::sweep( m_request.dataFolder ) )
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "left copies behind: the next start removes them";
  qCDebug( lcDatabase ) << qPrintable( objectName() ) << "ended:" << int( result );
  emit finished( result, needed_bytes );
}
