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

#include "QSettingsSecretStore.h"

#include <QSettings>

#ifdef Q_OS_UNIX
#include <QFile>
#include <QFileInfo>
#endif

namespace
{

#ifdef Q_OS_UNIX
/**
 * @brief Tightens the settings file and its containing directory to owner-only access.
 *
 * Re-asserted on every write() rather than once -- cheap, and self-healing
 * if something else (a backup restore, a manual copy) ever loosens it back up.
 */
void hardenFilePermissions( const QSettings& settings )
{
  const QString file_path = settings.fileName();
  QFile::setPermissions( file_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner );

  const QString dir_path = QFileInfo( file_path ).absolutePath();
  QFile::setPermissions( dir_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner );
}
#endif

} // anonymous namespace

QSettingsSecretStore::QSettingsSecretStore( QSettings& settings )
  : m_settings( settings )
{
}

SecretStoreInterface::Result QSettingsSecretStore::read( const QString& key, QByteArray& out_value ) const
{
  if( !m_settings.contains( key ) )
    return Result::NotFound;

  out_value = m_settings.value( key ).toByteArray();
  return Result::Ok;
}

SecretStoreInterface::Result QSettingsSecretStore::write( const QString& key, const QByteArray& value )
{
  m_settings.setValue( key, value );
  m_settings.sync();

  if( m_settings.status() != QSettings::NoError )
    return Result::AccessDenied;

#ifdef Q_OS_UNIX
  hardenFilePermissions( m_settings );
#endif

  return Result::Ok;
}

SecretStoreInterface::Result QSettingsSecretStore::remove( const QString& key )
{
  m_settings.remove( key );
  m_settings.sync();

  if( m_settings.status() != QSettings::NoError )
    return Result::AccessDenied;

  return Result::Ok;
}
