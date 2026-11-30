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

#include "BackupController.h"
#include "BackupTarget.h"
#include "CoreClient.h"
#include "FileReveal.h"
#include "Log.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>

BackupController::BackupController( CoreClient& core_client, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client ),
   m_showFile( &FileReveal::show )
{
  setObjectName( QStringLiteral( "BackupController" ) );
  connect( &m_coreClient, &CoreClient::backupExportProgress, this, &BackupController::onProgress );
  connect( &m_coreClient, &CoreClient::backupExportFinished, this, &BackupController::onFinished );
  setTarget( BackupTarget::defaultFolder() );
}

void BackupController::setClockForTest( std::function<QDateTime()> clock )
{
  m_clock = std::move( clock );
  setTarget( m_folder );
}

void BackupController::setFileShowerForTest( FileShower show_file )
{
  m_showFile = std::move( show_file );
}

QString BackupController::folderShown() const
{
  return QDir::toNativeSeparators( m_folder );
}

QUrl BackupController::folderUrl() const
{
  return QUrl::fromLocalFile( m_folder );
}

QString BackupController::fileName() const
{
  return QFileInfo( m_filePath ).fileName();
}

void BackupController::refresh()
{
  if( m_running )
    return;
  m_ended = false;
  m_succeeded = false;
  m_endSentence.clear();
  m_percent = -1;
  m_step = 0;
  emit stateChanged();
  setTarget( m_folder );
}

void BackupController::setFolder( const QUrl& folder_url )
{
  if( m_running || !folder_url.isLocalFile() )
    return;
  setTarget( folder_url.toLocalFile() );
}

void BackupController::setTarget( const QString& folder )
{
  m_folder = QDir::cleanPath( folder );
  m_filePath = BackupTarget::newFilePath( m_folder, m_clock ? m_clock() : QDateTime::currentDateTime() );
  emit targetChanged();
}

void BackupController::start( const QString& password )
{
  if( m_running )
    return;
  setTarget( m_folder ); // the moment it is made, and a file of that name may have appeared since the dialog opened
  if( m_filePath.isEmpty() )
  {
    m_ended = true;
    m_succeeded = false;
    //: %1 is a folder, as the system writes it.
    m_endSentence = tr( "The backup could not be saved in %1: choose another folder." ).arg( folderShown() );
    emit stateChanged();
    return;
  }
  m_writtenPath.clear();
  m_running = true;
  m_ended = false;
  m_succeeded = false;
  m_endSentence.clear();
  m_step = 0;
  m_percent = -1;
  emit stateChanged();
  m_coreClient.startBackupExport( m_filePath, password, this, [ this ]( bool started )
  {
    if( started )
      return;
    // Refused before anything began: an export already runs, or this run writes nothing into its data folder.
    m_running = false;
    m_ended = true;
    m_endSentence = tr( "The backup could not be made because of an unexpected error. Try again later; if it happens again, report the problem." );
    emit stateChanged();
  } );
}

void BackupController::cancel()
{
  if( m_running )
    m_coreClient.cancelBackupExport();
}

void BackupController::revealFile()
{
  if( m_ended && m_succeeded && !m_writtenPath.isEmpty() )
    (void)m_showFile( m_writtenPath );
}

void BackupController::onProgress( BackupExport::Step step, int percent )
{
  if( !m_running )
    return;
  m_step = step == BackupExport::Step::Writing ? 1 : 0;
  m_percent = percent;
  emit stateChanged();
}

void BackupController::onFinished( BackupExportResult result, qint64 needed_bytes )
{
  if( !m_running )
    return;
  m_running = false;
  m_ended = true;
  m_succeeded = result == BackupExportResult::Done;
  if( m_succeeded )
    m_writtenPath = m_filePath;
  switch( result )
  {
  case BackupExportResult::Done:
    //: %1 is the backup file's full path, as the system writes it.
    m_endSentence = tr( "The backup is saved in %1." ).arg( QDir::toNativeSeparators( m_writtenPath ) );
    break;
  case BackupExportResult::Cancelled:
    m_endSentence.clear();
    break;
  case BackupExportResult::NotEnoughSpace:
    //: %1 is an amount of disk space, such as "3.2 GB".
    m_endSentence = tr( "There is not enough free space: %1 are needed." ).arg( QLocale().formattedDataSize( needed_bytes ) );
    break;
  case BackupExportResult::WriteFailed:
    //: %1 is a folder, as the system writes it.
    m_endSentence = tr( "The backup could not be saved in %1: choose another folder." ).arg( folderShown() );
    break;
  case BackupExportResult::CopyFailed:
    m_endSentence = tr( "The backup could not be made because of an unexpected error. Try again later; if it happens again, report the problem." );
    break;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the export ended:" << int( result );
  emit stateChanged();
  if( result == BackupExportResult::Cancelled )
    emit cancelled();
}
