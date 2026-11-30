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

#include "StartAtLoginRunKey.h"

#include "Log.h"
#include "StartAtLogin.h"

#include <QDir>

namespace
{

/** @brief Whether Task Manager's mark says disabled: its first byte odd. **Either shape**: the registry hands a binary value of even size through QSettings as a string. */
bool isMarkedDisabled( const QVariant& mark )
{
  if( !mark.isValid() )
    return false;
  if( mark.typeId() == QMetaType::QByteArray )
  {
    const QByteArray bytes = mark.toByteArray();
    return !bytes.isEmpty() && ( bytes.at( 0 ) & 1 );
  }
  const QString text = mark.toString();
  return !text.isEmpty() && ( text.at( 0 ).unicode() & 1 );
}

} // anonymous namespace

StartAtLoginRunKey::StartAtLoginRunKey( std::unique_ptr<QSettings> run, std::unique_ptr<QSettings> approved )
  : mp_run( std::move( run ) )
  , mp_approved( std::move( approved ) )
{
}

bool StartAtLoginRunKey::isOn() const
{
  mp_run->sync();
  mp_approved->sync();
  return mp_run->contains( QLatin1String( c_valueName ) ) && !isMarkedDisabled( mp_approved->value( QLatin1String( c_valueName ) ) );
}

QString StartAtLoginRunKey::registeredExecutable() const
{
  mp_run->sync();
  const QString command = mp_run->value( QLatin1String( c_valueName ) ).toString();
  return command.startsWith( QLatin1Char( '"' ) ) ? command.section( QLatin1Char( '"' ), 1, 1 ) : command.section( QLatin1Char( ' ' ), 0, 0 );
}

bool StartAtLoginRunKey::turnOn( const QString& executable )
{
  mp_run->setValue( QLatin1String( c_valueName ), QStringLiteral( "\"%1\" %2" ).arg( QDir::toNativeSeparators( executable ), QLatin1String( StartAtLogin::c_argument ) ) );
  mp_approved->remove( QLatin1String( c_valueName ) ); // or the value would stay disabled
  mp_run->sync();
  mp_approved->sync();
  if( mp_run->status() == QSettings::NoError )
    return true;
  qCWarning( lcUi ) << "StartAtLoginRunKey cannot write the value:" << mp_run->status();
  return false;
}

bool StartAtLoginRunKey::turnOff()
{
  mp_run->remove( QLatin1String( c_valueName ) );
  mp_approved->remove( QLatin1String( c_valueName ) );
  mp_run->sync();
  mp_approved->sync();
  return mp_run->status() == QSettings::NoError;
}
