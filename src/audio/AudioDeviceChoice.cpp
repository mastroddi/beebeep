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

#include <QMediaDevices>

namespace
{
constexpr QByteArray::Base64Options c_settingEncoding = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;

const char* modeWord( QAudioDevice::Mode mode )
{
  return mode == QAudioDevice::Input ? "microphone" : "speaker";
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
    qCInfo( lcAudio ) << "AudioDeviceChoice: the" << modeWord( mode ) << "is Qt's default" << qPrintable( fallback.description() );
    return fallback;
  }
  const QAudioDevice& device = devices.at( index );
  if( !chosen_id.isEmpty() && device.id() == chosen_id )
    qCInfo( lcAudio ) << "AudioDeviceChoice: the" << modeWord( mode ) << "is the chosen" << qPrintable( device.description() );
  else if( !chosen_id.isEmpty() )
    qCInfo( lcAudio ) << "AudioDeviceChoice: the chosen" << modeWord( mode ) << "is not connected: the system's default"
                      << qPrintable( device.description() );
  else
    qCInfo( lcAudio ) << "AudioDeviceChoice: the" << modeWord( mode ) << "is the system's default"
                      << ( use == Use::Voice ? "for a voice" : "for a sound" ) << qPrintable( device.description() );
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
