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

#include "LegacyChatArchiveBuilder.h"
#include "LegacyChatHtmlCleaner.h"
#include "LegacyFolderFile.h"
#include "LegacySavedChatsReader.h"
#include "LocalIdentity.h"
#include "Log.h"
#include "LogText.h"
#include "TextRules.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

#include <optional>

namespace
{

constexpr QLatin1StringView c_oldCacheFolderName( "cache" );

/** What a title empty once cleaned derives its stand-in from, with its key: the same on every import of the same file. */
constexpr QLatin1StringView c_archiveTitleSeedPrefix( "beebeep-5x-archive-title:" );

/** @return The kind of an old cache file by its name, or nullopt when the old client never named one so. */
std::optional<ChatArchiveMedia::Kind> oldCacheFileKind( const QString& file_name )
{
  static const QRegularExpression thumbnail_name( QStringLiteral( "^img-[0-9a-fA-F]+\\.png$" ) );
  static const QRegularExpression voice_name( QStringLiteral( "^beemsg-[^/\\\\]+\\.[A-Za-z0-9]{2,5}$" ) );
  if( thumbnail_name.match( file_name ).hasMatch() )
    return ChatArchiveMedia::Kind::Thumbnail;
  if( voice_name.match( file_name ).hasMatch() )
    return ChatArchiveMedia::Kind::Voice;
  return std::nullopt;
}

} // namespace

void LegacyChatArchiveBuilder::addLinks( const LegacyImport& import, LegacyChatArchiveRequest& request )
{
  for( const LegacyUserRecord& record : import.directoryUsers )
  {
    if( record.nickname.isEmpty() || record.uuid.isNull() || record.isNewGeneration )
      continue; // a 6.x user is never linked from a 5.x file's word
    const auto existing = request.userLinks.constFind( record.nickname );
    if( existing != request.userLinks.constEnd() && existing.value() != record.uuid )
      request.ambiguousNames.insert( record.nickname );
    request.userLinks.insert( record.nickname, record.uuid );
  }
  // The names as the 5.x wrote them, as its chat keys are: never the cleaned ones shown.
  for( const GroupPayload& group : import.groups )
  {
    if( group.signedName().isEmpty() || group.uuid().isNull() )
      continue;
    const auto existing = request.groupLinks.constFind( group.signedName() );
    if( existing != request.groupLinks.constEnd() && existing.value() != group.uuid() )
      request.ambiguousNames.insert( group.signedName() );
    request.groupLinks.insert( group.signedName(), group.uuid() );
  }
}

std::pair<ChatArchive::LinkKind, QUuid> LegacyChatArchiveBuilder::linkFor( const QString& key, const LegacyChatArchiveRequest& request )
{
  if( key == c_everyoneChatKey )
    return { ChatArchive::LinkKind::Everyone, QUuid() };
  if( request.ambiguousNames.contains( key ) )
    return { ChatArchive::LinkKind::None, QUuid() };

  const bool is_user = request.userLinks.contains( key );
  const bool is_group = request.groupLinks.contains( key );
  if( is_user && !is_group )
    return { ChatArchive::LinkKind::User, request.userLinks.value( key ) };
  if( is_group && !is_user )
    return { ChatArchive::LinkKind::Group, request.groupLinks.value( key ) };
  return { ChatArchive::LinkKind::None, QUuid() }; // nobody, or a contact and a group of that name
}

QString LegacyChatArchiveBuilder::titleFor( const QString& key, ChatArchive::LinkKind link_kind, const QUuid& linked_uuid, QSet<QString>& titles_used )
{
  QString title = TextRules::cleanName( key );
  if( title.isEmpty() )
  {
    if( link_kind == ChatArchive::LinkKind::Group )
      title = TextRules::groupFallbackName( linked_uuid );
    else if( link_kind == ChatArchive::LinkKind::User )
      title = TextRules::fallbackName( linked_uuid );
    else
      title = TextRules::fallbackName( LocalIdentity::deriveFromString( c_archiveTitleSeedPrefix + key ) );
  }
  // Two keys cleaned to one title would be one archive "already here": numbered, in the file's order.
  const QString base = title;
  for( int n = 2; titles_used.contains( title ); ++n )
    title = QStringLiteral( "%1 (%2)" ).arg( base ).arg( n );
  titles_used.insert( title );
  return title;
}

bool LegacyChatArchiveBuilder::isOldCacheFile( const QString& path, const QString& data_folder_path )
{
  if( path.isEmpty() || data_folder_path.isEmpty() )
    return false;
  const QFileInfo info( path );
  if( !oldCacheFileKind( info.fileName() ) )
    return false;
  const QString folder = QDir::cleanPath( info.absolutePath() );
  const QString data_folder = QDir::cleanPath( data_folder_path );
  return folder == data_folder || folder == QDir::cleanPath( data_folder + QLatin1Char( '/' ) + c_oldCacheFolderName );
}

QString LegacyChatArchiveBuilder::cacheFileToRead( const QString& path, const QString& data_folder_path )
{
  if( isOldCacheFile( path, data_folder_path ) )
    return path;
  const QString file_name = QFileInfo( path ).fileName();
  if( data_folder_path.isEmpty() || !oldCacheFileKind( file_name ) )
    return QString();
  const QString moved = QDir::cleanPath( data_folder_path + QLatin1Char( '/' ) + c_oldCacheFolderName + QLatin1Char( '/' ) + file_name );
  return QFileInfo::exists( moved ) ? moved : path;
}

