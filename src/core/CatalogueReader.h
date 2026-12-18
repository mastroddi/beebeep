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

#ifndef MM_CATALOGUEREADER_H
#define MM_CATALOGUEREADER_H

#include "CatalogueCheckFacts.h"
#include "CatalogueFile.h"
#include "CataloguePolicy.h"
#include "UpdateConfig.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>

class CatalogueIconStore;
class QNetworkAccessManager;
class QNetworkReply;

/**
 * @class CatalogueReader
 * @brief Reads the signed catalogue when the person opens it, keeps the last good copy, and downloads what it lists within its size and hash.
 *
 * Owned by Core and living on its thread: the HTTP runs on Qt's own.
 * refresh() is called when the person opens the catalogue, and **at most once
 * a day by itself** (startDailyReads()), where SmartCatalogueCheck says that a
 * Mini App installed here may have a newer version. The first comes as the
 * update check's, UpdateConfig::updateCheckStartDelaySecs after the start
 * plus up to a minute, the next every updateCheckPeriodHours plus up to an
 * hour: a timer of its own, since the update check never runs where a store
 * updates BeeBEEP. The request is SiteRequest's, the update check's, the same
 * from every machine, and never says what is installed.
 *
 * **The last good copy** (`<folder>/catalogue.json` and its `.sig`) is
 * written only after CatalogueFile accepted it, and is verified again when
 * loadKept() reads it, so the screen shows at once, offline included. A
 * failed read leaves it as it was.
 *
 * **The entries' icons come after the catalogue was accepted**, and never
 * change how its read ended: CatalogueIconStore.
 *
 * **A download never holds more than its entry says**: cut at the entry's
 * size, written to `<folder>/downloads/<file>.part`, hashed as it arrives and
 * renamed only when the SHA-256 is the entry's. One at a time.
 */
class CatalogueReader : public QObject
{
  Q_OBJECT
public:
  /** @brief How a read ended. Never on the wire, never stored. */
  enum class ReadOutcome : quint8
  {
    Accepted = 0,    /**< Read and kept. */
    Unreachable = 1, /**< No answer, an HTTP error, a timeout: what the interface calls "could not be read". */
    Untrusted = 2,   /**< The signature, the kind or the serial refused it: "could not be trusted". */
    Off = 3          /**< `[Catalogue] Fetch=off`, or a source that is not https. */
  };

  /** @brief How a download ended. Never on the wire, never stored. */
  enum class DownloadOutcome : quint8
  {
    Verified = 0,     /**< In place, its size and SHA-256 the entry's. */
    Failed = 1,       /**< No answer, an error, or longer or shorter than the entry says. */
    WrongBytes = 2,   /**< Its size, but not its SHA-256. */
    Busy = 3,         /**< Another download is under way. */
    UnknownEntry = 4, /**< No entry of that id in the catalogue. */
    Cancelled = 5     /**< cancelDownload(). */
  };

  explicit CatalogueReader( QObject* parent = nullptr );
  ~CatalogueReader() override;

  /** @brief The administrator's switch and source; read at the next refresh() or download(). */
  void setPolicy( const CataloguePolicy& policy );
  /** @brief False under the administrator's `[Catalogue] Fetch=off`. */
  [[nodiscard]] bool fetches() const noexcept { return m_policy.fetches; }
  /** @brief False when no source is set (CataloguePolicy::exists()): no catalogue, in the interface either. */
  [[nodiscard]] bool hasCatalogue() const noexcept { return m_policy.exists(); }
  /** @brief Where the last good copy and the downloads go (`<data>/catalogue`). */
  void setFolder( const QString& folder );
  /** @brief `[Plugins] bundleMaxBytes`: an entry claiming more is dropped. */
  void setMaxBundleBytes( qint64 max_bytes ) noexcept;
  /** @brief The highest serial accepted before (`[Catalogue] Serial`). */
  void setHighestSerial( qint64 serial ) noexcept;
  /** @brief The highest serial accepted so far. */
  [[nodiscard]] qint64 highestSerial() const noexcept;
  /** @brief When the last good read happened (`[Catalogue] LastRead`), invalid before any. */
  void setLastRead( const QDateTime& when );
  /** @brief When the last good read happened; only ever shown, it decides nothing. */
  [[nodiscard]] QDateTime lastRead() const;

  /** @brief Reads the kept copy, its signature verified again; false, nothing changed, when there is no catalogue (hasCatalogue()), no copy, or it does not verify. */
  bool loadKept();

  /** @brief The entries of the last good catalogue; empty before any. */
  [[nodiscard]] const QList<CatalogueEntry>& entries() const noexcept;

  /** @brief The PNG of entry \p id's icon, checked against the signed catalogue; empty when it has none, or it has not come. */
  [[nodiscard]] QByteArray icon( const QString& id ) const;
  /** @brief True while icons are still being fetched. */
  [[nodiscard]] bool isFetchingIcons() const noexcept;

