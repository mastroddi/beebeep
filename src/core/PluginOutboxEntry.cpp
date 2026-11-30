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


#include "PluginOutboxEntry.h"

QJsonObject PluginOutboxEntry::toJsonObject() const
{
  QJsonObject json;
  json["sessionId"] = sessionId.toString( QUuid::WithoutBraces );
  json["recipientId"] = recipientId.toString( QUuid::WithoutBraces );
  json["sequence"] = static_cast<qint64>( sequence );
  json["messageBytes"] = QString::fromLatin1( messageBytes.toBase64() );
  json["createdAtMsecs"] = createdAtMsecs;
  return json;
}

PluginOutboxEntry PluginOutboxEntry::fromJsonObject( const QJsonObject& json )
{
  PluginOutboxEntry entry;
  entry.sessionId = QUuid::fromString( json["sessionId"].toString() );
  entry.recipientId = QUuid::fromString( json["recipientId"].toString() );
  entry.sequence = static_cast<quint32>( json["sequence"].toInteger() );
  entry.messageBytes = QByteArray::fromBase64( json["messageBytes"].toString().toLatin1() );
  entry.createdAtMsecs = json["createdAtMsecs"].toInteger();
  return entry;
}
