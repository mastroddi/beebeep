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

#include "VoicePlaybackController.h"
#include "VoiceRecorder.h"
#include "CoreClient.h"
#include "Log.h"

#include <QSettings>

#include <algorithm>
#include <array>

namespace
{
constexpr auto c_playbackRateSettingsKey = "VoiceMessage/PlaybackRate";
constexpr std::array<qreal, 3> c_playbackRates = { 1.0, 1.5, 2.0 };

/** @brief The index of rate in c_playbackRates, or 0 (1x) for anything else -- a hand-edited settings file included. */
std::size_t playbackRateIndex( qreal rate )
{
  const auto it = std::find_if( c_playbackRates.cbegin(), c_playbackRates.cend(), [ rate ]( qreal candidate ) { return qFuzzyCompare( candidate, rate ); } );
  return it == c_playbackRates.cend() ? 0 : static_cast<std::size_t>( std::distance( c_playbackRates.cbegin(), it ) );
}
}

VoicePlaybackController::VoicePlaybackController( CoreClient& core_client, QSettings& settings, QObject* parent )
  : QObject( parent )
  , m_coreClient( core_client )
  , m_settings( settings )
{
  setObjectName( QStringLiteral( "VoicePlaybackController" ) );

  m_player.setAudioOutput( &m_audioOutput );

  m_playbackRate = c_playbackRates.at( playbackRateIndex( m_settings.value( QLatin1String( c_playbackRateSettingsKey ), 1.0 ).toDouble() ) );
  m_player.setPlaybackRate( m_playbackRate );
  if( m_player.pitchCompensationAvailability() == QMediaPlayer::PitchCompensationAvailability::Available )
    m_player.setPitchCompensation( true );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "plays voice notes at" << m_playbackRate << "x, pitch compensation:" << m_player.pitchCompensationAvailability();

  connect( &m_coreClient, &CoreClient::voiceMessagePlaybackBytesReady, this, &VoicePlaybackController::onPlaybackBytesReady );

  connect( &m_player, &QMediaPlayer::positionChanged, this, &VoicePlaybackController::positionChanged );
  connect( &m_player, &QMediaPlayer::durationChanged, this, &VoicePlaybackController::durationChanged );
  connect( &m_player, &QMediaPlayer::playbackStateChanged, this, &VoicePlaybackController::isPlayingChanged );

  connect( &m_player, &QMediaPlayer::mediaStatusChanged, this, &VoicePlaybackController::onMediaStatusChanged );
  // A note that does not play must say why in the log: the bubble shows nothing.
  connect( &m_player, &QMediaPlayer::errorOccurred, this, [ this ]( QMediaPlayer::Error error, const QString& error_string )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot play voice message" << m_currentMessageUuid << "--" << error << error_string;
  } );
}

VoicePlaybackController::~VoicePlaybackController()
{
  m_player.stop();
  m_player.setSourceDevice( nullptr );
  m_player.setAudioOutput( nullptr );
}

QUrl VoicePlaybackController::formatHintFor( const QByteArray& audio_bytes )
{
  // ISO base media (an m4a): a box size, then "ftyp".
  if( audio_bytes.size() >= 8 && audio_bytes.mid( 4, 4 ) == "ftyp" )
    return QUrl( QStringLiteral( "voice.m4a" ) );
  if( audio_bytes.startsWith( "OggS" ) )
    return QUrl( QStringLiteral( "voice.opus" ) );
  if( audio_bytes.size() >= 12 && audio_bytes.startsWith( "RIFF" ) && audio_bytes.mid( 8, 4 ) == "WAVE" )
    return QUrl( QStringLiteral( "voice.wav" ) );
  return QUrl();
}

QUuid VoicePlaybackController::currentMessageUuid() const noexcept
{
  return m_currentMessageUuid;
}

bool VoicePlaybackController::isPlaying() const
{
  return m_player.playbackState() == QMediaPlayer::PlayingState;
}

qint64 VoicePlaybackController::positionMs() const
{
  return m_player.position();
}

qint64 VoicePlaybackController::durationMs() const
{
  return m_player.duration();
}

qreal VoicePlaybackController::playbackRate() const noexcept
{
  return m_playbackRate;
}

void VoicePlaybackController::togglePlayback( const QUuid& message_uuid, const QByteArray& content_hash )
{
  if( message_uuid == m_currentMessageUuid )
  {
    if( isPlaying() )
      m_player.pause();
    else
      m_player.play();
    return;
  }

  load( message_uuid, content_hash, 0 );
}

void VoicePlaybackController::playFrom( const QUuid& message_uuid, const QByteArray& content_hash, qint64 position_ms )
{
  if( message_uuid == m_currentMessageUuid && m_pendingContentHash.isEmpty() )
  {
    m_player.setPosition( position_ms );
    if( !isPlaying() )
      m_player.play();
    return;
  }

  if( message_uuid == m_currentMessageUuid )
  {
    m_pendingStartPositionMs = position_ms; // still fetching -- the fetch's own reply starts it there
    return;
  }

  load( message_uuid, content_hash, position_ms );
}

