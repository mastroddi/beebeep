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


#include "PluginMissedAttempt.h"
#include "WireString.h"
#include "TextRules.h"

#include <QDataStream>
#include <QIODevice>

namespace
{
/** The namespace of messageUuidFor(): fixed for ever, every peer derives the same uuid from a session. */
const QUuid c_messageNamespace( "6f0c7d52-2a5e-4b8e-9b51-5a1f2c3d4e60" );
/** The block's own format. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;
/** The category byte when the sender does not tell it: a fixed value far past any category, as the invitation's. */
constexpr quint8 c_categoryNotTold = 0xFF;
constexpr qint64 c_noTimestampMarker = 0;
}

QByteArray PluginMissedAttempt::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  const quint8 category_byte = category.has_value() ? static_cast<quint8>( *category ) : c_categoryNotTold;
  stream << c_formatVersion << sessionId;
  WireString::writeId( stream, pluginId );
  WireString::writeId( stream, modeId );
  WireString::writeName( stream, pluginName );
  WireString::writeName( stream, modeName );
  stream << category_byte << ( attemptAt.isValid() ? attemptAt.toMSecsSinceEpoch() : c_noTimestampMarker ) << reasonValue;
  return bytes;
}

PluginMissedAttempt PluginMissedAttempt::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < 1 )
    return PluginMissedAttempt();

  PluginMissedAttempt attempt;
  quint8 category_byte = c_categoryNotTold;
  qint64 attempt_msecs = c_noTimestampMarker;
  stream >> attempt.sessionId;
  attempt.pluginId = WireString::readId( stream );
  attempt.modeId = WireString::readId( stream );
  attempt.pluginName = WireString::readName( stream );
  attempt.modeName = WireString::readName( stream );
  stream >> category_byte >> attempt_msecs >> attempt.reasonValue;
  if( stream.status() != QDataStream::Ok )
    return PluginMissedAttempt();

  // Peer data: the names cleaned as any name; what this reader does not know is left untold, the block stands.
  attempt.pluginName = TextRules::cleanName( attempt.pluginName );
  attempt.modeName = TextRules::cleanName( attempt.modeName );
  if( category_byte < static_cast<quint8>( PluginManifest::Category::NumCategories ) )
    attempt.category = static_cast<PluginManifest::Category>( category_byte );
  if( attempt_msecs != c_noTimestampMarker )
    attempt.attemptAt = QDateTime::fromMSecsSinceEpoch( attempt_msecs );

  if( ok != nullptr )
    *ok = true;
  return attempt;
}

QJsonObject PluginMissedAttempt::toJsonObject() const
{
  QJsonObject json;
  json["sessionId"] = sessionId.toString( QUuid::WithoutBraces );
  json["pluginId"] = pluginId;
  json["modeId"] = modeId;
  json["pluginName"] = pluginName;
  json["modeName"] = modeName;
  if( category.has_value() )
    json["category"] = static_cast<int>( *category );
  json["attemptAt"] = attemptAt.isValid() ? attemptAt.toMSecsSinceEpoch() : c_noTimestampMarker;
  json["reason"] = static_cast<int>( reasonValue ); // raw: a reason this build does not know is re-read right by a later one
  if( writtenHere )
    json["writtenHere"] = true;
  return json;
}

PluginMissedAttempt PluginMissedAttempt::fromJsonObject( const QJsonObject& json )
{
  PluginMissedAttempt attempt;
  attempt.sessionId = QUuid::fromString( json["sessionId"].toString() );
  attempt.pluginId = json["pluginId"].toString();
  attempt.modeId = json["modeId"].toString();
  attempt.pluginName = json["pluginName"].toString();
  attempt.modeName = json["modeName"].toString();
  const QJsonValue category_value = json["category"];
  if( category_value.isDouble() && category_value.toInt() >= 0 && category_value.toInt() < static_cast<int>( PluginManifest::Category::NumCategories ) )
    attempt.category = static_cast<PluginManifest::Category>( category_value.toInt() );
  const qint64 attempt_msecs = json["attemptAt"].toInteger();
  if( attempt_msecs != c_noTimestampMarker )
    attempt.attemptAt = QDateTime::fromMSecsSinceEpoch( attempt_msecs );
  const int reason_value = json["reason"].toInt( c_reasonUntold );
  attempt.reasonValue = reason_value >= 0 && reason_value <= 0xFF ? static_cast<quint8>( reason_value ) : c_reasonUntold;
  attempt.writtenHere = json["writtenHere"].toBool();
  return attempt;
}

QUuid PluginMissedAttempt::messageUuidFor( const QUuid& session_id, const QUuid& invitee_id )
{
  return QUuid::createUuidV5( c_messageNamespace, session_id.toRfc4122() + invitee_id.toRfc4122() );
}

QString PluginMissedAttempt::reasonName( std::optional<Reason> reason )
{
  if( !reason.has_value() )
    return QStringLiteral( "unknown" );
  switch( *reason )
  {
  case Reason::Unreachable: return QStringLiteral( "unreachable" );
  case Reason::NotAnswered: return QStringLiteral( "notAnswered" );
  case Reason::Busy: return QStringLiteral( "busy" );
  case Reason::Cancelled: return QStringLiteral( "cancelled" );
  case Reason::ArrivedLate: return QStringLiteral( "arrivedLate" );
  case Reason::NoMicrophone: return QStringLiteral( "noMicrophone" );
  case Reason::NotAContact: return QStringLiteral( "notAContact" );
  case Reason::NumReasons: break;
  }
  return QStringLiteral( "unknown" );
}
