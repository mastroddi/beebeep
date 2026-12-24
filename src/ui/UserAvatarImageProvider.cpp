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

#include "UserAvatarImageProvider.h"

#include "Avatar.h"
#include "CoreClient.h"

#include <QPainter>
#include <QSvgRenderer>
#include <QUrl>

#include <algorithm>

namespace
{

constexpr int c_fallbackAvatarSize = 64;

/** The least share of its square an inset avatar takes (the id's fifth part): below it the id is read as no inset. */
constexpr int c_minAvatarSharePercent = 50;

/** @brief m_decodedAvatars' capacity, in KiB: 32 MiB, about thirty 512x512 avatars. */
constexpr qsizetype c_decodedAvatarCacheKiB = 32 * 1024;

/**
 * The room of whoever is online now (ID_DEFAULT_CHAT) has no UserMedia
 * avatar of its own to fall back to a generated placeholder from -- its
 * membership is live/derived, never a real photo anyone sets (see
 * GroupManager's own class comment) -- so it gets a fixed avatar instead:
 * a signal sent out from the centre to everyone around, in honey on no
 * background. **The same honey in both themes**: chosen for its look;
 * the room's title beside it is what names it. Rendered via QSvgRenderer, not QImage's
 * own SVG-plugin loading path, for crisp scaling to whatever target_size a
 * caller actually asked for rather than trusting a plugin's own default
 * rasterization size.
 */
QImage renderDefaultChatIcon( const QSize& target_size )
{
  QImage image( target_size, QImage::Format_ARGB32_Premultiplied );
  image.fill( Qt::transparent );

  QSvgRenderer renderer( QStringLiteral( ":/icons/default-chat-signal.svg" ) );
  QPainter painter( &image );
  renderer.render( &painter );

  return image;
}

} // anonymous namespace

UserAvatarImageProvider::UserAvatarImageProvider( CoreClient& client )
 : QQuickImageProvider( QQuickImageProvider::Image ),
   m_client( client ),
   m_decodedAvatars( c_decodedAvatarCacheKiB )
{
}

QImage UserAvatarImageProvider::decodedAvatar( const UserMedia& avatar_media )
{
  if( const QImage* cached = m_decodedAvatars.object( avatar_media.hash() ) )
    return *cached;

  const QImage decoded = QImage::fromData( avatar_media.thumbnailPng(), "PNG" );
  if( decoded.isNull() )
    return decoded;

  const qsizetype cost_kib = std::max<qsizetype>( 1, decoded.sizeInBytes() / 1024 );
  m_decodedAvatars.insert( avatar_media.hash(), new QImage( decoded ), cost_kib );
  return decoded;
}

QString UserAvatarImageProvider::idOf( VNumber numeric_id, const QString& fallback_name, const QString& fallback_color_hex )
{
  return QString::number( numeric_id ) + QLatin1String( "/0/" ) + QString::fromLatin1( QUrl::toPercentEncoding( fallback_name ) ) + QLatin1Char( '/' )
    + QString::fromLatin1( QUrl::toPercentEncoding( fallback_color_hex ) );
}

QImage UserAvatarImageProvider::requestImage( const QString& id, QSize* size, const QSize& requestedSize )
{
  const QStringList parts = id.split( QLatin1Char( '/' ) );
  const VNumber numeric_id = parts.size() > 0 ? parts.at( 0 ).toULongLong() : ID_INVALID;
  // parts.at( 1 ), the cache-busting version, is deliberately never read -- see this class's own doc comment.
  const QString display_name = parts.size() > 2 ? QUrl::fromPercentEncoding( parts.at( 2 ).toUtf8() ) : QString();
  const QString color_hex = parts.size() > 3 ? QUrl::fromPercentEncoding( parts.at( 3 ).toUtf8() ) : QString();
  // The share of the square the avatar takes, centred in a transparent
  // margin: 100 (the whole square) when absent or out of range.
  const int share_percent = parts.size() > 4 ? parts.at( 4 ).toInt() : 100;
  // "initials": a person's generated avatar even where they set a photo (ListPhotosSetting); a group keeps its picture.
  // "group": a group's placeholder for a group not made yet (New group's preview), which no lookup can find.
  const QString kind = parts.size() > 5 ? parts.at( 5 ) : QString();
  const bool initials_only = kind == QLatin1String( "initials" );
  bool is_group = kind == QLatin1String( "group" );

  const QSize target_size = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize( c_fallbackAvatarSize, c_fallbackAvatarSize );

  if( numeric_id == ID_DEFAULT_CHAT )
  {
    const QImage default_chat_icon = renderDefaultChatIcon( target_size );
    if( size )
      *size = default_chat_icon.size();
    return default_chat_icon;
  }

  // Group ids and User ids are minted from one shared VNumberManager
  // counter, so a custom group's never collides with a person's -- checking
  // it first, then User, is an unambiguous, complete resolution. **A private
  // chat is the exception**: a Group of its own kind under its person's id,
  // with no picture of its own, so it is read as the person, never as a group.
  const std::shared_ptr<const CoreState> state = m_client.sharedState();
  UserMedia avatar_media;
  const Group group = state->users().findGroup( numeric_id );
  if( group.isValid() && group.groupType() != Group::PrivateGroup )
  {
    avatar_media = group.avatar();
    is_group = true;
  }
  else
  {
    const User user = state->users().findUser( numeric_id );
    if( user.isValid() && !initials_only )
      avatar_media = user.avatar().avatar();
  }

  const QImage decoded_avatar = ( avatar_media.isValid() && avatar_media.isPhoto() ) ? decodedAvatar( avatar_media ) : QImage();
  const bool inset = share_percent >= c_minAvatarSharePercent && share_percent < 100;
  const QSize avatar_size = inset ? ( QSizeF( target_size ) * ( share_percent / 100.0 ) ).toSize() : target_size;
  const QImage avatar = !decoded_avatar.isNull()
    ? Avatar::generate( decoded_avatar, avatar_size )
    : is_group ? Avatar::generateGroup( color_hex, avatar_size )
    : Avatar::generate( display_name, color_hex, avatar_size );

  QImage image = avatar;
  if( inset )
  {
    image = QImage( target_size, QImage::Format_ARGB32_Premultiplied );
    image.fill( Qt::transparent );
    QPainter painter( &image );
    painter.drawImage( ( target_size.width() - avatar.width() ) / 2, ( target_size.height() - avatar.height() ) / 2, avatar );
  }

  if( size )
    *size = image.size();

  return image;
}
