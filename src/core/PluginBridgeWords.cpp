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


#include "PluginBridgeWords.h"

namespace
{

template<typename Enum, typename WordOf>
bool enumFromWord( const QString& word, Enum sentinel, WordOf word_of, Enum* value )
{
  for( quint8 index = 0; index < static_cast<quint8>( sentinel ); ++index )
  {
    const auto candidate = static_cast<Enum>( index );
    if( word.compare( word_of( candidate ), Qt::CaseInsensitive ) == 0 )
    {
      *value = candidate;
      return true;
    }
  }
  return false;
}

} // anonymous namespace

namespace PluginBridgeWords
{

QString deliveryClassWord( DeliveryClass delivery_class )
{
  switch( delivery_class )
  {
  case DeliveryClass::Durable: return QStringLiteral( "durable" );
  case DeliveryClass::Fresh: return QStringLiteral( "fresh" );
  case DeliveryClass::Bounded: return QStringLiteral( "bounded" );
  case DeliveryClass::NumDeliveryClasses: break;
  }
  return QStringLiteral( "unknown" );
}

bool deliveryClassFromWord( const QString& word, DeliveryClass* delivery_class )
{
  return enumFromWord( word, DeliveryClass::NumDeliveryClasses, deliveryClassWord, delivery_class );
}

QString priorityWord( SendPriority priority )
{
  switch( priority )
  {
  case SendPriority::Control: return QStringLiteral( "control" );
  case SendPriority::Chat: return QStringLiteral( "chat" );
  case SendPriority::Media: return QStringLiteral( "media" );
  case SendPriority::Bulk: return QStringLiteral( "bulk" );
  case SendPriority::NumSendPriorities: break;
  }
  return QStringLiteral( "unknown" );
}

bool priorityFromWord( const QString& word, SendPriority* priority )
{
  return enumFromWord( word, SendPriority::NumSendPriorities, priorityWord, priority );
}

QString reasonWord( PluginSessionControlPayload::Reason reason )
{
  switch( reason )
  {
  case PluginSessionControlPayload::Reason::None: return QStringLiteral( "none" );
  case PluginSessionControlPayload::Reason::Declined: return QStringLiteral( "declined" );
  case PluginSessionControlPayload::Reason::Busy: return QStringLiteral( "busy" );
  case PluginSessionControlPayload::Reason::Unavailable: return QStringLiteral( "unavailable" );
  case PluginSessionControlPayload::Reason::Expired: return QStringLiteral( "expired" );
  case PluginSessionControlPayload::Reason::Ended: return QStringLiteral( "ended" );
  case PluginSessionControlPayload::Reason::Error: return QStringLiteral( "error" );
  case PluginSessionControlPayload::Reason::NotHere: return QStringLiteral( "notHere" );
  case PluginSessionControlPayload::Reason::NoMicrophone: return QStringLiteral( "noMicrophone" );
  case PluginSessionControlPayload::Reason::NumReasons: break;
  }
  return QStringLiteral( "unknown" );
}

bool reasonFromWord( const QString& word, PluginSessionControlPayload::Reason* reason )
{
  return enumFromWord( word, PluginSessionControlPayload::Reason::NumReasons, reasonWord, reason );
}

QString imageRefusalWord( SharedImageRefusal refusal )
{
  switch( refusal )
  {
  case SharedImageRefusal::None: return QStringLiteral( "none" );
  case SharedImageRefusal::NotOffered: return QStringLiteral( "imageNotOffered" );
  case SharedImageRefusal::TooLarge: return QStringLiteral( "imageTooLarge" );
  case SharedImageRefusal::NotSupported: return QStringLiteral( "imageNotSupported" );
  case SharedImageRefusal::Busy: return QStringLiteral( "imageBusy" );
  case SharedImageRefusal::NumRefusals: break;
  }
  return QStringLiteral( "unknown" );
}

SharedImageRefusal imageRefusalFromWord( const QString& word )
{
  SharedImageRefusal refusal = SharedImageRefusal::None;
  enumFromWord( word, SharedImageRefusal::NumRefusals, imageRefusalWord, &refusal );
  return refusal;
}

QString imageRefusalText( SharedImageRefusal refusal )
{
  switch( refusal )
  {
  case SharedImageRefusal::NotOffered: return QStringLiteral( "only a mini app's page can share an image" );
  case SharedImageRefusal::TooLarge: return QStringLiteral( "the image is too large" );
  case SharedImageRefusal::NotSupported: return QStringLiteral( "not a PNG or JPEG image" );
  case SharedImageRefusal::Busy: return QStringLiteral( "an image is already waiting" );
  case SharedImageRefusal::None:
  case SharedImageRefusal::NumRefusals: break;
  }
  return QString();
}

QJsonObject pathToJson( const PluginParticipantPath& path )
{
  QString kind;
  switch( path.kind )
  {
  case PluginParticipantPath::Kind::None: kind = QStringLiteral( "none" ); break;
  case PluginParticipantPath::Kind::Direct: kind = QStringLiteral( "direct" ); break;
  case PluginParticipantPath::Kind::Relay: kind = QStringLiteral( "relay" ); break;
  case PluginParticipantPath::Kind::Bluetooth: kind = QStringLiteral( "bluetooth" ); break;
  case PluginParticipantPath::Kind::NumKinds: kind = QStringLiteral( "unknown" ); break;
  }
  QString channel;
  switch( path.channel )
  {
  case LiveChannelPath::None: channel = QStringLiteral( "none" ); break;
  case LiveChannelPath::Probing: channel = QStringLiteral( "probing" ); break;
  case LiveChannelPath::Udp: channel = QStringLiteral( "udp" ); break;
  case LiveChannelPath::Tcp: channel = QStringLiteral( "tcp" ); break;
  case LiveChannelPath::NumLiveChannelPaths: channel = QStringLiteral( "unknown" ); break;
  }
  return QJsonObject{ { "kind", kind },
                      { "hopCount", path.hopCount },
                      { "rttMsecs", path.rttMsecs < 0.0 ? QJsonValue() : QJsonValue( path.rttMsecs ) },
                      { "channel", channel } };
}

QJsonArray participantsToJson( const QList<PluginParticipant>& participants )
{
  QJsonArray array;
  for( const PluginParticipant& participant : participants )
    array.append( QJsonObject{ { "userId", participant.userId.toString( QUuid::WithoutBraces ) }, { "displayName", participant.displayName } } );
  return array;
}

} // namespace PluginBridgeWords
