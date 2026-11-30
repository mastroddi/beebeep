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

#ifndef MM_CATALOGUEENTRY_H
#define MM_CATALOGUEENTRY_H

#include <QByteArray>
#include <QDate>
#include <QMap>
#include <QString>

/**
 * @struct CatalogueEntry
 * @brief One bundle `catalogue.json` lists, its fields already checked by CatalogueFile.
 *
 * **It lists, the bundle proves**: what installs is the bundle's own signed
 * manifest; these fields only say what to show and which bytes to fetch.
 * **Deliberately bare fields**: a plain data holder with no invariant of its
 * own. The `*File` names are plain names, never paths; the base address is
 * the reader's, never the catalogue's.
 */
struct CatalogueEntry
{
  QString id;
  QMap<QString, QString> names;
  QMap<QString, QString> descriptions;
  quint32 version{ 0 };
  QString authorName;
  QString authorUrl;
  QString homepage;
  QString license;
  QDate released;
  int sdk{ 1 };
  QString file;             /**< `<id>-<version>.beebundle`. */
  qint64 size{ 0 };         /**< The file's bytes: a download is never longer. */
  QByteArray sha256;        /**< Raw, 32 bytes. */
  QString iconFile;         /**< `<id>.png`; empty without an icon. */
  qint64 iconSize{ 0 };
  QByteArray iconSha256;
  QString screenshotFile;   /**< `<id>.webp`; empty without a screenshot. */
  qint64 screenshotSize{ 0 };
  QByteArray screenshotSha256;
  QMap<QString, QString> screenshotCaptions;
};

#endif // MM_CATALOGUEENTRY_H
