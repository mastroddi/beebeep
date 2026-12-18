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

#ifndef MM_UPDATECHECKER_H
#define MM_UPDATECHECKER_H

#include "SiteRequest.h"
#include "UpdateConfig.h"
#include "UpdatePolicy.h"
#include "UpdateTrust.h"

#include <QByteArray>
#include <QDate>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

/**
 * @class UpdateChecker
 * @brief Reads the signed `latest.json` now and then and tells Core of a newer BeeBEEP: the one place BeeBEEP itself reaches the Internet.
 *
 * Owned by Core and living on its thread: the HTTP runs on Qt's own, the
 * file is a few hundred bytes. **The first check** comes
 * UpdateConfig::updateCheckStartDelaySecs after start() plus up to a
 * minute, **the next ones** every updateCheckPeriodHours plus up to an
 * hour.
 *
 * **At most one a calendar day** (SmartUpdateNotice::checksToday()): a
 * timer's shot on a day already checked is skipped, so a restart does not
 * check again and the site's count of a day is the machines used that day.
 * **The day is used up only when a server answered**, whatever the answer:
 * offline it is not, and the next start tries again. checkNow() asked by hand
 * is not limited.
 *
 * **One check**: the file, then its `.sig` (the same URL plus ".sig"),
 * the signatures verified -- pure Ed25519 over the file's exact bytes, N
 * of them, each under the two compiled-in keys (the plugin signing key,
 * "online", and UpdateOfflineKey.h's, "offline": UpdateFileSignatures) --
 * before a byte is parsed; then ReleaseFile reads it and SmartUpdateTrust
 * decides from which key signed it: an older file replayed is refused, an
 * offline-signed file may lower the floor once, name a page off
 * beebeep.net, or end the online key's trust. fileAccepted() follows a
 * good one, trustChanged() what it changed beyond the serial. **Any failure is
 * silent** to the person (offline, DNS, TLS, 404, a timeout, a wrong kind,
 * an older serial): one qCDebug, the next try at the next period. **A bad
 * signature is a qCWarning**, the one failure that says something is wrong.
 *
 * **The request is the same for everybody**: every header Qt would send
 * from the system is set (`User-Agent: BeeBEEP`, `Accept-Language: *`,
 * `Accept-Encoding: identity`); no query, no id, no version, no cookie,
 * no cache, redirects on the same host and scheme only, at most
 * ReleaseFile::c_maxBytes read, a transfer timeout. The system's proxy,
 * for this manager alone. What the server still sees is the address and
 * the TLS library's handshake, as for any browser.
 *
 * **Never where a store updates BeeBEEP** (checksOn()): iOS, whose store
 * also refuses an app pointing elsewhere, and Android unless it was
 * installed from an APK file, which nothing updates by itself. start() is a
 * no-op there, as with the administrator's `[Updates] Check=off`.
 */
class UpdateChecker : public QObject
{
  Q_OBJECT

public:
  /** @brief How long one transfer may take, the file's or the signature's. */
  static constexpr int c_transferTimeoutMsecs = SiteRequest::c_transferTimeoutMsecs;

  /**
   * @brief True where an installation checks at all, from what it is.
   *
   * **On Android only "apk"**: "store" is updated by Google Play, and
   * "other" is another store or a doubt, where a page with an APK signed by
   * us may not even install over what is there.
   * @param platform ReleaseFile::platformName()'s word.
   * @param package InstallationPackage::detect()'s word; read on Android alone.
   */
  [[nodiscard]] static bool checksOn( const QString& platform, const QString& package );

  explicit UpdateChecker( QObject* parent = nullptr );
  ~UpdateChecker() override;

  /** @brief The administrator's switch and source; read at the next start() or check. */
  void setPolicy( const UpdatePolicy& policy );

  /** @brief False under the administrator's `[Updates] Check=off`. Not whether a check runs here: a store's BeeBEEP never checks (checksOn()). */
  [[nodiscard]] bool checksAllowed() const noexcept { return m_policy.checks; }

  /** @brief The delays; an armed timer is armed again with the new period at its next shot. */
  void setConfig( const UpdateConfig& config );

  /** @brief What was kept before (`[Updates] Serial`, `FloorReset`, `OnlineKeyRevoked`): a file below the floor is refused. */
  void setTrust( const UpdateTrust& trust ) noexcept;

  /** @brief What is kept so far. */
  [[nodiscard]] const UpdateTrust& trust() const noexcept;

  /** @brief The highest serial accepted so far: trust().floor. */
  [[nodiscard]] qint64 highestSerial() const noexcept;

  /** @brief The interface's language, as the loaded translation names it ("it", "pt_BR"; empty for none): the query's `lang`. */
  void setInterfaceLanguage( const QString& translation_language );

