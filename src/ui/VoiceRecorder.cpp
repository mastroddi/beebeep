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

#include "VoiceRecorder.h"
#include "MicrophoneAccess.h"
#include "VoiceRecorderBackendInterface.h"
#include "ChatMessageAttachment.h"

#include "Log.h"

#include <QSettings>

#include <algorithm>

namespace
{
constexpr auto c_maxDurationSecondsSettingsKey = "VoiceMessage/MaxDurationSeconds";
constexpr auto c_bitrateSettingsKey = "VoiceMessage/BitrateBps";
}

VoiceRecorder::VoiceRecorder( VoiceRecorderBackendInterface& backend, QSettings& settings, BitrateChooser bitrate_chooser, QObject* parent )
  : QObject( parent )
  , m_backend( backend )
  , m_settings( settings )
  , m_bitrateChooser( std::move( bitrate_chooser ) )
{
  setObjectName( QStringLiteral( "VoiceRecorder" ) );
  m_backend.setObserver( this );
}

bool VoiceRecorder::isRecording() const noexcept
{
  return m_isRecording;
}

int VoiceRecorder::maxDurationSeconds() const
{
  // The key can only lower the ceiling, never raise it.
  return std::min( m_settings.value( QLatin1String( c_maxDurationSecondsSettingsKey ), ChatMessageAttachment::c_maxVoiceMessageSeconds ).toInt(),
                   ChatMessageAttachment::c_maxVoiceMessageSeconds );
}

int VoiceRecorder::countdownSeconds( qint64 elapsed_ms ) const
{
  const qint64 left_ms = static_cast<qint64>( maxDurationSeconds() ) * 1000 - elapsed_ms;
  if( left_ms <= 0 || left_ms > static_cast<qint64>( c_countdownSeconds ) * 1000 )
    return 0;
  return static_cast<int>( ( left_ms + 999 ) / 1000 );
}

QString VoiceRecorder::capStopAnnouncement() const
{
  const int seconds = maxDurationSeconds();
  if( seconds > 0 && seconds % 60 == 0 )
    return tr( "Recording stopped: a voice message lasts at most %n minutes.", "", seconds / 60 );
  return tr( "Recording stopped: a voice message lasts at most %n seconds.", "", seconds );
}

void VoiceRecorder::setMicrophoneAccess( MicrophoneAccess* access ) noexcept
{
  mp_microphoneAccess = access;
}

int VoiceRecorder::configuredBitrateBps() const
{
  return m_settings.value( QLatin1String( c_bitrateSettingsKey ), c_defaultBitrateBps ).toInt();
}

void VoiceRecorder::setUser( QObject* user )
{
  const bool said = user != nullptr;
  if( m_user == user && m_userSaid == said )
    return; // one gone while it recorded is still news: the others' button waits for it
  m_user = user;
  m_userSaid = said;
  emit userChanged();
}

void VoiceRecorder::releaseUserWhenIdle()
{
  if( !m_isRecording && !m_askingPermission && !m_askingBitrate )
    setUser( nullptr );
}

void VoiceRecorder::start( VNumber chat_id, QObject* user )
{
  if( m_user && user != m_user )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses a recording: another conversation's is not over";
    return;
  }
  if( m_askingBitrate && m_cancelWhenStarted )
  {
    // Cancelled while the rate was asked, and wanted again: the one on its way starts after all.
    m_cancelWhenStarted = false;
    m_stopWhenStarted = false;
    return;
  }
  if( m_askingPermission || m_askingBitrate )
    return;

  if( m_isRecording )
  {
    if( m_stopping )
    {
      m_startQueued = true;
      m_chatId = chat_id;
      setUser( user );
    }
    return;
  }
  m_chatId = chat_id;

  if( mp_microphoneAccess && mp_microphoneAccess->consent() != WindowsMicrophoneConsent::Verdict::Allowed )
  {
    emit microphonePermissionDenied();
    releaseUserWhenIdle(); // a queued start came here with its user set
    return;
  }

  const Qt::PermissionStatus status = m_backend.microphonePermission();

  if( status == Qt::PermissionStatus::Denied )
  {
    emit microphonePermissionDenied();
    releaseUserWhenIdle(); // a queued start came here with its user set
    return;
  }

  setUser( user );
  if( status == Qt::PermissionStatus::Undetermined )
  {
    m_askingPermission = true;
    m_backend.requestMicrophonePermission( this, [ this ]( bool granted )
    {
      m_askingPermission = false;
      if( granted )
        beginRecording();
      else
      {
        emit microphonePermissionDenied();
        releaseUserWhenIdle();
      }
    } );
    return;
  }

  beginRecording(); // already Granted
}

