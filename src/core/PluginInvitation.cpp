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


#include "PluginInvitation.h"
#include "HttpsAddress.h"

QJsonObject PluginInvitation::toJsonObject() const
{
  QJsonObject json;
  json["sessionId"] = sessionId.toString( QUuid::WithoutBraces );
  json["pluginId"] = pluginId;
  json["pluginVersion"] = static_cast<qint64>( pluginVersion );
  json["pluginName"] = pluginName;
  json["modeId"] = modeId;
  json["modeName"] = modeName;
  json["storeUrl"] = storeUrl;
  json["seats"] = static_cast<qint64>( seats );
  json["expiresAt"] = expiresAt.isValid() ? expiresAt.toMSecsSinceEpoch() : qint64( 0 );
  if( category.has_value() )
    json["category"] = static_cast<int>( *category );
  if( continuesSession )
    json["continues"] = true;
  return json;
}

PluginInvitation PluginInvitation::fromJsonObject( const QJsonObject& json )
{
  PluginInvitation invitation;
  invitation.sessionId = QUuid::fromString( json["sessionId"].toString() );
  invitation.pluginId = json["pluginId"].toString();
  invitation.pluginVersion = static_cast<quint32>( json["pluginVersion"].toInteger() );
  invitation.pluginName = json["pluginName"].toString();
  invitation.modeId = json["modeId"].toString();
  invitation.modeName = json["modeName"].toString();
  invitation.storeUrl = json["storeUrl"].toString();
  if( !HttpsAddress::isValid( invitation.storeUrl ) ) // a row saved before the address was checked on arrival
    invitation.storeUrl.clear();
  invitation.seats = static_cast<quint32>( json["seats"].toInteger( 2 ) );
  const qint64 expires_msecs = json["expiresAt"].toInteger();
  if( expires_msecs != 0 )
    invitation.expiresAt = QDateTime::fromMSecsSinceEpoch( expires_msecs );
  const QJsonValue category_value = json["category"];
  if( category_value.isDouble() && category_value.toInt() >= 0 && category_value.toInt() < static_cast<int>( PluginManifest::Category::NumCategories ) )
    invitation.category = static_cast<PluginManifest::Category>( category_value.toInt() );
  invitation.continuesSession = json["continues"].toBool();
  return invitation;
}
