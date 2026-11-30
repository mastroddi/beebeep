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

#ifndef MM_CATALOGUEINSTALLER_H
#define MM_CATALOGUEINSTALLER_H

#include "MiniAppInstaller.h"

#include "CatalogueReader.h"

#include <QObject>
#include <QString>

/**
 * @class CatalogueInstaller
 * @brief Downloads an entry of the catalogue and hands it to the installer: the one way from "Install" on the catalogue to a Mini App in place.
 *
 * **The catalogue lists, the bundle proves**: the verified file goes through
 * MiniAppInstaller's own door with the entry's id and version, so a signed
 * bundle other than the one listed is refused there. The downloaded file is
 * removed either way. Lives on Core's thread, as the reader and the
 * installer do. One at a time: the reader refuses a second download.
 */
class CatalogueInstaller : public QObject
{
  Q_OBJECT
public:
  /**
   * @param reader Lists and downloads; borrowed, must outlive this object.
   * @param installer Puts the bundle in place; borrowed, must outlive this object.
   * @param language The language an entry's name is said in (`it`, `pt_BR`, empty: English).
   * @param parent Owner; null for a parentless object.
   */
  CatalogueInstaller( CatalogueReader& reader, MiniAppInstaller& installer, const QString& language, QObject* parent = nullptr );

  /** @brief Downloads entry \p id and installs it; finished() follows once for each call, never before this returns. */
  void install( const QString& id );

  /** @brief Abandons the download under way; once the installer has it, it goes to its end. */
  void cancel();

  /** @brief True from install() until its finished(). */
  [[nodiscard]] bool isBusy() const noexcept { return !m_id.isEmpty(); }

  /** @brief The language an entry's name is said in. */
  [[nodiscard]] const QString& language() const noexcept { return m_language; }

signals:
  /** @brief The end of an install(), in words: Status::Refused with what the person reads, or the installer's own result. */
  void finished( const QString& id, const MiniAppInstaller::Result& result );

private:
  void onDownloadFinished( const QString& id, CatalogueReader::DownloadOutcome outcome, const QString& path );
  void onInstallFinished( const MiniAppInstaller::Result& result );
  [[nodiscard]] QString nameOf( const QString& id ) const;

  CatalogueReader& m_reader;
  MiniAppInstaller& m_installer;
  QString m_language;
  QString m_id;              /**< The entry under way; empty when none. */
  QString m_downloadedPath;  /**< Set while the installer holds it. */
};

#endif // MM_CATALOGUEINSTALLER_H