  /** @brief The local date of the last check a server answered (`[Updates] LastCheckDate`), invalid before any. */
  void setLastCheckDate( const QDate& date ) noexcept;

  /** @brief The local date of the last check a server answered, invalid before any. */
  [[nodiscard]] QDate lastCheckDate() const noexcept;

  /** @brief What today is: an invalid date when the clock cannot be believed, which holds no check back. The system's date by default. */
  void setTodayFunction( std::function<QDate()> today );

  /** @brief Arms the first check, unless this installation (checksOn()) or the policy says no. Idempotent. Requires a live QCoreApplication. */
  void start();

  /** @brief Disarms the timer and abandons a check under way. */
  void stop();

  /** @brief True between start() (that armed) and stop(). */
  [[nodiscard]] bool isRunning() const noexcept;

  /** @brief Checks at once, the timer left as it is; a check already under way is not doubled. A no-op while not running. */
  void checkNow();

  /** @brief **Testing only**: the two public keys the signatures are checked against, in place of the compiled-in ones. */
  void setSigningPublicKeysForTesting( const QByteArray& online_key, const QByteArray& offline_key );

  /** @brief **Testing only**: plain http accepted for a loopback source, no proxy, no random part in the delays, and \p transfer_timeout_msecs per transfer. */
  void setLoopbackForTesting( int transfer_timeout_msecs );

  /** @brief **Testing only**: the first check this many milliseconds after start(), in place of the seconds of the config. */
  void setStartDelayForTesting( int msecs ) noexcept;

  /** @brief **Testing only**: the period in milliseconds, in place of the hours of the config. */
  void setPeriodForTesting( int msecs ) noexcept;

signals:
  /**
   * @brief A signed file of this kind, its serial not older than the highest accepted, was read.
   * @param serial Its serial: store it as the new highest.
   * @param version The version it names for this platform; empty when it names none.
   * @param page Its download page; empty when it names none.
   */
  void fileAccepted( qint64 serial, const QString& version, const QString& page );

  /**
   * @brief An accepted file changed the kept floor reset or revoked the online key: store them with the serial.
   * @param floor_reset The highest `floorReset` obeyed.
   * @param online_key_revoked True once the online key is no longer trusted for the update file.
   */
  void trustChanged( qint64 floor_reset, bool online_key_revoked );

  /** @brief A server answered a check on \p date: store it as the day's check. */
  void lastCheckDateChanged( const QDate& date );

  /** @brief Each check's end, good or not -- for the tests and the console. */
  void checkFinished( bool accepted );

private:
  /** @brief Arms the timer for the next check, \p first for the start's delay. */
  void arm( bool first );

  /** @brief One GET of \p url with the request every BeeBEEP sends. */
  [[nodiscard]] QNetworkReply* get( const QUrl& url );

  /** @brief A timer's shot: one check unless today had one already, then the next shot armed. */
  void onTimerShot();

  /** @brief A server answered \p reply: today's check is used up. Not for a transfer that reached none. */
  void noteServerAnswered( const QNetworkReply* reply );

  /** @brief The file arrived: fetch its signature. */
  void onFileFinished();

  /** @brief The signature arrived: verify, read, accept. */
  void onSignatureFinished();

  /** @brief Ends the check under way, \p accepted or not, with one log line saying why. */
  void finish( bool accepted, const QString& why );

  /** @brief True when \p url may be read: https, or plain http on loopback in a test. */
  [[nodiscard]] bool isSourceAllowed( const QUrl& url ) const;

  UpdatePolicy m_policy;
  UpdateConfig m_config;
  UpdateTrust m_trust;
  QDate m_lastCheckDate;
  QString m_interfaceLanguage; /**< See setInterfaceLanguage(). */
  std::function<QDate()> m_today;
  QByteArray m_onlinePublicKey;  /**< The plugin signing key: on the build machines. */
  QByteArray m_offlinePublicKey; /**< UpdateOfflineKey.h's: on the maintainer's stick. */
  bool m_running{ false };
  bool m_loopbackForTesting{ false };
  int m_transferTimeoutMsecs{ c_transferTimeoutMsecs };
  int m_startDelayForTestingMsecs{ -1 };
  int m_periodForTestingMsecs{ -1 };
  QTimer m_timer;
  QNetworkAccessManager* mp_manager{ nullptr }; /**< Made at the first check, on this object's thread; a child. */
  QPointer<QNetworkReply> mp_reply;             /**< The transfer under way, the file's or the signature's. */
  QByteArray m_fileBytes;                       /**< The file, held while its signature is fetched. */
};

#endif // MM_UPDATECHECKER_H
