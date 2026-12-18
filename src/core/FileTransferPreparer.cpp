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

#include "FileTransferPreparer.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QTimeZone>

FileTransferPreparationResult FileTransferPreparer::prepare( const QString& source_path )
{
  FileTransferPreparationResult result;

  // **The file as it was before and after the read**: one that changes
  // while it is hashed has no one content to offer.
  const QFileInfo before( source_path );
  QFile source_file( source_path );
  if( !source_file.open( QIODevice::ReadOnly ) )
  {
    result.failure = FileTransferPreparationResult::Failure::Unreadable;
    result.errorMessage = QStringLiteral( "unable to open source file for reading" );
    return result;
  }

  // **A stream with no size of its own** (a document another app's provider
  // pours through a pipe) says 0 bytes and cannot be read again at an
  // offset: it would go as an empty file.
  if( source_file.isSequential() )
  {
    result.failure = FileTransferPreparationResult::Failure::Unreadable;
    result.errorMessage = QStringLiteral( "the source is a stream: it has no size and cannot be read at an offset" );
    return result;
  }

  // Single-pass hashing -- Qt reads the device in its own internal chunks;
  // see UserMedia::computeHashOfFile() for the same idiom.
  QCryptographicHash hasher( QCryptographicHash::Sha256 );
  if( !hasher.addData( &source_file ) )
  {
    result.failure = FileTransferPreparationResult::Failure::Unreadable;
    result.errorMessage = QStringLiteral( "failed to read source file while hashing" );
    return result;
  }
  const qint64 bytes_read = source_file.pos();
  source_file.close();

  QFileInfo after( source_path );
  after.refresh();
  const qint64 modified_msecs = after.lastModified( QTimeZone::UTC ).toMSecsSinceEpoch();
  if( after.size() != before.size() || bytes_read != after.size() || modified_msecs != before.lastModified( QTimeZone::UTC ).toMSecsSinceEpoch() )
  {
    result.failure = FileTransferPreparationResult::Failure::Unreadable;
    result.errorMessage = QStringLiteral( "the file changed while it was read" );
    return result;
  }

  result.ok = true;
  result.contentHash = hasher.result();
  result.fileSize = bytes_read;
  result.modifiedMsecs = modified_msecs;
  result.resolvedLocalPath = source_path;
  result.sourcePath = source_path;
  return result;
}
