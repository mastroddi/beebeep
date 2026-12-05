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

#include "ChatArchiveEntryModel.h"
#include "ChatArchiveImageCache.h"
#include "ChatArchiveLink.h"
#include "ChatArchiveMarkup.h"
#include "ColorContrast.h"
#include "CoreClient.h"
#include "Log.h"
#include "LogText.h"
#include "SafePictureReader.h"
#include "VoicePlaybackController.h"

#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <iterator>

namespace
{

/** The colours of an export: the old client's own, on white, as a browser shows it. */
const QColor c_exportMetaColor( QStringLiteral( "#555555" ) );
const QColor c_exportBackgroundColor( QStringLiteral( "#ffffff" ) );

} // namespace

ChatArchiveEntryModel::ChatArchiveEntryModel( CoreClient& core_client, ChatArchiveImageCache& image_cache, QObject* parent )
 : QAbstractListModel( parent ),
   m_coreClient( core_client ),
   m_imageCache( image_cache )
{
  setObjectName( QStringLiteral( "ChatArchiveEntryModel" ) );
  connect( &m_coreClient, &CoreClient::chatArchiveContentLoaded, this, &ChatArchiveEntryModel::onContentLoaded );
  // An archive deleted while shown: nothing left to show.
  connect( &m_coreClient, &CoreClient::chatArchiveRemoved, this, [ this ]( const QUuid& archive_id, bool ok )
  {
    if( ok && archive_id == m_archiveId )
      setArchiveId( QString() );
  } );
}

ChatArchiveEntryModel::~ChatArchiveEntryModel()
{
  releaseImages();
}

void ChatArchiveEntryModel::setVoicePlayer( VoicePlaybackController* voice_player ) noexcept
{
  mp_voicePlayer = voice_player;
}

int ChatArchiveEntryModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() ? 0 : static_cast<int>( m_entries.size() );
}

QVariant ChatArchiveEntryModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_entries.size() )
    return QVariant();
  switch( role )
  {
  case HtmlRole:
    return themedHtml( m_entries.at( index.row() ), m_metaColor, m_iconColor, m_backgroundColor, m_thumbnailHeight );
  case Qt::DisplayRole:
  case PlainTextRole:
    return m_plainTexts.at( index.row() );
  case IsMatchRole:
    return std::binary_search( m_matches.cbegin(), m_matches.cend(), index.row() );
  default:
    return QVariant();
  }
}

QHash<int, QByteArray> ChatArchiveEntryModel::roleNames() const
{
  return { { HtmlRole, "html" }, { PlainTextRole, "plainText" }, { IsMatchRole, "isMatch" } };
}

QString ChatArchiveEntryModel::titleOf( const QUuid& archive_id ) const
{
  for( const ChatArchive& archive : m_coreClient.state().app().chatArchives() )
  {
    if( archive.id == archive_id )
      return archive.title;
  }
  return QString();
}

QString ChatArchiveEntryModel::archiveId() const
{
  return m_archiveId.isNull() ? QString() : m_archiveId.toString( QUuid::WithoutBraces );
}

void ChatArchiveEntryModel::setArchiveId( const QString& archive_id )
{
  const QUuid id = QUuid::fromString( archive_id );
  if( id == m_archiveId && ( m_loading || !m_entries.isEmpty() ) )
    return;

  beginResetModel();
  releaseImages();
  m_archiveId = id;
  m_title = titleOf( id );
  m_entries.clear();
  m_plainTexts.clear();
  m_matches.clear();
  endResetModel();

  m_loadFailed = false;
  m_loading = !id.isNull();
  emit archiveIdChanged();
  emit loadingChanged();
  emit matchesChanged();
  if( m_loading )
    m_coreClient.loadChatArchiveContent( id );
}

void ChatArchiveEntryModel::setMetaColor( const QColor& color )
{
  if( color == m_metaColor )
    return;
  m_metaColor = color;
  emit themeChanged();
  if( !m_entries.isEmpty() )
    emit dataChanged( index( 0 ), index( rowCount() - 1 ), { HtmlRole } );
}