  /** @brief Reads the catalogue and its signature; readFinished() follows once. A read already under way is not doubled. */
  void refresh();

  /** @brief The delays of the daily read, the update check's; a timer already armed takes them at its next shot. */
  void setConfig( const UpdateConfig& config ) noexcept;

  /** @brief Arms the daily read; \p facts is asked at each shot, on this object's thread. Idempotent. Requires a live QCoreApplication. */
  void startDailyReads( std::function<CatalogueCheckFacts()> facts );

  /** @brief True between refresh() and readFinished(). */
  [[nodiscard]] bool isReading() const noexcept;

  /** @brief Downloads the bundle of entry \p id; downloadFinished() follows once for each call, never before this returns. */
  void download( const QString& id );

  /** @brief Abandons the download under way; downloadFinished( Cancelled ) follows. */
  void cancelDownload();

  /** @brief True while a download runs. */
  [[nodiscard]] bool isDownloading() const noexcept;

  /** @brief **Testing only**: the public key the signature is checked against, in place of the plugin signing key. */
  void setSigningPublicKeyForTesting( const QByteArray& public_key );
  /** @brief **Testing only**: plain http accepted for a loopback source, no proxy, and \p transfer_timeout_msecs per transfer. */
  void setLoopbackForTesting( int transfer_timeout_msecs );
  /** @brief **Testing only**: the first daily read and the period in milliseconds, with no random part. */
  void setDailyDelaysForTesting( int first_msecs, int period_msecs ) noexcept;

signals:
  /** @brief setPolicy() changed what fetches() or hasCatalogue() say. */
  void policyChanged();
  /** @brief The end of a refresh(), whatever it was. */
  void readFinished( CatalogueReader::ReadOutcome outcome );
  /** @brief A catalogue was accepted: store its serial as `[Catalogue] Serial`, and the time as `[Catalogue] LastRead`. */
  void acceptedRead( qint64 serial, const QDateTime& when );
  /** @brief entries() changed. */
  void entriesChanged();
  /** @brief icon() changed for some entry: one came, or the entries did. */
  void iconsChanged();
  /** @brief A download's bytes so far, of \p total. */
  void downloadProgress( const QString& id, qint64 received, qint64 total );
  /** @brief The end of a download(): \p path is the verified file, empty for anything but Verified. */
  void downloadFinished( const QString& id, CatalogueReader::DownloadOutcome outcome, const QString& path );

private:
  [[nodiscard]] QNetworkReply* get( const QUrl& url, qint64 max_bytes );
  [[nodiscard]] QUrl urlOf( const QString& file_name ) const;
  [[nodiscard]] bool isSourceAllowed( const QUrl& url ) const;
  void onFileFinished();
  void onSignatureFinished();
  void finishRead( ReadOutcome outcome, const QString& why );
  void onDownloadReadyRead();
  void onDownloadFinished();
  void finishDownload( DownloadOutcome outcome, const QString& why, const QString& path = QString() );
  void discardPart();
  void armDailyRead( bool first );
  void onDailyShot();

  CataloguePolicy m_policy;
  QString m_folder;
  qint64 m_maxBundleBytes{ 16 * 1024 * 1024 };
  qint64 m_highestSerial{ 0 };
  QDateTime m_lastRead;
  QByteArray m_signingPublicKey;
  bool m_loopbackForTesting{ false };
  int m_transferTimeoutMsecs;
  CatalogueFile m_file;
  CatalogueIconStore* mp_icons;                  /**< A child. */
  QNetworkAccessManager* mp_manager{ nullptr };  /**< Made at the first read, on this object's thread; a child. */
  QPointer<QNetworkReply> mp_readReply;          /**< The catalogue's or its signature's transfer. */
  QByteArray m_fileBytes;                        /**< The file, held while its signature is fetched. */
  QPointer<QNetworkReply> mp_downloadReply;      /**< The bundle's transfer. */
  CatalogueEntry m_downloadEntry;
  QFile m_partFile;
  QCryptographicHash m_partHash{ QCryptographicHash::Sha256 };
  qint64 m_partBytes{ 0 };
  bool m_partOverflowed{ false };
  bool m_cancelling{ false };
  UpdateConfig m_config;                         /**< When the daily read runs. */
  std::function<CatalogueCheckFacts()> m_facts;  /**< Asked at each shot; empty before startDailyReads(). */
  QTimer m_dailyTimer;
  int m_firstForTestingMsecs{ -1 };
  int m_periodForTestingMsecs{ -1 };
};

Q_DECLARE_METATYPE( CatalogueReader::ReadOutcome )
Q_DECLARE_METATYPE( CatalogueReader::DownloadOutcome )

#endif // MM_CATALOGUEREADER_H
