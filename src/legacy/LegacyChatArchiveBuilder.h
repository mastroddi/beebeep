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

#ifndef MM_LEGACYCHATARCHIVEBUILDER_H
#define MM_LEGACYCHATARCHIVEBUILDER_H

#include "ChatArchive.h"
#include "ChatArchiveImportItem.h"
#include "ChatArchiveImportResult.h"
#include "LegacyChatArchiveRequest.h"
#include "LegacyImport.h"

#include <QList>
#include <QSet>
#include <QString>

/**
 * @brief Turns the saved chats of an old 5.x installation into archives ready to be stored: reads files, writes nothing.
 *
 * Reads the saved-chats file (LegacySavedChatsReader), splits and cleans
 * each chat (LegacyChatHtmlCleaner), copies from the old cache the
 * thumbnails and voice messages its entries show, and links each chat to
 * the contact or group of that name. **Off the GUI thread**: it touches no
 * object and no database, only files and the request, so the import runs
 * it on a worker thread and hands its items to ChatArchiveService.
 *
 * **Only the old cache's own files are copied**: a file inside the old
 * cache folder (or the data folder, the old client's fallback) named as
 * the old client named its thumbnails (`img-<hex>.png`) and recordings
 * (`beemsg-...`). An entry is partly a peer's text, and an image tag
 * naming any other local file must not make the import copy it.
 */
namespace LegacyChatArchiveBuilder
{

/** @brief The name the old client kept the chat with everyone under, whatever its language. */
inline constexpr QLatin1StringView c_everyoneChatKey( "* BeeBEEP Chat *" );

/** @brief Above this size an old cache file is left where it is, as missing: a guard, a thumbnail is a few KB and a recording a few MB. */
constexpr qint64 c_maxMediaFileBytes = 64LL * 1024 * 1024;


/**
 * @brief The links for a request, from what the same import brought.
 * @param import The import (its users' nicknames and its groups).
 * @param request Filled: userLinks, groupLinks, ambiguousNames.
 */
void addLinks( const LegacyImport& import, LegacyChatArchiveRequest& request );

/** @return What a chat of this key is linked to (kind and uuid); None when the name matches nothing, or more than one. */
[[nodiscard]] std::pair<ChatArchive::LinkKind, QUuid> linkFor( const QString& key, const LegacyChatArchiveRequest& request );

/**
 * @brief The title an archive of this key is stored under: the key as a name from a peer is cleaned (TextRules::cleanName()).
 *
 * Empty once cleaned: the linked user's or group's stand-in, or for an
 * unlinked chat one derived from the key itself -- the same on every
 * import. A title already used in this import gets " (2)", " (3)"...: two
 * keys cleaned to one title are two archives, not one "already here".
 * @param key The chat's key as the 5.x wrote it.
 * @param link_kind What linkFor() found for the key.
 * @param linked_uuid Its uuid.
 * @param titles_used The titles given so far in this import; title added.
 */
[[nodiscard]] QString titleFor( const QString& key, ChatArchive::LinkKind link_kind, const QUuid& linked_uuid, QSet<QString>& titles_used );

/** @return True if path is a file the old client wrote into its own cache, which the import may copy. */
[[nodiscard]] bool isOldCacheFile( const QString& path, const QString& data_folder_path );

/**
 * @brief Where to read a cache file an entry names, or an empty string when the import must not read it.
 *
 * The path itself when it is an old cache file of this data folder;
 * otherwise, for a name the old client gave its cache files, the same name
 * in this data folder's `cache` -- **an installation moved or copied
 * elsewhere** keeps the absolute paths of where it was in its text. Never
 * any other file.
 */
[[nodiscard]] QString cacheFileToRead( const QString& path, const QString& data_folder_path );

/**
 * @brief Reads, cleans and links every chat of the request's file.
 * @param request The old installation's file and data folder to read, and what the import already knows to link the chats to.
 * @param result Filled with the file, the chats read, the links and the media; its error says why nothing was read.
 * @return One item per chat with at least one entry; empty when the file was refused.
 */
[[nodiscard]] QList<ChatArchiveImportItem> build( const LegacyChatArchiveRequest& request, ChatArchiveImportResult* result );

} // namespace LegacyChatArchiveBuilder

#endif // MM_LEGACYCHATARCHIVEBUILDER_H