void ChatArchiveEntryModel::setIconColor( const QColor& color )
{
  if( color == m_iconColor )
    return;
  m_iconColor = color;
  emit themeChanged();
  if( !m_entries.isEmpty() )
    emit dataChanged( index( 0 ), index( rowCount() - 1 ), { HtmlRole } );
}

void ChatArchiveEntryModel::setBackgroundColor( const QColor& color )
{
  if( color == m_backgroundColor )
    return;
  m_backgroundColor = color;
  emit themeChanged();
  if( !m_entries.isEmpty() )
    emit dataChanged( index( 0 ), index( rowCount() - 1 ), { HtmlRole } );
}

void ChatArchiveEntryModel::setThumbnailHeight( int height )
{
  if( height == m_thumbnailHeight || height <= 0 )
    return;
  m_thumbnailHeight = height;
  emit themeChanged();
  if( !m_entries.isEmpty() )
    emit dataChanged( index( 0 ), index( rowCount() - 1 ), { HtmlRole } );
}

void ChatArchiveEntryModel::setSearchText( const QString& text )
{
  if( text == m_searchText )
    return;
  m_searchText = text;
  emit searchTextChanged();
  updateMatches();
}

int ChatArchiveEntryModel::nextMatch( int from, bool backwards ) const
{
  if( m_matches.isEmpty() )
    return -1;
  if( backwards )
  {
    const auto it = std::lower_bound( m_matches.cbegin(), m_matches.cend(), from );
    return it == m_matches.cbegin() ? m_matches.constLast() : *std::prev( it );
  }
  const auto it = std::upper_bound( m_matches.cbegin(), m_matches.cend(), from );
  return it == m_matches.cend() ? m_matches.constFirst() : *it;
}

QVariantMap ChatArchiveEntryModel::linkAction( const QString& link ) const
{
  const QString action_key = QStringLiteral( "action" );
  switch( ChatArchiveLink::classify( link ) )
  {
  case ChatArchiveLink::Kind::External:
    return { { action_key, QStringLiteral( "external" ) }, { QStringLiteral( "url" ), QUrl( link.trimmed() ) } };
  case ChatArchiveLink::Kind::LocalFile:
  {
    const QString path = ChatArchiveLink::localPath( link );
    if( QFileInfo::exists( path ) )
      return { { action_key, QStringLiteral( "open" ) }, { QStringLiteral( "url" ), QUrl::fromLocalFile( path ) } };
    return { { action_key, QStringLiteral( "missing" ) }, { QStringLiteral( "path" ), QDir::toNativeSeparators( path ) } };
  }
  case ChatArchiveLink::Kind::Folder:
  {
    // The file's own folder, or the one it was in when the file is gone.
    const QString path = ChatArchiveLink::localPath( link );
    const QFileInfo info( path );
    const QString folder = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    if( QFileInfo( folder ).isDir() )
      return { { action_key, QStringLiteral( "open" ) }, { QStringLiteral( "url" ), QUrl::fromLocalFile( folder ) } };
    return { { action_key, QStringLiteral( "missing" ) }, { QStringLiteral( "path" ), QDir::toNativeSeparators( folder ) } };
  }
  case ChatArchiveLink::Kind::NetworkPath:
    // Never an exists() nor an open before the person agrees: on Windows either one hands that host their sign-in.
    return { { action_key, QStringLiteral( "network" ) }, { QStringLiteral( "path" ), link.trimmed() } };
  case ChatArchiveLink::Kind::Voice:
    return { { action_key, QStringLiteral( "voice" ) } };
  case ChatArchiveLink::Kind::MissingVoice:
    return { { action_key, QStringLiteral( "missingVoice" ) } };
  case ChatArchiveLink::Kind::None:
    break;
  }
  return { { action_key, QStringLiteral( "none" ) } };
}

