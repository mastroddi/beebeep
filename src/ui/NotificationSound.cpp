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

#include "NotificationSound.h"
#include "BeepSoundNames.h"
#include "CoreClient.h"
#include "CoreStateSettings.h"
#include "Log.h"
#include "MainThreadStage.h"
#include "SystemQuietProbe.h"

#include <QAudioDevice>
#include <QMediaDevices>
#include <QSoundEffect>

NotificationSound::NotificationSound( CoreClient& core_client, SystemQuietProbe* p_quiet_probe, qint64 minimum_interval_msecs, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client ),
   mp_quietProbe( p_quiet_probe ),
   m_minimumIntervalMsecs( minimum_interval_msecs )
{
  setObjectName( QStringLiteral( "NotificationSound" ) );
}

QUrl NotificationSound::sourceFor( const QString& value, const QString& own_file_path )
{
  if( value == BeepSoundNames::c_beeBeep5 )
    return c_beeBeep5Source;
  if( value == BeepSoundNames::c_own && !own_file_path.isEmpty() )
    return QUrl::fromLocalFile( own_file_path );
  return c_beeBeepSource;
}

void NotificationSound::load()
{
  if( mp_effect )
    return;

  if( QMediaDevices::audioOutputs().isEmpty() )
    reportUnavailable( "finds no audio output" );

  mp_effect = new QSoundEffect( this );
  connect( mp_effect, &QSoundEffect::statusChanged, this, [ this ]()
  {
    if( mp_effect->status() == QSoundEffect::Error )
      onLoadFailed();
  } );
  connect( &m_coreClient, &CoreClient::beepSoundChanged, this, &NotificationSound::followChoice );
  followChoice();
}

QUrl NotificationSound::source() const
{
  return mp_effect ? mp_effect->source() : QUrl();
}

void NotificationSound::followChoice()
{
  if( !mp_effect )
    return;
  const CoreStateSettings& settings = m_coreClient.state().settings();
  const QUrl chosen = sourceFor( settings.beepSound(), settings.ownBeepFilePath() );
  if( chosen.isLocalFile() || chosen != mp_effect->source() ) // a new own file has the same name: loaded again
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "plays" << settings.beepSound();
    mp_effect->setSource( QUrl() ); // a same URL set again would not load the file anew
    mp_effect->setSource( chosen );
  }
}

void NotificationSound::onLoadFailed()
{
  if( mp_effect->source() == c_beeBeepSource )
  {
    reportUnavailable( "cannot load its sound" );
    return;
  }
  if( !m_fallbackReported )
  {
    m_fallbackReported = true;
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot load the chosen sound" << qPrintable( mp_effect->source().fileName() ) << "-- BeeBEEP's beep plays instead";
  }
  mp_effect->setSource( c_beeBeepSource );
}

void NotificationSound::play()
{
  if( !m_coreClient.state().settings().notificationSoundEnabled() )
    return;
  if( m_sinceLastBeep.isValid() && m_sinceLastBeep.elapsed() < m_minimumIntervalMsecs )
    return; // joins the beep just played
  const MainThreadStage stage( "playing the notification sound" ); // asks the system for quiet and for its speaker
  if( mp_quietProbe && mp_quietProbe->isQuiet() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "stays silent: the system asks for quiet";
    return;
  }

  m_sinceLastBeep.start();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "beeps";
  followSpeaker();
  playSound();
}

void NotificationSound::preview()
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "plays the chosen sound to be heard";
  followSpeaker();
  playSound();
}

void NotificationSound::followSpeaker()
{
  if( !mp_effect || !m_deviceProvider )
    return;
  const QAudioDevice device = m_deviceProvider();
  if( device.id() == mp_effect->audioDevice().id() )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "plays on" << qPrintable( device.isNull() ? QStringLiteral( "no output" ) : device.description() );
  mp_effect->setAudioDevice( device );
}

void NotificationSound::playSound()
{
  if( mp_effect && mp_effect->status() != QSoundEffect::Error )
    mp_effect->play();
}

void NotificationSound::reportUnavailable( const char* reason )
{
  if( m_unavailableReported )
    return;
  m_unavailableReported = true;
  qCWarning( lcUi ) << qPrintable( objectName() ) << reason << "-- notifications stay silent";
}
