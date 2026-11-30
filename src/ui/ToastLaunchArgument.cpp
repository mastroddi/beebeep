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

#include "ToastLaunchArgument.h"

#include <QStringList>

namespace
{

constexpr auto c_chatKey = "chat";
constexpr auto c_messageKey = "message";
constexpr qsizetype c_maximumArgumentLength = 256; // ours is under 80: anything longer is not ours

} // anonymous namespace

QString ToastLaunchArgument::build( VNumber chat_id, const QUuid& message_uuid )
{
  if( chat_id == ID_INVALID )
    return QString();
  QString argument = QStringLiteral( "%1=%2" ).arg( QLatin1String( c_chatKey ) ).arg( chat_id );
  if( !message_uuid.isNull() )
    argument += QStringLiteral( "&%1=%2" ).arg( QLatin1String( c_messageKey ), message_uuid.toString( QUuid::WithoutBraces ) );
  return argument;
}

bool ToastLaunchArgument::parse( const QString& argument, VNumber* p_chat_id, QUuid* p_message_uuid )
{
  VNumber chat_id = ID_INVALID;
  QUuid message_uuid;
  if( argument.size() > c_maximumArgumentLength )
    return false;

  if( !argument.isEmpty() )
  {
    bool chat_seen = false;
    for( const QString& pair : argument.split( QLatin1Char( '&' ) ) )
    {
      const qsizetype equals = pair.indexOf( QLatin1Char( '=' ) );
      if( equals <= 0 )
        return false;
      const QString key = pair.left( equals );
      const QString value = pair.mid( equals + 1 );
      if( key == QLatin1String( c_chatKey ) )
      {
        bool ok = false;
        chat_id = value.toULongLong( &ok );
        if( !ok || chat_id == ID_INVALID || chat_seen )
          return false;
        chat_seen = true;
      }
      else if( key == QLatin1String( c_messageKey ) )
      {
        message_uuid = QUuid::fromString( value );
        if( message_uuid.isNull() )
          return false;
      }
      // Another key: a newer version's, ignored.
    }
    if( !chat_seen )
      return false;
  }

  if( p_chat_id )
    *p_chat_id = chat_id;
  if( p_message_uuid )
    *p_message_uuid = message_uuid;
  return true;
}
