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

#include "DiskSpace.h"

#include <QFileInfo>
#include <QStorageInfo>

namespace DiskSpace
{

qint64 availableBytes( const QString& path )
{
  const QStorageInfo storage_info( QFileInfo( path ).absolutePath() );
  if( !storage_info.isValid() || !storage_info.isReady() )
    return -1;

  return storage_info.bytesAvailable();
}

bool hasEnoughFreeSpace( const QString& path, qint64 minimum_free_bytes )
{
  const qint64 available = availableBytes( path );
  return available < 0 || available >= minimum_free_bytes;
}

} // namespace DiskSpace
