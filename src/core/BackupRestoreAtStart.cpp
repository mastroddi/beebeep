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

#include "BackupRestoreAtStart.h"
#include "Log.h"
#include "SecretBytes.h"

#include <QDateTime>

BackupRestoreAtStart::BackupRestoreAtStart( const QString& data_folder, const QString& file_path, QSettings& live_settings, EncryptedFileSecretStore& store ) :
    m_restore( data_folder, file_path ),
    m_liveSettings( live_settings ),
    m_store( store )
{
}

BackupRestoreAtStart::Outcome BackupRestoreAtStart::begin( std::optional<QString> password )
{
  m_result = m_restore.readHeader();
  if( m_result != BackupRestoreResult::Done )
  {
    if( password.has_value() )
      SecretBytes::wipe( *password );
    return Outcome::Continue;
  }
  if( m_restore.isSealed() && !password.has_value() )
  {
    qCInfo( lcDatabase ) << "BackupRestoreAtStart: the backup is sealed -- its password is asked";
    return Outcome::AskPassword;
  }
  return unpackAndInstall( std::move( password ).value_or( QString() ), false );
}

BackupRestoreAtStart::Outcome BackupRestoreAtStart::tryPassword( QString&& password )
{
  return unpackAndInstall( std::move( password ), true );
}

BackupRestoreAtStart::Outcome BackupRestoreAtStart::unpackAndInstall( QString&& password, bool typed )
{
  m_result = m_restore.unpack( std::move( password ) );
  if( m_result == BackupRestoreResult::WrongPassword && typed )
    return Outcome::AskPassword; // another may be typed
  if( m_result != BackupRestoreResult::Done )
  {
    qCWarning( lcDatabase ) << "BackupRestoreAtStart: nothing restored (" << int( m_result ) << ") -- the start goes on with the data as it was";
    return Outcome::Continue;
  }
  m_result = m_restore.install( m_liveSettings, m_store, QDateTime::currentDateTime() );
  if( m_result == BackupRestoreResult::FailedNothingMoved )
  {
    qCWarning( lcDatabase ) << "BackupRestoreAtStart: refused before anything moved -- the start goes on with the data as it was";
    return Outcome::Continue;
  }
  // Done, or Failed past the marker and put back (the marker says so to the next start): the data is read afresh.
  return Outcome::Relaunch;
}
