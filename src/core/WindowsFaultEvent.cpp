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

#include "WindowsFaultEvent.h"

#include <QHash>
#include <QStringList>
#include <QTimeZone>
#include <QXmlStreamReader>

namespace
{

constexpr auto c_faultProvider = "Application Error";
constexpr auto c_faultEventId = "1000";
constexpr qint64 c_msecsFrom1601To1970 = 11644473600000;
constexpr qint64 c_fileTimeUnitsPerMsec = 10000;
constexpr int c_hexBase = 16;

/** The event's fields where it names none: the order every release of Windows writes them in. */
const QStringList c_fieldOrder = {
  QStringLiteral( "AppName" ), QStringLiteral( "AppVersion" ), QStringLiteral( "AppTimeStamp" ),
  QStringLiteral( "ModuleName" ), QStringLiteral( "ModuleVersion" ), QStringLiteral( "ModuleTimeStamp" ),
  QStringLiteral( "ExceptionCode" ), QStringLiteral( "FaultingOffset" ), QStringLiteral( "ProcessId" ), QStringLiteral( "ProcessCreationTime" )
};

/** @brief A number the event writes in hexadecimal, with or without its 0x. */
[[nodiscard]] QString bareHex( const QString& text )
{
  return text.startsWith( QLatin1String( "0x" ), Qt::CaseInsensitive ) ? text.mid( 2 ) : text;
}

/** @brief A process's creation time from the event's FILETIME; invalid when it cannot be read. */
[[nodiscard]] QDateTime dateTimeFromFileTime( const QString& text )
{
  bool ok = false;
  const qulonglong units = bareHex( text ).toULongLong( &ok, c_hexBase );
  if( !ok || units == 0 )
    return QDateTime();
  return QDateTime::fromMSecsSinceEpoch( static_cast<qint64>( units / c_fileTimeUnitsPerMsec ) - c_msecsFrom1601To1970, QTimeZone::UTC );
}

} // namespace

std::optional<WindowsFaultEvent> WindowsFaultEvent::fromXml( const QString& xml )
{
  QString provider;
  QString event_id;
  QString system_time;
  QHash<QString, QString> named_fields;
  QStringList fields_in_order;

  QXmlStreamReader reader( xml );
  while( !reader.atEnd() )
  {
    if( reader.readNext() != QXmlStreamReader::StartElement )
      continue;
    const QStringView element = reader.name();
    if( element == QLatin1String( "Provider" ) )
      provider = reader.attributes().value( QLatin1String( "Name" ) ).toString();
    else if( element == QLatin1String( "TimeCreated" ) )
      system_time = reader.attributes().value( QLatin1String( "SystemTime" ) ).toString();
    else if( element == QLatin1String( "EventID" ) )
      event_id = reader.readElementText();
    else if( element == QLatin1String( "Data" ) )
    {
      const QString field_name = reader.attributes().value( QLatin1String( "Name" ) ).toString();
      const QString value = reader.readElementText();
      fields_in_order.append( value );
      if( !field_name.isEmpty() )
        named_fields.insert( field_name, value );
    }
  }
  if( reader.hasError() || provider != QLatin1String( c_faultProvider ) || event_id != QLatin1String( c_faultEventId ) )
    return std::nullopt;

  const auto field = [ & ]( const QString& name )
  {
    if( !named_fields.isEmpty() )
      return named_fields.value( name );
    const qsizetype position = c_fieldOrder.indexOf( name );
    return position < fields_in_order.size() ? fields_in_order.at( position ) : QString();
  };

  WindowsFaultEvent event;
  event.m_programName = field( QStringLiteral( "AppName" ) );
  event.m_programVersion = field( QStringLiteral( "AppVersion" ) );
  event.m_moduleName = field( QStringLiteral( "ModuleName" ) );
  event.m_moduleVersion = field( QStringLiteral( "ModuleVersion" ) );
  event.m_exceptionCode = QLatin1String( "0x" ) + bareHex( field( QStringLiteral( "ExceptionCode" ) ) ).toLower();
  event.m_faultOffset = QLatin1String( "0x" ) + bareHex( field( QStringLiteral( "FaultingOffset" ) ) ).toLower();
  event.m_processId = bareHex( field( QStringLiteral( "ProcessId" ) ) ).toLongLong( nullptr, c_hexBase );
  event.m_processCreatedAt = dateTimeFromFileTime( field( QStringLiteral( "ProcessCreationTime" ) ) );
  event.m_recordedAt = QDateTime::fromString( system_time, Qt::ISODateWithMs );
  if( event.m_programName.isEmpty() || !event.m_processCreatedAt.isValid() || !event.m_recordedAt.isValid() )
    return std::nullopt;
  return event;
}

std::optional<WindowsFaultEvent> WindowsFaultEvent::matching( const QList<WindowsFaultEvent>& events, const QString& program_name, const QDateTime& started_at )
{
  if( !started_at.isValid() )
    return std::nullopt;

  std::optional<WindowsFaultEvent> closest;
  qint64 closest_lead = 0;
  for( const WindowsFaultEvent& event : events )
  {
    if( event.m_programName.compare( program_name, Qt::CaseInsensitive ) != 0 || event.m_recordedAt < started_at )
      continue;
    const qint64 lead = event.m_processCreatedAt.msecsTo( started_at );
    if( lead < 0 || lead > c_maxStartLeadSecs * 1000 )
      continue;
    if( !closest || lead < closest_lead )
    {
      closest = event;
      closest_lead = lead;
    }
  }
  return closest;
}

QJsonObject WindowsFaultEvent::toJson() const
{
  QJsonObject facts;
  facts.insert( QStringLiteral( "source" ), QStringLiteral( "Application Error 1000" ) );
  facts.insert( QStringLiteral( "program" ), m_programName );
  facts.insert( QStringLiteral( "programVersion" ), m_programVersion );
  facts.insert( QStringLiteral( "faultingModule" ), m_moduleName );
  facts.insert( QStringLiteral( "moduleVersion" ), m_moduleVersion );
  facts.insert( QStringLiteral( "exceptionCode" ), m_exceptionCode );
  facts.insert( QStringLiteral( "faultOffset" ), m_faultOffset );
  facts.insert( QStringLiteral( "processId" ), m_processId );
  facts.insert( QStringLiteral( "recordedAt" ), m_recordedAt.toUTC().toString( Qt::ISODateWithMs ) );
  return facts;
}
