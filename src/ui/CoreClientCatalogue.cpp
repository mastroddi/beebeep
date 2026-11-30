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

// CoreClient's part of the catalogue: what the catalogue's screen reads, a copy made on Core's thread.

#include "CoreClient.h"

#if defined( BEEBEEP_USE_MINI_APPS )
#include "CatalogueReader.h"
#include "Core.h"
#include "MiniAppManifest.h"
#include "PluginHost.h"
#endif

#include <QMetaObject>
#include <QPointer>
#include <QVariantMap>

void CoreClient::readCatalogue( CatalogueReader* reader, const QString& language, QObject* receiver, std::function<void( const QVariantList&, const QDateTime&, bool )> done )
{
#if defined( BEEBEEP_USE_MINI_APPS )
  const QPointer<QObject> target( receiver );
  post( [ reader, language, target, done = std::move( done ) ]( Core& core )
  {
    QVariantList mini_apps;
    for( const CatalogueEntry& entry : reader->entries() )
    {
      mini_apps.append( QVariantMap{ { QStringLiteral( "id" ), entry.id },
                                     { QStringLiteral( "name" ), MiniAppManifest::pickName( entry.names, language ) },
                                     { QStringLiteral( "description" ), MiniAppManifest::pickName( entry.descriptions, language ) },
                                     { QStringLiteral( "author" ), entry.authorName },
                                     { QStringLiteral( "license" ), entry.license },
                                     { QStringLiteral( "version" ), static_cast<qint64>( entry.version ) },
                                     { QStringLiteral( "installedVersion" ), static_cast<qint64>( core.pluginHost().miniAppVersion( entry.id ) ) },
                                     { QStringLiteral( "sizeMb" ), static_cast<double>( entry.size ) / ( 1024.0 * 1024.0 ) } } );
    }
    const QDateTime last_read = reader->lastRead();
    const bool fetches = reader->fetches();
    if( target )
      QMetaObject::invokeMethod( target.data(), [ done, mini_apps, last_read, fetches ]() { done( mini_apps, last_read, fetches ); }, Qt::QueuedConnection );
  } );
#else
  Q_UNUSED( reader )
  Q_UNUSED( language )
  Q_UNUSED( receiver )
  Q_UNUSED( done )
#endif
}

void CoreClient::postToCatalogue( std::function<void()> work )
{
  post( [ work = std::move( work ) ]( Core& ) { work(); } );
}
