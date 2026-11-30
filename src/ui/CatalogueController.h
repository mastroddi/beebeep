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

#ifndef MM_CATALOGUECONTROLLER_H
#define MM_CATALOGUECONTROLLER_H

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class CatalogueInstaller;
class CatalogueReader;
class CoreClient;

/**
 * @class CatalogueController
 * @brief The catalogue as QML sees it (context property `catalogueController`): what the site offers, how the last read went, a download's progress.
 *
 * The reader and the installer live on Core's thread: every call is posted
 * there and every answer comes back as a copy, so QML never touches them.
 * **Read when the screen opens** (open()), never in the background. An
 * entry's `installedVersion` is 0 when it is not here. **`packs` is empty
 * until a content bundle can be installed**: the section is there, and says
 * so, from the first version.
 */
class CatalogueController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantList miniApps READ miniApps NOTIFY entriesChanged )
  Q_PROPERTY( QVariantList packs READ packs NOTIFY entriesChanged )
  Q_PROPERTY( QDateTime lastRead READ lastRead NOTIFY entriesChanged )
  Q_PROPERTY( QString readState READ readState NOTIFY readStateChanged )
  Q_PROPERTY( bool fetchAllowed READ fetchAllowed NOTIFY readStateChanged )
  Q_PROPERTY( QString busyId READ busyId NOTIFY progressChanged )
  Q_PROPERTY( int percent READ percent NOTIFY progressChanged )
  Q_PROPERTY( bool installing READ installing NOTIFY progressChanged )
  Q_PROPERTY( QVariantMap results READ results NOTIFY resultsChanged )

public:
  explicit CatalogueController( CoreClient& client, QObject* parent = nullptr );

  /** @brief The reader and the installer, on Core's thread; borrowed. \p installer may be null: a build with no Mini Apps. */
  void setBackend( CatalogueReader* reader, CatalogueInstaller* installer );

  [[nodiscard]] const QVariantList& miniApps() const noexcept { return m_miniApps; }
  [[nodiscard]] const QVariantList& packs() const noexcept { return m_packs; }
  [[nodiscard]] QDateTime lastRead() const { return m_lastRead; }
  /** @brief "idle" (no read yet), "reading", "ok", "unreachable", "untrusted" or "off". */
  [[nodiscard]] const QString& readState() const noexcept { return m_readState; }
  [[nodiscard]] bool fetchAllowed() const noexcept { return m_fetchAllowed; }
  /** @brief The entry being downloaded or installed; empty when none. */
  [[nodiscard]] const QString& busyId() const noexcept { return m_busyId; }
  [[nodiscard]] int percent() const noexcept { return m_percent; }
  /** @brief True once the download is over and the installer has it. */
  [[nodiscard]] bool installing() const noexcept { return m_installing; }
  /** @brief The last result of each entry, id to the words said on its card. */
  [[nodiscard]] const QVariantMap& results() const noexcept { return m_results; }

  /** @brief The screen opened: reads the catalogue. */
  Q_INVOKABLE void open();
  /** @brief Downloads and installs entry \p id. */
  Q_INVOKABLE void install( const QString& id );
  /** @brief Abandons the download under way. */
  Q_INVOKABLE void cancel();
  /** @brief The installed Mini Apps changed: the entries' states follow. */
  Q_INVOKABLE void refreshInstalled();

  /** @brief **Testing only**: these entries, with no reader behind them, read at last_read (none by default). */
  void setEntriesForTesting( const QVariantList& mini_apps, const QDateTime& last_read = QDateTime() );
  /** @brief **Testing only**: the state of the last read. */
  void setReadStateForTesting( const QString& state );

signals:
  void entriesChanged();
  void readStateChanged();
  void progressChanged();
  void resultsChanged();
  /** @brief install() was called; for the tests. */
  void installRequested( const QString& id );

private:
  void setReadState( const QString& state );
  void setProgress( const QString& id, int percent, bool installing );

  CoreClient& m_client;
  CatalogueReader* mp_reader{ nullptr };
  CatalogueInstaller* mp_installer{ nullptr };
  QVariantList m_miniApps;
  QVariantList m_packs;
  QDateTime m_lastRead;
  QString m_readState{ QStringLiteral( "idle" ) };
  bool m_fetchAllowed{ true };
  QString m_busyId;
  int m_percent{ 0 };
  bool m_installing{ false };
  QVariantMap m_results;
};

#endif // MM_CATALOGUECONTROLLER_H
