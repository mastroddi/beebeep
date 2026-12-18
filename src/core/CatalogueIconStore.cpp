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

#include "CatalogueIconStore.h"
#include "Log.h"
#include "LogText.h"
#include "SiteRequest.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QSaveFile>
#include <QSet>

#include <utility>

CatalogueIconStore::CatalogueIconStore( Getter getter, QObject* parent )
  : QObject( parent )
  , m_getter( std::move( getter ) )
{
  setObjectName( QStringLiteral( "CatalogueIconStore" ) );
}

CatalogueIconStore::~CatalogueIconStore()
{
  stop();
}

void CatalogueIconStore::setFolder( const QString& folder )
{
  m_folder = folder;
}

void CatalogueIconStore::loadKept( const QList<CatalogueEntry>& entries )
{
  stop();
  takeKept( entries );
  emit iconsChanged();
}

void CatalogueIconStore::update( const QList<CatalogueEntry>& entries )
{
  stop(); // an icon half way may be one this catalogue no longer lists
  takeKept( entries );
  removeOthers( entries );
  for( const CatalogueEntry& entry : entries )
  {
    if( !entry.iconFile.isEmpty() && !m_icons.contains( entry.id ) )
      m_missing.append( entry );
  }
  emit iconsChanged();
  fetchNext();
}

QString CatalogueIconStore::pathOf( const CatalogueEntry& entry ) const
{
  return QDir( m_folder ).filePath( entry.iconFile ); // a plain name, "<id>.png": CatalogueFile refuses any other
}

bool CatalogueIconStore::isTheEntrys( const CatalogueEntry& entry, const QByteArray& bytes ) const
{
  return bytes.size() == entry.iconSize && QCryptographicHash::hash( bytes, QCryptographicHash::Sha256 ) == entry.iconSha256;
}

void CatalogueIconStore::takeKept( const QList<CatalogueEntry>& entries )
{
  QHash<QString, QByteArray> icons;
  for( const CatalogueEntry& entry : entries )
  {
    if( entry.iconFile.isEmpty() )
      continue;
    QByteArray bytes = m_icons.value( entry.id );
    if( !isTheEntrys( entry, bytes ) )
    {
      QFile file( pathOf( entry ) );
      bytes = file.open( QIODevice::ReadOnly ) ? file.read( entry.iconSize + 1 ) : QByteArray();
    }
    if( isTheEntrys( entry, bytes ) )
      icons.insert( entry.id, bytes );
  }
  m_icons = icons;
}

void CatalogueIconStore::removeOthers( const QList<CatalogueEntry>& entries ) const
{
  if( m_folder.isEmpty() )
    return;
  QSet<QString> kept;
  for( const CatalogueEntry& entry : entries )
  {
    if( m_icons.contains( entry.id ) )
      kept.insert( entry.iconFile );
  }
  QDir folder( m_folder );
  const QStringList names = folder.entryList( { QStringLiteral( "*.png" ) }, QDir::Files );
  for( const QString& name : names )
  {
    if( !kept.contains( name ) )
      folder.remove( name );
  }
}

void CatalogueIconStore::fetchNext()
{
  while( !m_missing.isEmpty() )
  {
    const CatalogueEntry entry = m_missing.takeFirst();
    mp_reply = m_getter( entry.iconFile, entry.iconSize );
    if( mp_reply )
    {
      connect( mp_reply, &QNetworkReply::finished, this, [ this, entry ]() { onFinished( entry ); } );
      return;
    }
  }
}

void CatalogueIconStore::onFinished( const CatalogueEntry& entry )
{
  QNetworkReply* reply = std::exchange( mp_reply, nullptr );
  if( reply == nullptr )
    return;
  reply->deleteLater();

  const bool has_answer = reply->error() == QNetworkReply::NoError;
  const QByteArray bytes = has_answer ? reply->read( entry.iconSize + 1 ) : QByteArray();
  if( !has_answer )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no icon for" << qPrintable( entry.id ) << "--" << qPrintable( SiteRequest::failureText( *reply ) );
  else if( !isTheEntrys( entry, bytes ) )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the icon of" << qPrintable( entry.id ) << "is not the one the catalogue lists: left unused";
  else
  {
    QSaveFile file( pathOf( entry ) );
    if( !QDir().mkpath( m_folder ) || !file.open( QIODevice::WriteOnly ) || file.write( bytes ) != bytes.size() || !file.commit() )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "the icon of" << qPrintable( entry.id ) << "could not be kept in" << qPrintable( LogText::ownPath( m_folder ) );
    m_icons.insert( entry.id, bytes );
    emit iconsChanged();
  }
  fetchNext();
}

void CatalogueIconStore::stop()
{
  m_missing.clear();
  if( QNetworkReply* reply = std::exchange( mp_reply, nullptr ) )
  {
    reply->disconnect( this );
    reply->abort();
    reply->deleteLater();
  }
}
