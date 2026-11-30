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

#include "RunMarker.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

namespace
{
constexpr auto c_fileName = "beebeep.run";
constexpr auto c_versionKey = "version";
constexpr auto c_commitKey = "commit";
constexpr auto c_startedAtKey = "startedAt";
constexpr auto c_teardownOverranKey = "teardownOverran";
}

RunMarker::RunMarker( const QString& data_folder )
 : m_path( QDir( data_folder ).filePath( QLatin1String( c_fileName ) ) )
{
}

bool RunMarker::isSupported() noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return false;
#else
  return true;
#endif
}

QString RunMarker::fileName()
{
  return QLatin1String( c_fileName );
}

std::optional<RunMarkerFacts> RunMarker::leftover() const
{
  QFile file( m_path );
  if( !file.exists() )
    return std::nullopt;

  RunMarkerFacts facts;
  if( !file.open( QIODevice::ReadOnly ) )
  {
    qCWarning( lcApp ) << "RunMarker cannot read" << qPrintable( LogText::ownPath( m_path ) ) << "--" << qPrintable( file.errorString() );
    return facts;
  }
  QJsonParseError parse_error;
  const QJsonDocument document = QJsonDocument::fromJson( file.readAll(), &parse_error );
  if( parse_error.error != QJsonParseError::NoError || !document.isObject() )
    return facts;

  const QJsonObject content = document.object();
  facts.readable = true;
  facts.version = content.value( QLatin1String( c_versionKey ) ).toString();
  facts.commit = content.value( QLatin1String( c_commitKey ) ).toString();
  facts.startedAt = QDateTime::fromString( content.value( QLatin1String( c_startedAtKey ) ).toString(), Qt::ISODate );
  facts.teardownOverran = content.value( QLatin1String( c_teardownOverranKey ) ).toBool();
  return facts;
}

void RunMarker::begin( const QString& version, const QString& commit, const QDateTime& started_at )
{
  m_content = QJsonObject{ { QLatin1String( c_versionKey ), version }, { QLatin1String( c_commitKey ), commit },
                           { QLatin1String( c_startedAtKey ), started_at.toString( Qt::ISODateWithMs ) } };
  write();
}

void RunMarker::noteTeardownOverran()
{
  m_content.insert( QLatin1String( c_teardownOverranKey ), true );
  write();
}

void RunMarker::end()
{
  if( QFile::exists( m_path ) && !QFile::remove( m_path ) )
    qCWarning( lcApp ) << "RunMarker cannot remove" << qPrintable( LogText::ownPath( m_path ) );
}

void RunMarker::write()
{
  // Whole or not at all: a power cut during this write leaves the earlier file.
  QSaveFile file( m_path );
  if( !file.open( QIODevice::WriteOnly ) || file.write( QJsonDocument( m_content ).toJson( QJsonDocument::Compact ) ) < 0 || !file.commit() )
    qCWarning( lcApp ) << "RunMarker cannot write" << qPrintable( LogText::ownPath( m_path ) ) << "--" << qPrintable( file.errorString() );
}
