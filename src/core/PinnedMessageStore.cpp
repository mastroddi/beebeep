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

#include "PinnedMessageStore.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace
{
constexpr auto c_settingsKey = "Chat/PinnedMessages";
}

namespace PinnedMessageStore
{

QHash<VNumber, QUuid> loadAll( QSettings& settings )
{
  QHash<VNumber, QUuid> pinned_message_by_chat_id;

  const QByteArray raw_json = settings.value( QLatin1String( c_settingsKey ) ).toByteArray();
  if( raw_json.isEmpty() )
    return pinned_message_by_chat_id;

  const QJsonObject json_obj = QJsonDocument::fromJson( raw_json ).object();
  for( auto it = json_obj.constBegin(); it != json_obj.constEnd(); ++it )
  {
    const VNumber chat_id = static_cast<VNumber>( it.key().toULongLong() );
    const QUuid message_uuid = QUuid::fromString( it.value().toString() );
    if( chat_id != ID_INVALID && !message_uuid.isNull() )
      pinned_message_by_chat_id.insert( chat_id, message_uuid );
  }

  return pinned_message_by_chat_id;
}

void save( QSettings& settings, const QHash<VNumber, QUuid>& pinned_message_by_chat_id )
{
  QJsonObject json_obj;
  for( auto it = pinned_message_by_chat_id.constBegin(); it != pinned_message_by_chat_id.constEnd(); ++it )
    json_obj[ QString::number( static_cast<VNumberToJson>( it.key() ) ) ] = it.value().toString( QUuid::WithoutBraces );

  settings.setValue( QLatin1String( c_settingsKey ), QJsonDocument( json_obj ).toJson( QJsonDocument::Compact ) );
}

} // namespace PinnedMessageStore