QList<ChatArchiveImportItem> LegacyChatArchiveBuilder::build( const LegacyChatArchiveRequest& request, ChatArchiveImportResult* result )
{
  ChatArchiveImportResult local_result;
  ChatArchiveImportResult& counts = result ? *result : local_result;
  counts.sourceFilePath = request.savedChatsFilePath;
  counts.programVersion = request.programVersion;

  bool read_ok = false;
  QString error;
  const QList<LegacySavedChat> chats = LegacySavedChatsReader::read( request.savedChatsFilePath, request.settingsVersion, &read_ok, &error );
  if( !read_ok )
  {
    counts.error = error;
    qCWarning( lcDatabase ) << "LegacyChatArchiveBuilder refuses" << qPrintable( LogText::ownPath( request.savedChatsFilePath ) ) << "--" << error;
    return {};
  }

  // Each cache file read once, whatever number of chats show it; at most request.maxMediaBytes in all.
  QHash<QString, ChatArchiveMedia> media_by_path;
  QSet<QString> missing_paths;
  qint64 media_bytes = 0;
  bool over_budget_said = false;

  QList<ChatArchiveImportItem> items;
  QSet<QString> titles_used;
  for( const LegacySavedChat& chat : chats )
  {
    const QStringList raw_entries = LegacyChatHtmlCleaner::splitEntries( chat.text );
    if( raw_entries.isEmpty() )
      continue;

    ChatArchiveImportItem item;
    QHash<QString, QByteArray> copied;
    for( const QString& raw_entry : raw_entries )
    {
      for( const QString& path : LegacyChatHtmlCleaner::referencedLocalFiles( raw_entry ) )
      {
        if( copied.contains( path ) )
          continue;
        const QString file_to_read = cacheFileToRead( path, request.dataFolderPath );
        if( file_to_read.isEmpty() )
          continue;
        if( !media_by_path.contains( path ) && !missing_paths.contains( path ) )
        {
          // A name of the old cache found nowhere it may be read from counts as missing, unread.
          // Named and placed as the old cache's, and a regular file really there: never a link to a file elsewhere.
          const bool readable = isOldCacheFile( file_to_read, request.dataFolderPath ) && LegacyFolderFile::isRegularFileInside( file_to_read, request.dataFolderPath );
          QFile file( readable ? file_to_read : QString() );
          const bool within_budget = media_bytes + file.size() <= request.maxMediaBytes;
          if( readable && !within_budget && !over_budget_said )
          {
            qCWarning( lcDatabase ) << "LegacyChatArchiveBuilder leaves the media past" << request.maxMediaBytes << "bytes where they are, counted as missing";
            over_budget_said = true;
          }
          if( within_budget && file.size() <= c_maxMediaFileBytes && file.open( QIODevice::ReadOnly ) )
          {
            ChatArchiveMedia media;
            media.kind = *oldCacheFileKind( QFileInfo( path ).fileName() );
            media.bytes = file.readAll();
            media.contentHash = QCryptographicHash::hash( media.bytes, QCryptographicHash::Sha256 );
            media_bytes += media.bytes.size();
            media_by_path.insert( path, media );
          }
          else
            missing_paths.insert( path );
        }
        const auto media = media_by_path.constFind( path );
        if( media == media_by_path.constEnd() )
          continue;
        copied.insert( path, media->contentHash );
        item.media.append( *media );
      }
    }

    const QString system_color = LegacyChatHtmlCleaner::systemColor( chat.text );
    QStringList entries;
    entries.reserve( raw_entries.size() );
    for( const QString& raw_entry : raw_entries )
    {
      entries.append( LegacyChatHtmlCleaner::clean( raw_entry, copied, system_color ) );
      const QDateTime time = LegacyChatHtmlCleaner::entryTime( raw_entry );
      if( !time.isValid() )
        continue;
      if( !item.archive.firstAt.isValid() || time < item.archive.firstAt )
        item.archive.firstAt = time;
      if( !item.archive.lastAt.isValid() || time > item.archive.lastAt )
        item.archive.lastAt = time;
    }

    item.archive.id = QUuid::createUuid();
    const auto [ link_kind, linked_uuid ] = linkFor( chat.key, request ); // by the key as the 5.x wrote it
    item.archive.title = titleFor( chat.key, link_kind, linked_uuid, titles_used );
    item.archive.originFolder = QDir::cleanPath( request.dataFolderPath );
    item.archive.importedAt = request.importedAt;
    item.archive.entryCount = static_cast<int>( entries.size() );
    item.archive.linkKind = link_kind;
    item.archive.linkedUuid = linked_uuid;
    item.content = ChatArchiveContent( entries );

    if( link_kind != ChatArchive::LinkKind::None )
      ++counts.linked;
    items.append( item );
  }

  counts.chatsRead = static_cast<int>( items.size() );
  counts.mediaCopied = static_cast<int>( media_by_path.size() );
  counts.mediaMissing = static_cast<int>( missing_paths.size() );
  return items;
}
