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


#ifndef MM_SCREENSHOTSOURCEMODEL_H
#define MM_SCREENSHOTSOURCEMODEL_H

#include <QAbstractListModel>
#include <QList>
#include <QSize>
#include <QString>
#include <QVariantMap>

class QImage;
class ScreenshotBackendInterface;

/**
 * @class ScreenshotSourceModel
 * @brief What a screenshot can be taken of, for the Screenshot dialog (context property `screenshotSources`): the screens, then the other programs' windows, each with a thumbnail.
 *
 * **The screens first**, in the platform's order, the one BeeBEEP's
 * window is on marked (`current`); **then the windows**, front to back,
 * where the platform lists them (ScreenshotBackendInterface::
 * canListWindows()). **The screens' thumbnails at once**, in refresh(),
 * before the dialog shows -- a screen's picture taken later would have the
 * dialog in it; **the windows' one at a time**, one per turn of the event
 * loop, so the dialog opens at once with the titles and fills while the
 * user looks (about 40 ms a window on Windows). **clear()** when the
 * dialog closes forgets them all: pictures of other programs are not kept
 * a moment longer, and an answer that comes after belongs to nobody.
 *
 * **A thumbnail is a data URL** (a JPEG, at most thumbnailSize):
 * **Rejected an image provider**, one more class with its own threading
 * rules for a few dozen small pictures that live as long as a dialog.
 */
class ScreenshotSourceModel : public QAbstractListModel
{
  Q_OBJECT
  Q_PROPERTY( int count READ rowCount NOTIFY countChanged )
  Q_PROPERTY( int windowCount READ windowCount NOTIFY countChanged )
public:
  enum Roles
  {
    KindRole = Qt::UserRole + 1,
    SourceIdRole,
    TitleRole,
    DetailRole,
    CurrentRole,
    ThumbnailRole
  };

  /** @brief The box a thumbnail fits in, its proportions kept. */
  static constexpr QSize c_thumbnailSize = QSize( 320, 200 );

  explicit ScreenshotSourceModel( ScreenshotBackendInterface& backend, QObject* parent = nullptr );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
  /** @brief How many of the rows are windows. */
  [[nodiscard]] int windowCount() const;

  /** @brief True when there is something to choose: more than one screen, or windows the platform lists; else the screenshot is taken at once. */
  [[nodiscard]] Q_INVOKABLE bool offersChoice() const;
  /** @brief Lists the screens and the windows again; the screens' thumbnails now, the windows' one at a time after. */
  Q_INVOKABLE void refresh();
  /** @brief Forgets every source and thumbnail; an answer still on its way is dropped. */
  Q_INVOKABLE void clear();
  /** @brief The first source titled title, as {kind, sourceId}; empty when none -- what a scripted scene chooses by. */
  [[nodiscard]] Q_INVOKABLE QVariantMap sourceTitled( const QString& title ) const;

signals:
  void countChanged();

private:
  struct Source
  {
    QString kind;
    QString id;
    QString title;
    QString detail;
    bool current = false;
    QString thumbnail;
  };

  void loadNextThumbnail();
  void setThumbnail( int row, const QImage& picture );

  ScreenshotBackendInterface& m_backend;
  QList<Source> m_sources;
  int m_nextThumbnail = 0;
  quint64 m_generation = 0;
};

#endif // MM_SCREENSHOTSOURCEMODEL_H