void VoicePlaybackController::cyclePlaybackRate()
{
  m_playbackRate = c_playbackRates.at( ( playbackRateIndex( m_playbackRate ) + 1 ) % c_playbackRates.size() );
  m_player.setPlaybackRate( m_playbackRate );
  m_settings.setValue( QLatin1String( c_playbackRateSettingsKey ), m_playbackRate );
  emit playbackRateChanged();
}

void VoicePlaybackController::load( const QUuid& message_uuid, const QByteArray& content_hash, qint64 start_position_ms )
{
  m_player.stop();
  m_currentMessageUuid = message_uuid;
  m_pendingContentHash = content_hash;
  m_pendingStartPositionMs = start_position_ms;
  emit currentMessageChanged();

  qCDebug( lcUi ) << qPrintable( objectName() ) << "fetching voice message" << message_uuid << "content" << content_hash.toHex().left( 16 );
  m_coreClient.requestVoiceMessagePlaybackBytes( content_hash );
}

void VoicePlaybackController::onMediaStatusChanged( QMediaPlayer::MediaStatus status )
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "voice message" << m_currentMessageUuid << status;
  if( ( status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia ) && m_pendingStartPositionMs > 0 )
  {
    m_player.setPosition( m_pendingStartPositionMs );
    m_pendingStartPositionMs = 0;
    return;
  }

  if( status != QMediaPlayer::EndOfMedia )
    return;

  // Played to its end: unload, so the bubble returns to its idle look (see
  // this class's own comment). QMediaPlayer only stops at the end -- it
  // never rewinds position() to 0 on its own.
  m_player.setPosition( 0 );
  m_currentMessageUuid = QUuid();
  emit currentMessageChanged();
}

void VoicePlaybackController::onPlaybackBytesReady( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok )
{
  if( content_hash != m_pendingContentHash )
    return; // stale, or some other component's own fetch -- see this method's own doc comment

  m_pendingContentHash.clear();

  if( !ok )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no audio for voice message" << m_currentMessageUuid << "-- its bytes could not be read";
    return;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "plays voice message" << m_currentMessageUuid << "," << plaintext_bytes.size() << "bytes";
  playBytes( plaintext_bytes, m_playbackRate );
}

void VoicePlaybackController::playBytes( const QByteArray& audio_bytes, qreal rate )
{
  // Detach the player first: QMediaPlayer::setSourceDevice() ignores a
  // device pointer equal to the current one, and m_audioBuffer is reused
  // for every note -- without this, the second note tapped replays the
  // first one's audio.
  m_player.setSourceDevice( nullptr );

  // Never written to disk, not even transiently -- m_currentAudioBytes is
  // the sole backing store QBuffer wraps, replacing whatever the previous
  // bubble's own playback left there.
  m_audioBuffer.close();
  m_currentAudioBytes = audio_bytes;
  m_audioBuffer.setBuffer( &m_currentAudioBytes );
  m_audioBuffer.open( QIODevice::ReadOnly );

  // On the person's speaker, read as each note starts: one chosen meanwhile is the next note's.
  if( m_deviceProvider )
    m_audioOutput.setDevice( m_deviceProvider() );
  m_player.setPlaybackRate( rate );
  m_player.setSourceDevice( &m_audioBuffer, formatHintFor( m_currentAudioBytes ) );
  m_player.play();
}

void VoicePlaybackController::togglePreview( const QUuid& token )
{
  if( token == m_currentMessageUuid && m_pendingContentHash.isEmpty() )
  {
    if( isPlaying() )
      m_player.pause();
    else
      m_player.play();
    return;
  }
  playPreviewFrom( token, 0 );
}

void VoicePlaybackController::playPreviewFrom( const QUuid& token, qint64 position_ms )
{
  if( token == m_currentMessageUuid && m_pendingContentHash.isEmpty() )
  {
    m_player.setPosition( position_ms );
    if( !isPlaying() )
      m_player.play();
    return;
  }
  const QByteArray held = mp_voiceRecorder ? mp_voiceRecorder->heldBytes( token ) : QByteArray();
  if( held.isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no recording held as" << token << "to play";
    return;
  }
  m_player.stop();
  m_currentMessageUuid = token;
  m_pendingContentHash.clear(); // a note still fetching is no longer wanted
  m_pendingStartPositionMs = position_ms;
  emit currentMessageChanged();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "plays the recording held as" << token << "," << held.size() << "bytes";
  playBytes( held, 1.0 ); // a preview is heard as it was said
}

void VoicePlaybackController::stopPreview( const QUuid& token )
{
  if( token.isNull() || token != m_currentMessageUuid )
    return;
  m_player.stop();
  m_player.setSourceDevice( nullptr );
  m_currentMessageUuid = QUuid();
  emit currentMessageChanged();
}

void VoicePlaybackController::seek( qint64 position_ms )
{
  if( m_currentMessageUuid.isNull() )
    return;

  m_player.setPosition( position_ms );
}
