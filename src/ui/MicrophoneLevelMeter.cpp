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

#include "MicrophoneLevelMeter.h"
#include "AudioDeviceController.h"
#include "Log.h"
#include "MicrophoneAccess.h"

#include <QAudioSource>
#include <QPointer>

#include <algorithm>
#include <cmath>

MicrophoneLevelMeter::MicrophoneLevelMeter( AudioDeviceController& devices, MicrophoneAccess& access, QObject* parent )
 : QObject( parent ),
   m_devices( devices ),
   m_access( access )
{
  setObjectName( QStringLiteral( "MicrophoneLevelMeter" ) );
  // Another microphone chosen while the page listens: the page's bar follows it.
  connect( &m_devices, &AudioDeviceController::choiceChanged, this, [ this ]()
  {
    if( mp_source != nullptr )
    {
      close();
      open();
    }
  } );
}

MicrophoneLevelMeter::~MicrophoneLevelMeter()
{
  close();
}

void MicrophoneLevelMeter::setActive( bool active )
{
  if( active == m_active )
    return;
  m_active = active;
  emit activeChanged();
  if( !m_active )
  {
    close();
    return;
  }
  QPointer<MicrophoneLevelMeter> self( this );
  m_access.request( this, [ self ]( bool granted )
  {
    if( self.isNull() )
      return;
    if( self->m_denied != !granted )
    {
      self->m_denied = !granted;
      emit self->deniedChanged();
    }
    if( granted && self->m_active && self->mp_source == nullptr )
      self->open();
  } );
}

qreal MicrophoneLevelMeter::levelForPeak( double peak ) noexcept
{
  if( !( peak > 0.0 ) )
    return 0.0;
  const double dbfs = 20.0 * std::log10( std::min( peak, 1.0 ) );
  return std::clamp( ( dbfs - c_floorDbfs ) / -c_floorDbfs, 0.0, 1.0 );
}

void MicrophoneLevelMeter::open()
{
  const QAudioDevice device = m_devices.microphoneDevice();
  if( device.isNull() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "has no microphone to listen to";
    return;
  }
  m_format = device.preferredFormat();
  mp_source = new QAudioSource( device, m_format, this );
  mp_input = mp_source->start();
  if( mp_input == nullptr || mp_source->error() != QAudio::NoError )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open" << qPrintable( device.description() )
                      << "( error" << static_cast<int>( mp_source->error() ) << ")";
    delete mp_source;
    mp_source = nullptr;
    mp_input = nullptr;
    return;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "listens to" << qPrintable( device.description() );
  connect( mp_input, &QIODevice::readyRead, this, &MicrophoneLevelMeter::onReadyRead );
  m_peak = 0.0;
  m_sinceReport.start();
  emit listeningChanged();
}

void MicrophoneLevelMeter::close()
{
  if( mp_source == nullptr )
    return;
  mp_source->stop();
  delete mp_source;
  mp_source = nullptr;
  mp_input = nullptr;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "closed the microphone";
  setLevel( 0.0 );
  emit listeningChanged();
}

void MicrophoneLevelMeter::onReadyRead()
{
  if( mp_input == nullptr )
    return;
  const QByteArray bytes = mp_input->readAll();
  const int sample_bytes = m_format.bytesPerSample();
  if( sample_bytes <= 0 )
    return;
  for( qsizetype offset = 0; offset + sample_bytes <= bytes.size(); offset += sample_bytes )
    m_peak = std::max( m_peak, static_cast<double>( std::abs( m_format.normalizedSampleValue( bytes.constData() + offset ) ) ) );
  if( m_sinceReport.elapsed() < c_reportIntervalMsecs )
    return;
  m_sinceReport.restart();
  setLevel( std::max( levelForPeak( m_peak ), m_level - c_fallPerReport ) );
  m_peak = 0.0;
}

void MicrophoneLevelMeter::setLevel( qreal level )
{
  level = std::max<qreal>( 0.0, level );
  if( qFuzzyCompare( level + 1.0, m_level + 1.0 ) )
    return;
  m_level = level;
  emit levelChanged();
}
