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

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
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
 * **Read when the screen opens** (open()), and by Core once a day where a
 * Mini App here may have a newer version (SmartCatalogueCheck): updateCount()
 * says how many do, for the badges. An
 * entry's `installedVersion` is 0 when it is not here. **`packs` is empty
 * until a content bundle can be installed**: nothing speaks of packs until then.
 */
class CatalogueController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantList miniApps READ miniApps NOTIFY entriesChanged )
  Q_PROPERTY( QVariantList packs READ packs NOTIFY entriesChanged )
  Q_PROPERTY( int updateCount READ updateCount NOTIFY entriesChanged )
  Q_PROPERTY( bool offersMiniApps READ offersMiniApps CONSTANT )
  Q_PROPERTY( QDateTime lastRead READ lastRead NOTIFY entriesChanged )
  Q_PROPERTY( QString readState READ readState NOTIFY readStateChanged )
  Q_PROPERTY( bool available READ available NOTIFY readStateChanged )
  Q_PROPERTY( bool fetchAllowed READ fetchAllowed NOTIFY readStateChanged )
  Q_PROPERTY( QString busyId READ busyId NOTIFY progressChanged )
  Q_PROPERTY( int percent READ percent NOTIFY progressChanged )
  Q_PROPERTY( bool installing READ installing NOTIFY progressChanged )
  Q_PROPERTY( QVariantMap icons READ icons NOTIFY iconsChanged )
  Q_PROPERTY( QVariantMap results READ results NOTIFY resultsChanged )

public:
  explicit CatalogueController( CoreClient& client, QObject* parent = nullptr );

  /** @brief The reader and the installer, on Core's thread; borrowed. \p installer may be null: a build with no Mini Apps. */
  void setBackend( CatalogueReader* reader, CatalogueInstaller* installer );

  /**
   * @brief The Mini Apps offered, by name, the ones with an update first.
   *
   * **One updated keeps its place until the screen opens again**: a row that moves as its button is pressed puts another under the finger.
   */
  [[nodiscard]] const QVariantList& miniApps() const noexcept { return m_miniApps; }
  /** @brief How many Mini Apps installed here have a newer version in the catalogue. One not installed never counts. */
  [[nodiscard]] int updateCount() const;
  /** @brief CataloguePolicy::offersMiniApps() here: whether this platform is offered the Mini Apps at all. */
  [[nodiscard]] bool offersMiniApps() const noexcept;
  [[nodiscard]] const QVariantList& packs() const noexcept { return m_packs; }
  [[nodiscard]] QDateTime lastRead() const { return m_lastRead; }
  /** @brief "idle" (no read yet), "reading", "ok", "unreachable", "untrusted" or "off". */
  [[nodiscard]] const QString& readState() const noexcept { return m_readState; }
  /** @brief Whether this BeeBEEP has a catalogue: every way in is shown only then, and only where it may be fetched. False until Core has answered. */
  [[nodiscard]] bool available() const noexcept { return m_available; }
  [[nodiscard]] bool fetchAllowed() const noexcept { return m_fetchAllowed; }
  /** @brief The entry being downloaded or installed; empty when none. */
  [[nodiscard]] const QString& busyId() const noexcept { return m_busyId; }
  [[nodiscard]] int percent() const noexcept { return m_percent; }
  /** @brief True once the download is over and the installer has it. */
  [[nodiscard]] bool installing() const noexcept { return m_installing; }
  /**
   * @brief The entries' icons, id to the URL that shows it (CatalogueIconProvider); an entry with none, or whose has not come, is not there.
   *
   * **Deliberately beside the entries, not in them**: they come one by one
   * after the list, and a list replaced each time would lose the place and
   * the focus of whoever is reading it.
   */
  [[nodiscard]] const QVariantMap& icons() const noexcept { return m_icons; }
  /** @brief The PNG of entry \p id's icon, already checked; empty when there is none. */
  [[nodiscard]] QByteArray iconPng( const QString& id ) const { return m_iconPngs.value( id ); }

  /**
   * @brief The last result of each entry, its id to `text`, the words said on its card, and `installed`, true when this very install put it here.
   *
   * "Already have it" is not `installed`. A result that is goes when the screen
   * opens again (open()): from then on the entry's own state says it.
   */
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
  /** @brief **Testing only**: these packs, as once a content bundle can be installed. */
  void setPacksForTesting( const QVariantList& packs );
  /** @brief **Testing only**: a catalogue there or not, and to be fetched or not, as the platform and the administrator decide. */
  void setAvailableForTesting( bool available, bool fetch_allowed = true );
  /** @brief **Testing only**: entry \p id's last result, as an install's end sets it; an empty text clears it. */
  void setResultForTesting( const QString& id, const QString& text, bool installed ) { setResult( id, text, installed ); }
  /** @brief **Testing only**: the entries' icons, id to PNG, with no reader behind them. */
  void setIconsForTesting( const QHash<QString, QByteArray>& icons ) { setIcons( icons ); }
  /** @brief **Testing only**: the state of the last read. */
  void setReadStateForTesting( const QString& state );

signals:
  void entriesChanged();
  void readStateChanged();
  void progressChanged();
  void iconsChanged();
  void resultsChanged();
  /** @brief install() was called; for the tests. */
  void installRequested( const QString& id );

private:
  void setReadState( const QString& state );
  void refreshIcons();
  void setIcons( const QHash<QString, QByteArray>& icons );
  void setResult( const QString& id, const QString& text, bool installed );
  void setProgress( const QString& id, int percent, bool installing );

  /** @brief Takes the entries read, ordered as miniApps() says. */
  void takeEntries( const QVariantList& mini_apps );

  CoreClient& m_client;
  CatalogueReader* mp_reader{ nullptr };
  CatalogueInstaller* mp_installer{ nullptr };
  QVariantList m_miniApps;
  QSet<QString> m_listedFirst;  /**< The entries seen with an update since the screen opened. */
  QVariantList m_packs;
  QDateTime m_lastRead;
  QString m_readState{ QStringLiteral( "idle" ) };
  bool m_available{ false };
  bool m_fetchAllowed{ true };
  QString m_busyId;
  int m_percent{ 0 };
  bool m_installing{ false };
  QHash<QString, QByteArray> m_iconPngs;
  QVariantMap m_icons;
  QVariantMap m_results;
};

#endif // MM_CATALOGUECONTROLLER_H