void VoiceRecorder::beginRecording()
{
  m_stopping = false;
  m_cancelled = false;
  m_startQueued = false;
  m_stopWhenStarted = false;
  m_cancelWhenStarted = false;
  const int configured_bitrate_bps = configuredBitrateBps();
  if( !m_bitrateChooser )
  {
    startBackend( configured_bitrate_bps, false );
    return;
  }
  m_askingBitrate = true;
  m_bitrateChooser( m_chatId, configured_bitrate_bps, this, [ this, configured_bitrate_bps ]( int bitrate_bps )
  {
    m_askingBitrate = false;
    startBackend( bitrate_bps, bitrate_bps < configured_bitrate_bps );
  } );
}

void VoiceRecorder::startBackend( int bitrate_bps, bool lowered )
{
  const bool stop_now = m_stopWhenStarted;
  const bool cancel_now = m_cancelWhenStarted;
  m_stopWhenStarted = false;
  m_cancelWhenStarted = false;
  if( cancel_now )
  {
    releaseUserWhenIdle();
    return; // discarded before a sound was taken: nothing to start, nothing to say
  }
  m_isRecording = m_backend.startRecording( bitrate_bps, lowered );

  if( !m_isRecording )
  {
    emit recordingFailed( tr( "No microphone is available for recording." ) );
    releaseUserWhenIdle();
    return;
  }
  if( stop_now )
    stop();
}

void VoiceRecorder::stop()
{
  if( m_askingBitrate )
  {
    m_stopWhenStarted = true;
    return;
  }
  if( !m_isRecording || m_stopping )
    return;

  m_stopping = true;
  m_backend.stopRecording();
}

void VoiceRecorder::cancel()
{
  if( m_askingBitrate )
  {
    m_cancelWhenStarted = true;
    return;
  }
  if( !m_isRecording )
    return;

  m_cancelled = true;
  m_startQueued = false; // a start() queued behind a stop() is a new recording the user no longer wants either
  if( m_stopping )
    return; // the confirmation on its way ends it, now as a discarded one

  m_stopping = true;
  m_backend.stopRecording();
}

void VoiceRecorder::discardPreview( const QUuid& token )
{
  m_heldOrder.removeOne( token );
  if( m_held.remove( token ) )
    qCDebug( lcUi ) << qPrintable( objectName() ) << "threw away the voice note held as" << token;
}

QByteArray VoiceRecorder::heldBytes( const QUuid& token ) const
{
  return m_held.value( token );
}

QString VoiceRecorder::heldName( const QUuid& token ) const
{
  const auto held = m_held.constFind( token );
  if( held == m_held.constEnd() )
    return QString();
  // ISO base media (the platform's AAC): a box size, then "ftyp"; anything else ours, Ogg/Opus.
  const bool is_m4a = held.value().size() >= 8 && held.value().mid( 4, 4 ) == "ftyp";
  return QStringLiteral( "voice-%1.%2" ).arg( token.toString( QUuid::WithoutBraces ), is_m4a ? QStringLiteral( "m4a" ) : QStringLiteral( "ogg" ) );
}

QByteArray VoiceRecorder::takeHeld( const QUuid& token )
{
  m_heldOrder.removeOne( token );
  return m_held.take( token );
}

void VoiceRecorder::onDurationChanged( qint64 duration_ms )
{
  if( m_cancelled )
    return; // a discarded recording's last ticks: the composer already left it, or shows the next one from zero

  emit durationChanged( duration_ms );

  if( m_isRecording && duration_ms >= static_cast<qint64>( maxDurationSeconds() ) * 1000 )
  {
    emit stoppedAtCap();
    stop(); // reached the configured cap -- keep whatever was captured, same as an explicit user-initiated stop
  }
}

void VoiceRecorder::onRecordingFinished( const QByteArray& bytes, qint64 duration_ms, const QByteArray& waveform )
{
  const bool cancelled = m_cancelled;
  const bool start_queued = m_startQueued;
  endRecording();

  if( !cancelled ) // a cancelled one's bytes simply go
  {
    const QUuid token = QUuid::createUuid();
    while( m_heldOrder.size() >= c_maxHeld )
    {
      const QUuid oldest = m_heldOrder.takeFirst();
      m_held.remove( oldest );
      qCWarning( lcUi ) << qPrintable( objectName() ) << "lets the voice note held as" << oldest << "go:" << c_maxHeld << "are held, none sent or thrown away";
    }
    m_held.insert( token, bytes );
    m_heldOrder.append( token );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "holds a voice note of" << duration_ms << "ms," << bytes.size() << "bytes, in memory as" << token;
    emit finished( token, duration_ms, waveform );
  }

  if( start_queued )
    start( m_chatId, m_user );
  else
    releaseUserWhenIdle();
}

void VoiceRecorder::onRecordingFailed( const QString& reason )
{
  const bool cancelled = m_cancelled;
  const bool start_queued = m_startQueued;
  endRecording();

  if( !cancelled )
    emit recordingFailed( reason ); // a discarded recording failing on its way out is no news to anyone

  if( start_queued )
    start( m_chatId, m_user );
  else
    releaseUserWhenIdle();
}

void VoiceRecorder::endRecording()
{
  m_isRecording = false;
  m_stopping = false;
  m_cancelled = false;
  m_startQueued = false;
}
