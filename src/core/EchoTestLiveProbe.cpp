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


#include "EchoTestLiveProbe.h"
#include "LiveChannel.h"
#include "PluginHostInterface.h"

#include <QDeadlineTimer>
#include <QJsonArray>
#include <QRandomGenerator>
#include <QTimer>
#include <QtEndian>

#include <algorithm>
#include <cmath>

namespace
{
constexpr char c_magic[] = "BBPR";

/** @brief The value at fraction q (0..1) of sorted, nearest rank. */
qint64 percentile( const QList<qint64>& sorted, double q )
{
  if( sorted.isEmpty() )
    return -1;
  const qsizetype rank = static_cast<qsizetype>( std::ceil( q * static_cast<double>( sorted.size() ) ) ) - 1;
  return sorted.at( std::clamp<qsizetype>( rank, 0, sorted.size() - 1 ) );
}
} // anonymous namespace

EchoTestLiveProbe::EchoTestLiveProbe( PluginHostInterface* host, QObject* parent )
 : QObject( parent ),
   mp_host( host ),
   mp_sendTimer( new QTimer( this ) ),
   mp_silenceTimer( new QTimer( this ) ),
   m_mediaMsecs( []() { return QDeadlineTimer::current( Qt::PreciseTimer ).deadline(); } )
{
  setObjectName( QStringLiteral( "EchoTestLiveProbe" ) );
  mp_sendTimer->setTimerType( Qt::PreciseTimer );
  connect( mp_sendTimer, &QTimer::timeout, this, &EchoTestLiveProbe::sendNext );
  mp_silenceTimer->setSingleShot( true );
  mp_silenceTimer->setInterval( c_reportAfterSilenceMsecs );
  connect( mp_silenceTimer, &QTimer::timeout, this, &EchoTestLiveProbe::report );
}

void EchoTestLiveProbe::setMediaClock( std::function<qint64()> media_msecs )
{
  m_mediaMsecs = std::move( media_msecs );
}

bool EchoTestLiveProbe::start( int frames, int rate_hz, int bytes )
{
  LiveChannel* channel = mp_host->liveChannel();
  if( channel == nullptr || mp_sendTimer->isActive() || frames <= 0 || rate_hz <= 0 || rate_hz > 1000
      || bytes < c_minFrameBytes || bytes > channel->maxPayloadBytes() )
    return false;
  m_probeId = QRandomGenerator::global()->generate();
  m_frameCount = static_cast<quint32>( frames );
  m_nextIndex = 0;
  m_framesTaken = 0;
  m_frameBytes = bytes;
  mp_sendTimer->start( std::max( 1, 1000 / rate_hz ) );
  sendNext(); // the first at once
  return true;
}

void EchoTestLiveProbe::sendNext()
{
  LiveChannel* channel = mp_host->liveChannel();
  if( channel == nullptr || m_nextIndex >= m_frameCount )
  {
    mp_sendTimer->stop();
    return;
  }
  QByteArray frame( m_frameBytes, '\0' );
  uchar* out = reinterpret_cast<uchar*>( frame.data() );
  std::copy_n( c_magic, 4, frame.data() );
  qToBigEndian<quint32>( m_probeId, out + 4 );
  qToBigEndian<quint32>( m_nextIndex, out + 8 );
  qToBigEndian<quint32>( m_frameCount, out + 12 );
  if( channel->send( c_streamId, frame ) )
    ++m_framesTaken;
  ++m_nextIndex;
  if( m_nextIndex >= m_frameCount )
  {
    mp_sendTimer->stop();
    emit sendingFinished( QJsonObject{ { "sessionId", mp_host->sessionId().toString( QUuid::WithoutBraces ) },
                                       { "probeId", static_cast<qint64>( m_probeId ) },
                                       { "frames", static_cast<qint64>( m_frameCount ) },
                                       { "sent", static_cast<qint64>( m_framesTaken ) } } );
  }
}

void EchoTestLiveProbe::onFrame( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes )
{
  Q_UNUSED( sequence )
  if( stream_id != c_streamId || bytes.size() < c_minFrameBytes || !bytes.startsWith( QByteArrayView( c_magic, 4 ) ) )
    return;
  const uchar* in = reinterpret_cast<const uchar*>( bytes.constData() );
  const quint32 probe_id = qFromBigEndian<quint32>( in + 4 );
  const quint32 index = qFromBigEndian<quint32>( in + 8 );
  const quint32 count = qFromBigEndian<quint32>( in + 12 );
  if( count == 0 || index >= count || count > c_maxRecordedFrames )
    return;

  if( !m_receiving || probe_id != m_incomingProbeId || from != m_from )
  {
    if( m_receiving )
      report(); // a new probe: the last one's account first
    m_receiving = true;
    m_from = from;
    m_incomingProbeId = probe_id;
    m_expected = count;
    m_received = 0;
    m_outOfOrder = 0;
    m_highestIndex = 0;
    m_delaysMsecs.clear();
    m_delaysMsecs.reserve( static_cast<qsizetype>( count ) );
  }
  if( m_received >= m_expected )
    return; // more frames than the probe announced: a duplicate stream, not counted
  if( m_received > 0 && index < m_highestIndex )
    ++m_outOfOrder;
  m_highestIndex = std::max( m_highestIndex, index );
  ++m_received;
  // Modulo 2^32 on both sides: the difference is right across a wrap of the 32-bit timestamp.
  const quint32 now = static_cast<quint32>( static_cast<quint64>( m_mediaMsecs() ) & 0xFFFFFFFFu );
  m_delaysMsecs.append( static_cast<qint32>( now - timestamp_msecs ) );

  if( index + 1 == count )
    report();
  else
    mp_silenceTimer->start();
}

void EchoTestLiveProbe::report()
{
  mp_silenceTimer->stop();
  if( !m_receiving )
    return;
  m_receiving = false;
  QList<qint64> sorted = m_delaysMsecs;
  std::sort( sorted.begin(), sorted.end() );
  double mean = 0.0;
  for( const qint64 delay : std::as_const( sorted ) )
    mean += static_cast<double>( delay );
  mean = sorted.isEmpty() ? -1.0 : mean / static_cast<double>( sorted.size() );

  const QJsonObject delays{ { "min", sorted.isEmpty() ? -1 : sorted.first() },
                            { "p50", percentile( sorted, 0.50 ) },
                            { "p90", percentile( sorted, 0.90 ) },
                            { "p99", percentile( sorted, 0.99 ) },
                            { "max", sorted.isEmpty() ? -1 : sorted.last() },
                            { "mean", mean } };
  const QJsonObject result{ { "sessionId", mp_host->sessionId().toString( QUuid::WithoutBraces ) },
                            { "fromUuid", m_from.toString( QUuid::WithoutBraces ) },
                            { "probeId", static_cast<qint64>( m_incomingProbeId ) },
                            { "expected", static_cast<qint64>( m_expected ) },
                            { "received", static_cast<qint64>( m_received ) },
                            { "lost", static_cast<qint64>( m_expected > m_received ? m_expected - m_received : 0 ) },
                            { "outOfOrder", static_cast<qint64>( m_outOfOrder ) },
                            { "delayMsecs", delays },
                            { "path", liveChannelPathName( mp_host->pathTo( m_from ).channel ) } };
  emit reportReady( result );
}
