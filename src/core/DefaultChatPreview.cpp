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


#include "DefaultChatPreview.h"

QString DefaultChatPreview::kindName( Kind kind )
{
  switch( kind )
  {
  case Kind::Text:
    return QStringLiteral( "text" );
  case Kind::Code:
    return QStringLiteral( "code" );
  case Kind::File:
    return QStringLiteral( "file" );
  case Kind::VoiceMessage:
    return QStringLiteral( "voiceMessage" );
  case Kind::NumKinds:
    break;
  }
  return QStringLiteral( "text" );
}

std::optional<DefaultChatPreview::Kind> DefaultChatPreview::kindFromName( const QString& name )
{
  for( quint8 value = 0; value < static_cast<quint8>( Kind::NumKinds ); ++value )
  {
    if( name == kindName( static_cast<Kind>( value ) ) )
      return static_cast<Kind>( value );
  }
  return std::nullopt;
}

QJsonObject DefaultChatPreview::toJsonObject() const
{
  QJsonObject json;
  json["messageUuid"] = messageUuid.toString( QUuid::WithoutBraces );
  json["kind"] = kindName( kind );
  if( !fileName.isEmpty() )
    json["fileName"] = fileName;
  if( fileSize > 0 )
    json["fileSize"] = static_cast<double>( fileSize );
  if( durationMs > 0 )
    json["durationMs"] = static_cast<double>( durationMs );
  return json;
}

DefaultChatPreview DefaultChatPreview::fromJsonObject( const QJsonObject& json )
{
  DefaultChatPreview preview;
  preview.messageUuid = QUuid::fromString( json["messageUuid"].toString() );
  preview.kind = kindFromName( json["kind"].toString() ).value_or( Kind::Text );
  preview.fileName = json["fileName"].toString();
  preview.fileSize = static_cast<FileSizeType>( json["fileSize"].toDouble() );
  preview.durationMs = static_cast<qint64>( json["durationMs"].toDouble() );
  return preview;
}
