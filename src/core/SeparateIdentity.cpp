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

#include "SeparateIdentity.h"
#include "DatabasePasswordStore.h"
#include "LocalIdentityStore.h"
#include "Log.h"

namespace SeparateIdentity
{

QUuid apply( QSettings& settings, SecretStoreInterface& secret_store, const QUuid& current_uuid )
{
  bool read_failed = false;
  bool save_failed = false;
  const QByteArray password = DatabasePasswordStore::loadOrCreate( secret_store, current_uuid, &save_failed, &read_failed );
  if( password.isEmpty() || read_failed || save_failed )
  {
    qCWarning( lcApp ) << "SeparateIdentity: the database password of the current identity could not be read -- nothing changed";
    return QUuid();
  }

  const QUuid new_uuid = QUuid::createUuid();
  if( !DatabasePasswordStore::setChosenPassword( secret_store, new_uuid, password ) )
  {
    qCWarning( lcApp ) << "SeparateIdentity: the database password could not be kept for the new identity -- nothing changed";
    return QUuid();
  }

  // Last: only a new identity whose database will open is stored.
  LocalIdentityStore::replace( settings, new_uuid );
  qCInfo( lcApp ) << "SeparateIdentity: this data folder is" << qPrintable( new_uuid.toString( QUuid::WithoutBraces ) )
                  << "from the next start, instead of" << qPrintable( current_uuid.toString( QUuid::WithoutBraces ) );
  return new_uuid;
}

} // namespace SeparateIdentity
