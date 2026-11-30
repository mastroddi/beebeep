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

#include "AudioDeviceController.h"
#include "AudioDeviceChoice.h"
#include "Log.h"
#include "RingTone.h"

#include <QMediaDevices>
#include <QSettings>
#include <QVariantMap>

#include <algorithm>

namespace
{
constexpr auto c_microphoneNameKey = "Audio/MicrophoneName";
constexpr auto c_speakerNameKey = "Audio/SpeakerName";

}

AudioDeviceController::AudioDeviceController( QSettings& settings, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_lister( &AudioDeviceController::systemDeviceList )
{
  setObjectName( QStringLiteral( "AudioDeviceController" ) );
  if( isSupported() )
  {
    mp_mediaDevices = new QMediaDevices( this );
    connect( mp_mediaDevices, &QMediaDevices::audioInputsChanged, this, &AudioDeviceController::readDevices );
    connect( mp_mediaDevices, &QMediaDevices::audioOutputsChanged, this, &AudioDeviceController::readDevices );
  }
  readDevices();
}

AudioDeviceController::~AudioDeviceController() = default;

void AudioDeviceController::setDeviceLister( DeviceLister lister )
{
  m_lister = lister ? std::move( lister ) : DeviceLister( &AudioDeviceController::systemDeviceList );
  readDevices();
}

bool AudioDeviceController::isSupported() noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return false;
#else
  return true;
#endif
}

QList<AudioDeviceEntry> AudioDeviceController::systemDeviceList( QAudioDevice::Mode mode )
{
  QList<AudioDeviceEntry> devices;
  for( const QAudioDevice& device : mode == QAudioDevice::Input ? QMediaDevices::audioInputs() : QMediaDevices::audioOutputs() )
    devices.append( { device.id(), device.description() } );
  return devices;
}

QList<AudioDeviceEntry> AudioDeviceController::systemDevicesWithoutMicrophones( QAudioDevice::Mode mode )
{
  return mode == QAudioDevice::Input ? QList<AudioDeviceEntry>() : systemDeviceList( mode );
}

QList<AudioDeviceEntry> AudioDeviceController::systemDevicesWithSyntheticMicrophone( QAudioDevice::Mode mode )
{
  QList<AudioDeviceEntry> devices = systemDeviceList( mode );
  if( mode == QAudioDevice::Input )
    devices.append( { QByteArray( c_syntheticMicrophoneId ), QStringLiteral( "Synthetic microphone" ) } );
  return devices;
}

QVariantList AudioDeviceController::microphones() const
{
  return entries( m_microphones );
}

QVariantList AudioDeviceController::speakers() const
{
  return entries( m_speakers );
}

QString AudioDeviceController::microphone() const
{
  return m_settings.value( QLatin1String( c_microphoneKey ) ).toString();
}

QString AudioDeviceController::microphoneName() const
{
  return microphone().isEmpty() ? QString() : m_settings.value( QLatin1String( c_microphoneNameKey ) ).toString();
}

bool AudioDeviceController::isMicrophoneConnected() const
{
  return contains( m_microphones, microphone() );
}

bool AudioDeviceController::isMicrophoneMissing() const
{
  return isSupported() && m_microphones.isEmpty();
}

QString AudioDeviceController::speaker() const
{
  return m_settings.value( QLatin1String( c_speakerKey ) ).toString();
}

QString AudioDeviceController::speakerName() const
{
  return speaker().isEmpty() ? QString() : m_settings.value( QLatin1String( c_speakerNameKey ) ).toString();
}

bool AudioDeviceController::isSpeakerConnected() const
{
  return contains( m_speakers, speaker() );
}

void AudioDeviceController::chooseMicrophone( const QString& value )
{
  choose( QAudioDevice::Input, value );
}

void AudioDeviceController::chooseSpeaker( const QString& value )
{
  choose( QAudioDevice::Output, value );
}

void AudioDeviceController::playTestSound()
{
  if( mp_testSound != nullptr )
    mp_testSound->playOnce();
}

QAudioDevice AudioDeviceController::microphoneDevice() const
{
  return AudioDeviceChoice::resolve( QAudioDevice::Input, microphone(), AudioDeviceChoice::Use::Voice );
}

QAudioDevice AudioDeviceController::speakerDevice() const
{
  return AudioDeviceChoice::resolve( QAudioDevice::Output, speaker(), AudioDeviceChoice::Use::Sound );
}

void AudioDeviceController::readDevices()
{
  if( !isSupported() )
    return;
  m_microphones = m_lister( QAudioDevice::Input );
  m_speakers = m_lister( QAudioDevice::Output );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "lists" << m_microphones.size() << "microphones and" << m_speakers.size() << "speakers";
  emit devicesChanged();
}

void AudioDeviceController::choose( QAudioDevice::Mode mode, const QString& value )
{
  const bool input = mode == QAudioDevice::Input;
  const QList<AudioDeviceEntry>& devices = input ? m_microphones : m_speakers;
  const QLatin1String id_key( input ? c_microphoneKey : c_speakerKey );
  const QLatin1String name_key( input ? c_microphoneNameKey : c_speakerNameKey );
  if( value == m_settings.value( id_key ).toString() )
    return;
  if( value.isEmpty() )
  {
    m_settings.remove( id_key );
    m_settings.remove( name_key );
    qCInfo( lcUi ) << qPrintable( objectName() ) << "the" << ( input ? "microphone" : "speaker" ) << "is the system's default";
  }
  else
  {
    const QByteArray id = AudioDeviceChoice::deviceId( value );
    const auto found = std::find_if( devices.cbegin(), devices.cend(), [ &id ]( const AudioDeviceEntry& entry ) { return entry.id == id; } );
    if( found == devices.cend() )
    {
      qCWarning( lcUi ) << qPrintable( objectName() ) << "refused a" << ( input ? "microphone" : "speaker" ) << "that is not connected";
      return;
    }
    m_settings.setValue( id_key, value );
    m_settings.setValue( name_key, found->name );
    qCInfo( lcUi ) << qPrintable( objectName() ) << "the" << ( input ? "microphone" : "speaker" ) << "is" << qPrintable( found->name );
  }
  if( m_choiceHandler )
    m_choiceHandler();
  emit choiceChanged();
  emit devicesChanged(); // "connected" is read against the new choice
}

QVariantList AudioDeviceController::entries( const QList<AudioDeviceEntry>& devices )
{
  QVariantList list;
  list.reserve( devices.size() );
  for( const AudioDeviceEntry& device : devices )
    list.append( QVariantMap{ { QStringLiteral( "value" ), AudioDeviceChoice::settingValue( device.id ) },
                              { QStringLiteral( "name" ), device.name } } );
  return list;
}

bool AudioDeviceController::contains( const QList<AudioDeviceEntry>& devices, const QString& value )
{
  if( value.isEmpty() )
    return false;
  const QByteArray id = AudioDeviceChoice::deviceId( value );
  return std::any_of( devices.cbegin(), devices.cend(), [ &id ]( const AudioDeviceEntry& entry ) { return entry.id == id; } );
}
