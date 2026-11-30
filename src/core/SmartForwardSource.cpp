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

#include "SmartForwardSource.h"

#include <QFileInfo>

namespace
{

[[nodiscard]] bool isFile( const QString& path )
{
  return !path.isEmpty() && QFileInfo( path ).isFile();
}

[[nodiscard]] AttachmentForwardSource found( const QString& path )
{
  AttachmentForwardSource source;
  source.outcome = AttachmentForwardSource::Outcome::Found;
  source.path = path;
  return source;
}

} // anonymous namespace

AttachmentForwardSource SmartForwardSource::choose( const QList<FileTransferRecord>& records )
{
  for( const FileTransferRecord& record : records )
  {
    if( record.direction != FileTransferRecord::Direction::Receive )
      continue;
    if( record.state != FileTransferState::Completed )
    {
      AttachmentForwardSource source;
      source.outcome = AttachmentForwardSource::Outcome::NotReceived;
      return source;
    }
    return isFile( record.localPath ) ? found( record.localPath ) : AttachmentForwardSource();
  }

  // A file BeeBEEP made: from the vault -- but a picture reduced or
  // converted goes again from its original while it is here, made again for
  // the new chat's recipients as any send.
  for( const FileTransferRecord& record : records )
  {
    if( record.direction != FileTransferRecord::Direction::Send || !record.vaultKind || !isKnownVaultKind( *record.vaultKind ) )
      continue;
    const bool made_of_an_original = *record.vaultKind == VaultKind::Reduced || *record.vaultKind == VaultKind::Converted;
    if( made_of_an_original && isFile( record.sourcePath ) )
      return found( record.sourcePath );
    AttachmentForwardSource source;
    source.outcome = AttachmentForwardSource::Outcome::InVault;
    return source;
  }

  for( const FileTransferRecord& record : records )
    if( record.direction == FileTransferRecord::Direction::Send && isFile( record.localPath ) )
      return found( record.localPath );
  for( const FileTransferRecord& record : records )
    if( record.direction == FileTransferRecord::Direction::Send && isFile( record.sourcePath ) )
      return found( record.sourcePath );
  return AttachmentForwardSource();
}
