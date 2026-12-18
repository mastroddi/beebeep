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

#include "AudioDeviceChoice.h"
#include "AudioLog.h"
#ifdef Q_OS_WIN
#include "WindowsCommunicationDevice.h"
#endif

#include <QHash>
#include <QMediaDevices>
#include <QMutex>

namespace
{
constexpr QByteArray::Base64Options c_settingEncoding = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;

const char* modeWord( QAudioDevice::Mode mode )
{
  return mode == QAudioDevice::Input ? "microphone" : "speaker";
}

/**
 * @brief Logs line, the device resolve() picked for mode and use, only when it differs from the last one logged for them.
 *
 * **Deliberately once per outcome**: every beep resolves the speaker again,
 * and a line each time filled the log. A choice, a device plugged or gone,
 * still shows. Resolved from more than one thread (a call's), hence the lock.
 */
void logOutcome( QAudioDevice::Mode mode, AudioDeviceChoice::Use use, const QString& line )
{
  static QMutex mutex;
  static QHash<int, QString> last_logged;
  const int key = static_cast<int>( mode ) * 2 + ( use == AudioDeviceChoice::Use::Voice ? 1 : 0 );
  {
    QMutexLocker locker( &mutex );
    QString& last = last_logged[ key ];
    if( last == line )
      return;
    last = line;
  }
  qCInfo( lcAudio ) << "AudioDeviceChoice:" << qPrintable( line );
}
}

QString AudioDeviceChoice::settingValue( const QByteArray& device_id )
{
  return QString::fromLatin1( device_id.toBase64( c_settingEncoding ) );
}

QByteArray AudioDeviceChoice::deviceId( const QString& setting_value )
{
  if( setting_value.isEmpty() )
    return {};
  const QByteArray::FromBase64Result decoded = QByteArray::fromBase64Encoding( setting_value.toLatin1(),
                                                                               c_settingEncoding | QByteArray::AbortOnBase64DecodingErrors );
  return decoded ? *decoded : QByteArray();
}

qsizetype AudioDeviceChoice::pick( const QList<QByteArray>& connected_ids, const QByteArray& chosen_id, const QByteArray& default_id )
{
  if( !chosen_id.isEmpty() )
  {
    const qsizetype chosen = connected_ids.indexOf( chosen_id );
    if( chosen >= 0 )
      return chosen;
  }
  if( !default_id.isEmpty() )
  {
    const qsizetype system_default = connected_ids.indexOf( default_id );
    if( system_default >= 0 )
      return system_default;
  }
  return -1;
}

QAudioDevice AudioDeviceChoice::resolve( QAudioDevice::Mode mode, const QString& setting_value, Use use )
{
  return resolveId( mode, deviceId( setting_value ), use );
}

QAudioDevice AudioDeviceChoice::deviceById( QAudioDevice::Mode mode, const QByteArray& device_id )
{
  if( device_id.isEmpty() )
    return {};
  for( const QAudioDevice& device : mode == QAudioDevice::Input ? QMediaDevices::audioInputs() : QMediaDevices::audioOutputs() )
  {
    if( device.id() == device_id )
      return device;
  }
  return {};
}

QAudioDevice AudioDeviceChoice::resolveId( QAudioDevice::Mode mode, const QByteArray& chosen_id, Use use )
{
  const QList<QAudioDevice> devices = mode == QAudioDevice::Input ? QMediaDevices::audioInputs() : QMediaDevices::audioOutputs();
  QList<QByteArray> ids;
  ids.reserve( devices.size() );
  for( const QAudioDevice& device : devices )
    ids.append( device.id() );
  const qsizetype index = pick( ids, chosen_id, systemDefaultId( mode, use ) );
  if( index < 0 )
  {
    // No default among the list (a system that names none): Qt's own, which may still be null.
    const QAudioDevice fallback = mode == QAudioDevice::Input ? QMediaDevices::defaultAudioInput() : QMediaDevices::defaultAudioOutput();
    logOutcome( mode, use, QStringLiteral( "the %1 is Qt's default %2" ).arg( QLatin1String( modeWord( mode ) ), fallback.description() ) );
    return fallback;
  }
  const QAudioDevice& device = devices.at( index );
  const QLatin1String mode_word( modeWord( mode ) );
  if( !chosen_id.isEmpty() && device.id() == chosen_id )
    logOutcome( mode, use, QStringLiteral( "the %1 is the chosen %2" ).arg( mode_word, device.description() ) );
  else if( !chosen_id.isEmpty() )
    logOutcome( mode, use, QStringLiteral( "the chosen %1 is not connected: the system's default %2" ).arg( mode_word, device.description() ) );
  else
    logOutcome( mode, use, QStringLiteral( "the %1 is the system's default %2 %3" )
                             .arg( mode_word, use == Use::Voice ? QStringLiteral( "for a voice" ) : QStringLiteral( "for a sound" ), device.description() ) );
  return device;
}

QByteArray AudioDeviceChoice::systemDefaultId( QAudioDevice::Mode mode, Use use )
{
#ifdef Q_OS_WIN
  // A voice takes Windows' default communication device, a sound its ordinary default (Qt's, below).
  if( use == Use::Voice )
  {
    if( const QByteArray id = WindowsCommunicationDevice::defaultId( mode ); !id.isEmpty() )
      return id;
  }
#else
  Q_UNUSED( use ) // one default for both uses here
#endif
  return ( mode == QAudioDevice::Input ? QMediaDevices::defaultAudioInput() : QMediaDevices::defaultAudioOutput() ).id();
}
