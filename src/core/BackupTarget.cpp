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

#include "BackupTarget.h"
#include "FileTransferDestination.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace BackupTarget
{

QString defaultFolder()
{
  const QString documents = QStandardPaths::writableLocation( QStandardPaths::DocumentsLocation );
  const QFileInfo documents_info( documents );
  if( !documents.isEmpty() && documents_info.isDir() && documents_info.isWritable() )
    return documents;
  return QDir::homePath();
}

QString newFilePath( const QString& folder_path, const QDateTime& moment )
{
  // A format string is read in the C locale: digits and the 24-hour clock whatever the person's locale.
  const QString stamp = moment.toLocalTime().toString( QStringLiteral( "yyyy-MM-dd-HH-mm" ) );
  return FileTransferDestination::uniquePath( folder_path, QStringLiteral( "beebeep-%1.beebackup" ).arg( stamp ) );
}

} // namespace BackupTarget
