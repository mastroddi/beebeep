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

#include "PickedFile.h"

namespace PickedFile
{

QString pathOf( const QUrl& url )
{
  return url.isLocalFile() ? url.toLocalFile() : url.toString( QUrl::FullyEncoded );
}

QUrl urlOf( const QString& path )
{
  return isContentAddress( path ) ? QUrl( path ) : QUrl::fromLocalFile( path );
}

bool isContentAddress( const QString& path ) noexcept
{
  return path.startsWith( QLatin1StringView( "content://" ) );
}

} // namespace PickedFile
