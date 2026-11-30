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


#include "ScreenShareTileClassifier.h"
#include "ScreenShareImageCodec.h"

#include <QSet>

#include <algorithm>

ScreenShareTileClassifier::ScreenShareTileClassifier( const ScreenShareConfig& config, const QImage& frame, const Memo& memo, bool video )
  : m_config( config )
  , m_frame( frame )
  , m_memo( memo )
  , m_video( video )
{
}

ScreenShareTileClassifier::MemoKey ScreenShareTileClassifier::memoKey( quint64 hash, ScreenShareCodec codec, int quality_or_limit )
{
  return { hash, static_cast<quint16>( ( static_cast<quint16>( codec ) << 8 ) | static_cast<quint16>( std::clamp( quality_or_limit, 0, 255 ) ) ) };
}

ScreenShareTileChoice ScreenShareTileClassifier::choose( const QRect& rect, quint64 hash, bool moving, bool refresh, quint32 codecs ) const
{
  ScreenShareTileChoice choice;
  const int limit = moving ? m_config.paletteColorsMoving : m_config.paletteColorsStill;
  const QByteArray indexed = ( codecs & screenShareCodecBit( ScreenShareCodec::IndexedZlib ) ) != 0
    ? bytes( choice, rect, hash, ScreenShareCodec::IndexedZlib, limit ) : QByteArray();
  if( ( codecs & screenShareCodecBit( ScreenShareCodec::Webp ) ) != 0 )
  {
    chooseWebp( choice, rect, hash, moving, refresh, indexed );
    return choice;
  }
  if( !indexed.isEmpty() )
  {
    choice.kind = ScreenShareTileChoice::Kind::Indexed;
    choice.operation = ScreenShareOperation::image( rect, ScreenShareCodec::IndexedZlib, ScreenShareQuality::Lossless, indexed );
    return choice;
  }
  if( ( codecs & screenShareCodecBit( ScreenShareCodec::Jpeg ) ) == 0 )
  {
    // A viewer without JPEG (none in v1): lossless all the way.
    choice.kind = ScreenShareTileChoice::Kind::Png;
    choice.operation = ScreenShareOperation::image( rect, ScreenShareCodec::Png, ScreenShareQuality::Lossless, bytes( choice, rect, hash, ScreenShareCodec::Png, 0 ) );
    return choice;
  }
  const int quality = moving ? m_config.jpegQualityMoving : m_config.jpegQualityStill;
  choice.lossy = moving;
  choice.kind = moving ? ScreenShareTileChoice::Kind::JpegMoving : ScreenShareTileChoice::Kind::JpegStill;
  choice.operation = ScreenShareOperation::image( rect, ScreenShareCodec::Jpeg, moving ? ScreenShareQuality::Moving : ScreenShareQuality::Still,
                                                  bytes( choice, rect, hash, ScreenShareCodec::Jpeg, quality ) );
  return choice;
}

void ScreenShareTileClassifier::chooseWebp( ScreenShareTileChoice& choice, const QRect& rect, quint64 hash, bool moving, bool refresh, const QByteArray& indexed ) const
{
  QByteArray lossy_moving;
  if( !indexed.isEmpty() )
  {
    if( moving )
      lossy_moving = bytes( choice, rect, hash, ScreenShareCodec::Webp, m_config.webpQualityMoving );
    if( !moving || lossy_moving.isEmpty() || indexed.size() <= lossy_moving.size() )
    {
      choice.kind = ScreenShareTileChoice::Kind::Indexed;
      choice.operation = ScreenShareOperation::image( rect, ScreenShareCodec::IndexedZlib, ScreenShareQuality::Lossless, indexed );
      return;
    }
  }
  else
  {
    // **Deliberately a ratio, not a colour count**: anti-aliased text and a photograph both pass 256 colours; what
    // tells them apart is how much exactness costs. The count only spares the lossless trial where it never wins.
    const bool trial = refresh || ( !( m_video && moving ) && !isPastColors( rect, m_config.webpTrialColors ) );
    const QByteArray lossless = trial ? bytes( choice, rect, hash, ScreenShareCodec::Webp, ScreenShareImageCodec::c_webpLossless ) : QByteArray();
    if( !refresh )
      lossy_moving = bytes( choice, rect, hash, ScreenShareCodec::Webp, m_config.webpQualityMoving );
    if( !lossless.isEmpty()
        && ( refresh || lossy_moving.isEmpty()
             || static_cast<double>( lossless.size() ) <= m_config.webpLossyRatio * static_cast<double>( lossy_moving.size() ) ) )
    {
      choice.kind = ScreenShareTileChoice::Kind::Webp;
      choice.operation = ScreenShareOperation::image( rect, ScreenShareCodec::Webp, ScreenShareQuality::Lossless, lossless );
      return;
    }
  }
  choice.lossy = true;
  choice.kind = ScreenShareTileChoice::Kind::WebpLossy;
  const QByteArray lossy = moving ? lossy_moving : bytes( choice, rect, hash, ScreenShareCodec::Webp, m_config.webpQualityStill );
  choice.operation = ScreenShareOperation::image( rect, ScreenShareCodec::Webp, moving ? ScreenShareQuality::Moving : ScreenShareQuality::Still, lossy );
}

QByteArray ScreenShareTileClassifier::bytes( ScreenShareTileChoice& choice, const QRect& rect, quint64 hash, ScreenShareCodec codec, int quality_or_limit ) const
{
  const MemoKey key = memoKey( hash, codec, quality_or_limit );
  const auto found = m_memo.constFind( key );
  if( found != m_memo.constEnd() )
  {
    ++choice.memoHits;
    return found.value();
  }
  for( const auto& [ encoded_key, encoded ] : std::as_const( choice.encoded ) )
  {
    if( encoded_key == key )
      return encoded;
  }
  const QImage tile = m_frame.copy( rect );
  QByteArray encoded;
  switch( codec )
  {
  case ScreenShareCodec::IndexedZlib:
    encoded = ScreenShareImageCodec::encodeIndexed( tile, quality_or_limit );
    break;
  case ScreenShareCodec::Jpeg:
    encoded = ScreenShareImageCodec::encodeJpeg( tile, quality_or_limit );
    break;
  case ScreenShareCodec::Png:
    encoded = ScreenShareImageCodec::encodePng( tile );
    break;
  case ScreenShareCodec::Webp:
    encoded = ScreenShareImageCodec::encodeWebp( tile, quality_or_limit );
    break;
  case ScreenShareCodec::NumCodecs:
    break;
  }
  choice.encoded.append( { key, encoded } );
  return encoded;
}

bool ScreenShareTileClassifier::isPastColors( const QRect& rect, int limit ) const
{
  QSet<quint32> seen;
  seen.reserve( limit + 1 );
  for( int y = rect.top(); y <= rect.bottom(); ++y )
  {
    const auto* line = reinterpret_cast<const quint32*>( m_frame.constScanLine( y ) );
    for( int x = rect.left(); x <= rect.right(); ++x )
    {
      seen.insert( line[ x ] | 0xFF000000u );
      if( seen.size() > limit )
        return true;
    }
  }
  return false;
}
