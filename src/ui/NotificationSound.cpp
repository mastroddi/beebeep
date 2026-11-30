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
#include "CoreClient.h"
#include "Log.h"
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

void NotificationSound::load( const QUrl& source )
{
  if( mp_effect )
    return;

  if( QMediaDevices::audioOutputs().isEmpty() )
    reportUnavailable( "finds no audio output" );

  mp_effect = new QSoundEffect( this );
  connect( mp_effect, &QSoundEffect::statusChanged, this, [ this ]()
  {
    if( mp_effect->status() == QSoundEffect::Error )
      reportUnavailable( "cannot load its sound" );
  } );
  mp_effect->setSource( source );
}

void NotificationSound::play()
{
  if( !m_coreClient.state().settings().notificationSoundEnabled() )
    return;
  if( m_sinceLastBeep.isValid() && m_sinceLastBeep.elapsed() < m_minimumIntervalMsecs )
    return; // joins the beep just played
  if( mp_quietProbe && mp_quietProbe->isQuiet() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "stays silent: the system asks for quiet";
    return;
  }

  m_sinceLastBeep.start();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "beeps";
  playSound();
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
