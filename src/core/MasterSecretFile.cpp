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

#include "MasterSecretFile.h"
#include "Log.h"

#include <QFile>

namespace MasterSecretFile
{

QByteArray read( const QString& path, QString* error )
{
  Q_ASSERT( error );
  error->clear();

  QFile secret_file( path );
  if( !secret_file.open( QIODevice::ReadOnly ) )
  {
    *error = QStringLiteral( "cannot read \"%1\"" ).arg( path );
    return QByteArray();
  }

  QByteArray secret = secret_file.readAll();
  if( secret.endsWith( '\n' ) )
    secret.chop( 1 );

  if( secret.isEmpty() )
  {
    *error = QStringLiteral( "\"%1\" is empty" ).arg( path );
    return QByteArray();
  }

  if( secret.size() < c_shortSecretBytes )
    qCWarning( lcApp ) << "MasterSecretFile: the master secret in" << qPrintable( path ) << "is only" << secret.size()
                       << "bytes -- 32 random bytes are recommended (head -c 32 /dev/urandom > file)";

  return secret;
}

} // namespace MasterSecretFile
