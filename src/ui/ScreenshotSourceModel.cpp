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


#include "ScreenshotSourceModel.h"
#include "Log.h"
#include "ScreenshotBackendInterface.h"

#include <QBuffer>
#include <QImage>
#include <QTimer>

#include <algorithm>

namespace
{

/** @brief A thumbnail's JPEG quality: small, and sharp enough to tell windows apart. */
constexpr int c_thumbnailQuality = 85;

const QString c_kindScreen = QStringLiteral( "screen" );
const QString c_kindWindow = QStringLiteral( "window" );

/** @brief The multiplication sign between a screen's width and height. */
constexpr QChar c_times = QChar( 0x00D7 );

} // namespace

ScreenshotSourceModel::ScreenshotSourceModel( ScreenshotBackendInterface& backend, QObject* parent )
  : QAbstractListModel( parent )
  , m_backend( backend )
{
  setObjectName( QStringLiteral( "ScreenshotSourceModel" ) );
}

int ScreenshotSourceModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() ? 0 : static_cast<int>( m_sources.size() );
}

QVariant ScreenshotSourceModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_sources.size() )
    return QVariant();
  const Source& source = m_sources.at( index.row() );
  switch( role )
  {
  case KindRole:
    return source.kind;
  case SourceIdRole:
    return source.id;
  case Qt::DisplayRole:
  case TitleRole:
    return source.title;
  case DetailRole:
    return source.detail;
  case CurrentRole:
    return source.current;
  case ThumbnailRole:
    return source.thumbnail;
  default:
    return QVariant();
  }
}

QHash<int, QByteArray> ScreenshotSourceModel::roleNames() const
{
  return {
    { KindRole, "kind" },
    { SourceIdRole, "sourceId" },
    { TitleRole, "title" },
    { DetailRole, "detail" },
    { CurrentRole, "current" },
    { ThumbnailRole, "thumbnail" }
  };
}

int ScreenshotSourceModel::windowCount() const
{
  return static_cast<int>( std::count_if( m_sources.cbegin(), m_sources.cend(), []( const Source& source ) { return source.kind == c_kindWindow; } ) );
}

bool ScreenshotSourceModel::offersChoice() const
{
  return m_backend.screenNames().size() > 1 || m_backend.canListWindows();
}

void ScreenshotSourceModel::refresh()
{
  beginResetModel();
  ++m_generation;
  m_sources.clear();
  const QStringList screens = m_backend.screenNames();
  const int current = m_backend.currentScreen();
  for( int screen = 0; screen < screens.size(); ++screen )
  {
    //: A screen in the Screenshot dialog; %1 its number, from 1.
    m_sources.append( Source{ c_kindScreen, QString::number( screen ), tr( "Screen %1" ).arg( screen + 1 ), QString(), screen == current, QString() } );
  }
  if( m_backend.canListWindows() )
  {
    for( const ScreenshotWindow& window : m_backend.windows() )
      m_sources.append( Source{ c_kindWindow, window.id, window.title, QString(), false, QString() } );
  }
  m_nextThumbnail = 0;
  endResetModel();
  emit countChanged();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "lists" << screens.size() << "screens and" << m_sources.size() - screens.size() << "windows";

  // The screens now, before the dialog is on them.
  const quint64 generation = m_generation;
  while( m_nextThumbnail < m_sources.size() && m_sources.at( m_nextThumbnail ).kind == c_kindScreen )
  {
    const int row = m_nextThumbnail++;
    m_backend.grab( m_sources.at( row ).id.toInt(), [ this, row, generation ]( const QImage& picture, const QString& ) {
      if( generation == m_generation )
        setThumbnail( row, picture );
    } );
  }
  QTimer::singleShot( 0, this, [ this, generation ] {
    if( generation == m_generation )
      loadNextThumbnail();
  } );
}

void ScreenshotSourceModel::clear()
{
  ++m_generation;
  if( m_sources.isEmpty() )
    return;
  beginResetModel();
  m_sources.clear();
  m_nextThumbnail = 0;
  endResetModel();
  emit countChanged();
}

QVariantMap ScreenshotSourceModel::sourceTitled( const QString& title ) const
{
  for( const Source& source : m_sources )
  {
    if( source.title == title )
      return { { QStringLiteral( "kind" ), source.kind }, { QStringLiteral( "sourceId" ), source.id } };
  }
  return QVariantMap();
}

void ScreenshotSourceModel::loadNextThumbnail()
{
  if( m_nextThumbnail >= m_sources.size() )
    return;
  const int row = m_nextThumbnail++;
  const quint64 generation = m_generation;
  m_backend.grabWindow( m_sources.at( row ).id, [ this, row, generation ]( const QImage& picture, const QString& error ) {
    if( generation != m_generation )
      return; // the dialog closed meanwhile
    if( picture.isNull() )
      qCDebug( lcUi ) << qPrintable( objectName() ) << "has no thumbnail of source" << row << "--" << error; // never its title: a window's title can name a person's document
    setThumbnail( row, picture );
    QTimer::singleShot( 0, this, [ this, generation ] {
      if( generation == m_generation )
        loadNextThumbnail();
    } );
  } );
}

void ScreenshotSourceModel::setThumbnail( int row, const QImage& picture )
{
  if( row < 0 || row >= m_sources.size() || picture.isNull() )
    return;
  Source& source = m_sources[ row ];
  if( source.kind == c_kindScreen )
    source.detail = QStringLiteral( "%1 %2 %3" ).arg( picture.width() ).arg( c_times ).arg( picture.height() );
  QByteArray bytes;
  QBuffer buffer( &bytes );
  buffer.open( QIODevice::WriteOnly );
  picture.scaled( c_thumbnailSize, Qt::KeepAspectRatio, Qt::SmoothTransformation ).save( &buffer, "JPEG", c_thumbnailQuality );
  source.thumbnail = QStringLiteral( "data:image/jpeg;base64," ) + QString::fromLatin1( bytes.toBase64() );
  const QModelIndex changed = index( row );
  emit dataChanged( changed, changed, { DetailRole, ThumbnailRole } );
}