void ChatArchiveEntryModel::playVoice( const QString& link )
{
  const QByteArray content_hash = ChatArchiveLink::voiceHash( link );
  if( !mp_voicePlayer || content_hash.isEmpty() )
    return;
  // The player knows a recording by a message id: one per archive and recording, stable across runs.
  const QUuid message_uuid = QUuid::createUuidV5( m_archiveId, content_hash.toHex() );
  mp_voicePlayer->togglePlayback( message_uuid, content_hash );
}

QUrl ChatArchiveEntryModel::suggestedExportUrl() const
{
  static const QRegularExpression unsafe( QStringLiteral( "[\\\\/:*?\"<>|]" ) );
  QString name = m_title.trimmed();
  name.replace( unsafe, QStringLiteral( "_" ) );
  if( name.isEmpty() )
    name = QStringLiteral( "archive" );
  const QString folder = QStandardPaths::writableLocation( QStandardPaths::DocumentsLocation );
  return QUrl::fromLocalFile( QDir( folder ).filePath( name + QStringLiteral( ".html" ) ) );
}

QByteArray ChatArchiveEntryModel::exportedPng( const QString& hash_hex, QHash<QString, QByteArray>& exported_pngs ) const
{
  const auto done = exported_pngs.constFind( hash_hex );
  if( done != exported_pngs.constEnd() )
    return done.value();
  QByteArray png;
  const QImage image = SafePictureReader::fromData( m_thumbnailBytes.value( hash_hex ) );
  if( !image.isNull() )
  {
    QBuffer buffer( &png );
    buffer.open( QIODevice::WriteOnly );
    if( !image.save( &buffer, "PNG" ) )
      png.clear();
  }
  exported_pngs.insert( hash_hex, png );
  return png;
}

bool ChatArchiveEntryModel::exportTo( const QUrl& file_url )
{
  const QString path = file_url.isLocalFile() ? file_url.toLocalFile() : file_url.toString();
  if( path.isEmpty() || m_entries.isEmpty() )
    return false;

  static const QRegularExpression icon_image( QStringLiteral( "<img src=\"image://icon/[^\"]*\"[^>]*>" ) );
  static const QRegularExpression archived_image( QStringLiteral( "image://archive/([0-9a-f]{64})" ) );
  static const QRegularExpression voice_link( QStringLiteral( "<a href=\"archive-voice:[0-9a-f]{64}\">" ) );
  QHash<QString, QByteArray> exported_pngs; // each thumbnail decoded and encoded once

  QString html = QStringLiteral( "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>%1</title>\n"
                                 "<style>body{font-family:sans-serif;max-width:48em;margin:1em auto;padding:0 12px;color:#1a1a1a;background:#ffffff}"
                                 ".entry{margin:6px 0}.notice{color:#555555}</style>\n</head>\n<body>\n<h1>%1</h1>\n<p class=\"notice\">%2</p>\n" )
                   .arg( m_title.toHtmlEscaped(),
                         tr( "Exported from BeeBEEP. This file is not encrypted: anyone who can open it can read it." ).toHtmlEscaped() );
  for( const QString& entry : std::as_const( m_entries ) )
  {
    QString themed = themedHtml( entry, c_exportMetaColor, c_exportMetaColor, c_exportBackgroundColor, ChatArchiveEntryModel::c_defaultThumbnailHeight );
    // Our icons and our player are not in a browser; the thumbnails go inside the file.
    themed.remove( icon_image );
    themed.replace( voice_link, QStringLiteral( "<a>" ) );
    QString embedded;
    qsizetype last = 0;
    QRegularExpressionMatchIterator it = archived_image.globalMatch( themed );
    while( it.hasNext() )
    {
      const QRegularExpressionMatch match = it.next();
      embedded += themed.mid( last, match.capturedStart() - last );
      embedded += QStringLiteral( "data:image/png;base64," ) + QString::fromLatin1( exportedPng( match.captured( 1 ), exported_pngs ).toBase64() );
      last = match.capturedEnd();
    }
    embedded += themed.mid( last );
    html += QStringLiteral( "<div class=\"entry\">" ) + embedded + QStringLiteral( "</div>\n" );
  }
  html += QStringLiteral( "</body>\n</html>\n" );

  QSaveFile file( path );
  if( !file.open( QIODevice::WriteOnly ) || file.write( html.toUtf8() ) < 0 || !file.commit() )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "could not export the archive to" << qPrintable( LogText::path( path ) );
    return false;
  }
  return true;
}

