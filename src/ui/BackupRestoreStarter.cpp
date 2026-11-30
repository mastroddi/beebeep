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


#include "BackupRestoreStarter.h"
#include "BackupController.h"
#include "BackupFileFailure.h"
#include "BackupFileReader.h"
#include "BackupRestoreController.h"
#include "BackupRestoreResult.h"
#include "CommandLineOptions.h"
#include "CoreClient.h"
#include "DatabaseOpenFailure.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

BackupRestoreStarter::BackupRestoreStarter( CoreClient& core_client, const BackupController& backup_controller, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client ),
   m_backupController( backup_controller )
{
  setObjectName( QStringLiteral( "BackupRestoreStarter" ) );
  connect( &m_backupController, &BackupController::stateChanged, this, &BackupRestoreStarter::stateChanged );
}

QString BackupRestoreStarter::fileName() const
{
  return m_filePath.isEmpty() ? QString() : QFileInfo( m_filePath ).fileName();
}

bool BackupRestoreStarter::canConfirm() const noexcept
{
  return !m_filePath.isEmpty() && !m_backupController.isRunning();
}

bool BackupRestoreStarter::pick( const QUrl& file_url )
{
  const QString damaged = BackupRestoreController::sentenceFor( BackupRestoreResult::Damaged, 0 );
  const QString local_path = file_url.isLocalFile() ? file_url.toLocalFile() : QString();
  if( local_path.isEmpty() || !QDir::isAbsolutePath( local_path ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refused a file that is not a local file by its absolute path";
    setPicked( QString(), damaged );
    return false;
  }

  const QString file_path = QDir::cleanPath( local_path );
  QFile file( file_path );
  if( !file.open( QIODevice::ReadOnly ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open the backup file:" << LogText::path( file_path );
    setPicked( QString(), damaged );
    return false;
  }

  // **Deliberately the header alone, here on the window's thread**: a few dozen bytes. Neither the password check
  // nor any entry is read: the whole file is read only by the start that restores it.
  BackupFileReader reader( &file );
  const BackupFileFailure failure = reader.readHeader();
  if( failure != BackupFileFailure::None )
  {
    qCInfo( lcUi ) << qPrintable( objectName() ) << "refused the backup file" << LogText::path( file_path ) << "at its header:" << int( failure );
    setPicked( QString(), BackupRestoreController::sentenceFor( failure == BackupFileFailure::NewerFormat ? BackupRestoreResult::NewerBuild
                                                                                                         : BackupRestoreResult::Damaged, 0 ) );
    return false;
  }

  setPicked( file_path, QString() );
  return true;
}

void BackupRestoreStarter::confirm()
{
  if( !canConfirm() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refused to restore:" << ( m_filePath.isEmpty() ? "no file picked" : "a backup is being made" );
    return;
  }

  const bool accept_new_keys = m_coreClient.state().app().databaseOpenFailure() == DatabaseOpenFailure::KeyMissing;
  const QStringList options = CommandLineOptions::restoreAnswers( m_filePath, accept_new_keys );
  qCInfo( lcUi ) << qPrintable( objectName() ) << "starts BeeBEEP again to restore" << LogText::path( m_filePath ) << ( accept_new_keys ? "with new keys" : "" );
  emit relaunchRequested( options );
}

void BackupRestoreStarter::setPicked( const QString& file_path, const QString& refusal )
{
  m_filePath = file_path;
  m_refusal = refusal;
  emit stateChanged();
}
