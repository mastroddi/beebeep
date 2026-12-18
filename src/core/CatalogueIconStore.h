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

#ifndef MM_CATALOGUEICONSTORE_H
#define MM_CATALOGUEICONSTORE_H

#include "CatalogueEntry.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>

class QNetworkReply;

/**
 * @class CatalogueIconStore
 * @brief The icons of the catalogue's entries: fetched once, checked against the signed catalogue, kept beside its copy.
 *
 * **Nothing is believed before its hash**: an icon counts only when its size
 * and its SHA-256 are the entry's, on its way in and each time it is read
 * back from the disk. Nothing here decodes a picture.
 *
 * **An icon that cannot be had is no failure**: its entry goes without, and it
 * is asked again at the next catalogue accepted. One transfer at a time, in
 * the entries' order. One already here is never asked again: only a new hash
 * is a new icon.
 */
class CatalogueIconStore : public QObject
{
  Q_OBJECT
public:
  /** @brief Starts the transfer of a file beside the catalogue, cut past \p max_bytes; null when nothing may be fetched. */
  using Getter = std::function<QNetworkReply*( const QString& file_name, qint64 max_bytes )>;

  explicit CatalogueIconStore( Getter getter, QObject* parent = nullptr );
  ~CatalogueIconStore() override;

  /** @brief Where the icons are kept (`<data>/catalogue/icons`), made when the first comes. */
  void setFolder( const QString& folder );

  /** @brief The icons of \p entries kept on the disk, those still good; nothing is fetched nor removed. */
  void loadKept( const QList<CatalogueEntry>& entries );

  /** @brief A catalogue was accepted: the icons missing are fetched, those of entries gone or changed are removed. */
  void update( const QList<CatalogueEntry>& entries );

  /** @brief The PNG of entry \p id, its hash the catalogue's; empty when there is none. */
  [[nodiscard]] QByteArray icon( const QString& id ) const { return m_icons.value( id ); }

  /** @brief True while icons are still being fetched. */
  [[nodiscard]] bool isFetching() const noexcept { return !mp_reply.isNull(); }

signals:
  /** @brief icon() changed for some entry. */
  void iconsChanged();

private:
  [[nodiscard]] QString pathOf( const CatalogueEntry& entry ) const;
  [[nodiscard]] bool isTheEntrys( const CatalogueEntry& entry, const QByteArray& bytes ) const;
  void takeKept( const QList<CatalogueEntry>& entries );
  void removeOthers( const QList<CatalogueEntry>& entries ) const;
  void fetchNext();
  void onFinished( const CatalogueEntry& entry );
  void stop();

  Getter m_getter;
  QString m_folder;
  QHash<QString, QByteArray> m_icons; /**< Entry id to its verified PNG. */
  QList<CatalogueEntry> m_missing;    /**< Still to be asked, in order. */
  QPointer<QNetworkReply> mp_reply;
};

#endif // MM_CATALOGUEICONSTORE_H