QString ChatArchiveEntryModel::themedHtml( const QString& html, const QColor& meta_color, const QColor& icon_color, const QColor& background_color,
                                           int thumbnail_height )
{
  QString out = html;
  out.replace( ChatArchiveMarkup::c_metaColor, meta_color.name() );
  out.replace( ChatArchiveMarkup::c_iconColor, QString::fromLatin1( QUrl::toPercentEncoding( icon_color.name() ) ) );
  out.replace( ChatArchiveMarkup::c_thumbnailHeight, QString::number( thumbnail_height ) );

  static const QRegularExpression chosen_color( QStringLiteral( "\\{C:([0-9a-f]{6})\\}" ) );
  QString result;
  qsizetype last = 0;
  QRegularExpressionMatchIterator it = chosen_color.globalMatch( out );
  while( it.hasNext() )
  {
    const QRegularExpressionMatch match = it.next();
    result += out.mid( last, match.capturedStart() - last );
    result += ColorContrast::legibleOn( QColor( QLatin1Char( '#' ) + match.captured( 1 ) ), background_color ).name();
    last = match.capturedEnd();
  }
  result += out.mid( last );
  return result;
}

void ChatArchiveEntryModel::onContentLoaded( const QUuid& archive_id, const ChatArchiveContent& content, const QHash<QByteArray, QByteArray>& thumbnails, bool ok )
{
  if( archive_id != m_archiveId || !m_loading )
    return; // an answer for an archive no longer asked for

  beginResetModel();
  releaseImages();
  for( auto it = thumbnails.cbegin(); it != thumbnails.cend(); ++it )
  {
    const QString hash_hex = QString::fromLatin1( it.key().toHex() );
    const QImage image = SafePictureReader::fromData( it.value() );
    if( image.isNull() )
      continue;
    m_imageCache.retain( hash_hex, image );
    m_thumbnailBytes.insert( hash_hex, it.value() );
  }
  m_entries = content.entries();
  m_plainTexts.clear();
  m_plainTexts.reserve( m_entries.size() );
  for( const QString& entry : std::as_const( m_entries ) )
    m_plainTexts.append( ChatArchiveContent::plainText( entry ) );
  if( m_title.isEmpty() )
    m_title = titleOf( archive_id );
  endResetModel();

  m_loading = false;
  m_loadFailed = !ok;
  emit loadingChanged();
  updateMatches();
}

void ChatArchiveEntryModel::releaseImages()
{
  for( auto it = m_thumbnailBytes.cbegin(); it != m_thumbnailBytes.cend(); ++it )
    m_imageCache.release( it.key() );
  m_thumbnailBytes.clear();
}

void ChatArchiveEntryModel::updateMatches()
{
  const QList<int> old_matches = m_matches;
  m_matches.clear();
  const QString needle = m_searchText.trimmed();
  if( !needle.isEmpty() )
  {
    for( int row = 0; row < m_plainTexts.size(); ++row )
    {
      if( m_plainTexts.at( row ).contains( needle, Qt::CaseInsensitive ) )
        m_matches.append( row );
    }
  }
  if( m_matches == old_matches )
    return;
  if( !m_entries.isEmpty() )
    emit dataChanged( index( 0 ), index( rowCount() - 1 ), { IsMatchRole } );
  emit matchesChanged();
}
