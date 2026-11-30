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

#ifndef MM_CHATARCHIVEENTRYMODEL_H
#define MM_CHATARCHIVEENTRYMODEL_H

#include "ChatArchiveContent.h"

#include <QAbstractListModel>
#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QList>
#include <QStringList>
#include <QUrl>
#include <QUuid>
#include <QVariantMap>

class ChatArchiveImageCache;
class CoreClient;
class VoicePlaybackController;

/**
 * @class ChatArchiveEntryModel
 * @brief The entries of the archive on screen, for the read-only viewer: rich text filled for the theme, searchable, exportable.
 *
 * Setting archiveId loads that archive asynchronously from `beecache.db`
 * (loading, then the rows) and puts its thumbnails in ChatArchiveImageCache
 * for `image://archive/`. Each entry is stored once for every theme, with
 * placeholders this model fills from the colours the screen sets: the
 * meta colour for dates and system lines, the icons' colour, the thumbnail
 * height, and every colour the old client chose made legible on the
 * background (ColorContrast::legibleOn()).
 *
 * **One model for the window, as the conversation's**: the viewer shown
 * sets its archiveId when it becomes the one looked at.
 */
class ChatArchiveEntryModel : public QAbstractListModel
{
  Q_OBJECT
  Q_PROPERTY( QString archiveId READ archiveId WRITE setArchiveId NOTIFY archiveIdChanged )
  Q_PROPERTY( bool loading READ isLoading NOTIFY loadingChanged )
  Q_PROPERTY( bool loadFailed READ loadFailed NOTIFY loadingChanged )
  Q_PROPERTY( QColor metaColor READ metaColor WRITE setMetaColor NOTIFY themeChanged )
  Q_PROPERTY( QColor iconColor READ iconColor WRITE setIconColor NOTIFY themeChanged )
  Q_PROPERTY( QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY themeChanged )
  Q_PROPERTY( int thumbnailHeight READ thumbnailHeight WRITE setThumbnailHeight NOTIFY themeChanged )
  Q_PROPERTY( QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged )
  Q_PROPERTY( int matchCount READ matchCount NOTIFY matchesChanged )
public:
  /** @brief The height a thumbnail is shown at unless the screen says otherwise: the old client's own. */
  static constexpr int c_defaultThumbnailHeight = 120;

  enum Roles
  {
    HtmlRole = Qt::UserRole + 1,
    PlainTextRole,
    IsMatchRole
  };

  ChatArchiveEntryModel( CoreClient& core_client, ChatArchiveImageCache& image_cache, QObject* parent = nullptr );
  ~ChatArchiveEntryModel() override;

  /** @brief The player an archived voice message plays in; null leaves playVoice() doing nothing. */
  void setVoicePlayer( VoicePlaybackController* voice_player ) noexcept;

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  [[nodiscard]] QString archiveId() const;
  void setArchiveId( const QString& archive_id );
  [[nodiscard]] inline bool isLoading() const noexcept { return m_loading; }
  [[nodiscard]] inline bool loadFailed() const noexcept { return m_loadFailed; }

  [[nodiscard]] inline QColor metaColor() const noexcept { return m_metaColor; }
  void setMetaColor( const QColor& color );
  [[nodiscard]] inline QColor iconColor() const noexcept { return m_iconColor; }
  void setIconColor( const QColor& color );
  [[nodiscard]] inline QColor backgroundColor() const noexcept { return m_backgroundColor; }
  void setBackgroundColor( const QColor& color );
  [[nodiscard]] inline int thumbnailHeight() const noexcept { return m_thumbnailHeight; }
  void setThumbnailHeight( int height );

  [[nodiscard]] inline const QString& searchText() const noexcept { return m_searchText; }
  void setSearchText( const QString& text );
  [[nodiscard]] inline int matchCount() const noexcept { return static_cast<int>( m_matches.size() ); }

  /** @return The row of the next match after from (before it, backwards), wrapping around; -1 when nothing matches. */
  [[nodiscard]] Q_INVOKABLE int nextMatch( int from, bool backwards = false ) const;

  /**
   * @brief What a click on link does, decided here so the screen only carries it out.
   * @return `action`: "external" or "open" with `url`; "missing" with `path` (a file or folder no longer there);
   *         "voice" (playVoice() plays it); "missingVoice"; "none".
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap linkAction( const QString& link ) const;

  /** @brief Plays (or pauses) an archived voice message in the conversation's own player. */
  Q_INVOKABLE void playVoice( const QString& link );

  /** @return Where an export is proposed: `<title>.html` in the Documents folder. */
  [[nodiscard]] Q_INVOKABLE QUrl suggestedExportUrl() const;

  /**
   * @brief Writes the archive to one self-contained, unencrypted `.html` file: light colours, thumbnails embedded, links as they are.
   * @return False when it could not be written.
   */
  Q_INVOKABLE bool exportTo( const QUrl& file_url );

  /** @return An entry's HTML with its placeholders filled; static and pure, for the export and the tests. */
  [[nodiscard]] static QString themedHtml( const QString& html, const QColor& meta_color, const QColor& icon_color, const QColor& background_color,
                                           int thumbnail_height );

signals:
  void archiveIdChanged();
  void loadingChanged();
  void themeChanged();
  void searchTextChanged();
  void matchesChanged();

private:
  void onContentLoaded( const QUuid& archive_id, const ChatArchiveContent& content, const QHash<QByteArray, QByteArray>& thumbnails, bool ok );
  void releaseImages();
  /** @return The title of archive_id in the published list; empty when it is not there. */
  [[nodiscard]] QString titleOf( const QUuid& archive_id ) const;
  void updateMatches();
  /**
   * @brief A thumbnail as the export embeds it: decoded and encoded again as PNG, empty when its bytes are no image.
   *
   * **Deliberately never the stored bytes**: what an old folder's cache held
   * is embedded in a file the person may share, and only a picture belongs there.
   */
  [[nodiscard]] QByteArray exportedPng( const QString& hash_hex, QHash<QString, QByteArray>& exported_pngs ) const;

  CoreClient& m_coreClient;
  ChatArchiveImageCache& m_imageCache;
  VoicePlaybackController* mp_voicePlayer = nullptr;

  QUuid m_archiveId;
  QString m_title;
  bool m_loading = false;
  bool m_loadFailed = false;
  QStringList m_entries;
  QStringList m_plainTexts; ///< Beside m_entries: the accessible names and what a search matches.
  QHash<QString, QByteArray> m_thumbnailBytes; ///< Hash hex -> the PNG as stored, for the export.

  QColor m_metaColor = QColor( QStringLiteral( "#555555" ) );
  QColor m_iconColor = QColor( QStringLiteral( "#555555" ) );
  QColor m_backgroundColor = QColor( QStringLiteral( "#ffffff" ) );
  int m_thumbnailHeight = c_defaultThumbnailHeight;

  QString m_searchText;
  QList<int> m_matches; ///< Sorted rows.
};

#endif // MM_CHATARCHIVEENTRYMODEL_H
