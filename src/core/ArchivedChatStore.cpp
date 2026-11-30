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

#include "ArchivedChatStore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>

#include <algorithm>

namespace
{
constexpr auto c_settingsKey = "Chat/ArchivedChats";
}

namespace ArchivedChatStore
{

QSet<VNumber> loadAll( QSettings& settings )
{
  QSet<VNumber> archived_chat_ids;

  const QByteArray raw_json = settings.value( QLatin1String( c_settingsKey ) ).toByteArray();
  if( raw_json.isEmpty() )
    return archived_chat_ids;

  const QJsonArray json_array = QJsonDocument::fromJson( raw_json ).array();
  for( const QJsonValue& value : json_array )
  {
    const VNumber chat_id = static_cast<VNumber>( value.toVariant().toULongLong() );
    if( chat_id != ID_INVALID )
      archived_chat_ids.insert( chat_id );
  }

  return archived_chat_ids;
}

void save( QSettings& settings, const QSet<VNumber>& archived_chat_ids )
{
  // Sorted, so the same set always writes the same text.
  QList<VNumber> sorted_ids( archived_chat_ids.cbegin(), archived_chat_ids.cend() );
  std::ranges::sort( sorted_ids );

  QJsonArray json_array;
  for( const VNumber chat_id : sorted_ids )
    json_array.append( static_cast<VNumberToJson>( chat_id ) );

  settings.setValue( QLatin1String( c_settingsKey ), QJsonDocument( json_array ).toJson( QJsonDocument::Compact ) );
}

} // namespace ArchivedChatStore
