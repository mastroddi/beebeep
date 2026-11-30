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


#include "SupportController.h"
#include "CoreClient.h"
#include "Log.h"
#include "LogText.h"
#include "SupportFile.h"

#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QtConcurrent>

SupportController::SupportController( CoreClient& core_client, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "SupportController" ) );
}

bool SupportController::isBusy() const noexcept
{
  return m_busy;
}

void SupportController::makeFile()
{
  if( m_busy )
    return;
  setBusy( true );
  m_coreClient.askSupportFacts( this, [ this ]( const SupportFacts& facts )
  {
    auto* watcher = new QFutureWatcher<QString>( this );
    const QString folder = facts.destinationFolder;
    connect( watcher, &QFutureWatcher<QString>::finished, this, [ this, watcher, folder ]()
    {
      const QString path = watcher->result();
      watcher->deleteLater();
      setBusy( false );
      if( path.isEmpty() )
      {
        //: %1 is a folder, as the system writes it.
        emit failed( tr( "The file could not be saved in %1." ).arg( QDir::toNativeSeparators( folder ) ) );
        return;
      }
      qCDebug( lcUi ) << qPrintable( objectName() ) << "made" << qPrintable( LogText::ownPath( path ) );
      emit fileMade( path, QUrl::fromLocalFile( QFileInfo( path ).absolutePath() ), QFileInfo( path ).fileName() );
    } );
    watcher->setFuture( QtConcurrent::run( [ facts ]() { return SupportFile::write( facts ); } ) );
  } );
}

void SupportController::setBusy( bool busy )
{
  if( m_busy == busy )
    return;
  m_busy = busy;
  emit busyChanged();
}
