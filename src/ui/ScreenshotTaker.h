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


#ifndef MM_SCREENSHOTTAKER_H
#define MM_SCREENSHOTTAKER_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QStringList>
#include <QTimer>

#include <functional>

class QImage;
class QSettings;
class ScreenshotBackendInterface;

/**
 * @class ScreenshotTaker
 * @brief "Screenshot" in the composer's "+" (context property `screenshotTaker`): BeeBEEP's windows hidden, one screen grabbed, a picture for the composer.
 *
 * **The order of things**, each step from the 5.x's lessons: every window
 * hidden; **the hiding waited for** (until the backend says they are off
 * the screen, at most maxWaitMsecs, then settleMsecs more for a
 * compositor's fade) before the grab; the screen chosen on purpose -- the
 * one BeeBEEP's window is on unless the user picked another, never "the
 * primary"; the windows shown again whatever happened; a picture at the
 * screen's native resolution, never scaled down. **busy** while it grabs:
 * the entry is disabled meanwhile. **Desktop only** (available): a
 * phone's own screenshot already does it.
 *
 * **Another program's window** (takeWindow(), one ScreenshotSourceModel
 * listed): **nothing is hidden for it** -- the platform grabs the window
 * itself, whatever covers it -- and the picture is saved the same way.
 *
 * **The picture**, named "Screenshot <date> <time>" -- the name the
 * receiver sees: **kept** in Pictures/BeeBEEP (picturesFolder()) as a PNG
 * while keepInPictures is on, the default -- the person's own file, where
 * the system keeps its screenshots too, sent from there as any file, and
 * what a click on the sent one opens later (taken()). **Otherwise never on
 * disk**: a lossless WebP (".webp", quality 100: the same pixels, a
 * screen of text three to five times smaller than its PNG) is held in
 * memory under a token (held()), shown in the
 * composer's strip through `image://staged/<token>` (heldImage()), sent
 * from its bytes into the vault (takeHeld()), or let go by discard(). The
 * same when the Pictures folder cannot be made. **Bounded**: at most
 * c_maxHeld at once (full: the composer's entry disabled until one is
 * sent or removed); the strip's clear at a chat switch discards them, and
 * one never sent is lost at quit -- it was never on disk. Without
 * settings (a test's taker) keepInPictures is off and stays off.
 *
 * **Deliberately encoded on the thread pool**: a lossless WebP of a 4K
 * screen takes a fifth of a second on a fast PC, its PNG a tenth, more on a
 * slow one, never the interface's to wait for. busy ends with the grab, so
 * the next picture may be taken while one is encoded; one being encoded for
 * memory counts as held for full, and taken() and held() come in the order
 * the pictures were taken. A Pictures file's name is reserved at once, an
 * empty file, so two quick ones never take the same; one that cannot be
 * written is removed and said, as failed(). Where no
 * WebP writer is found (a Qt without its imageformats plugin) the picture
 * is held as a PNG, one warning: a screenshot never fails over a plugin.
 *
 * **Every picture goes back to who asked for it** (asker): more than one
 * conversation may be alive, each in a window of its own, and all hear
 * the same signals. A conversation takes the pictures that carry itself
 * and leaves the others alone; one held for an asker gone meanwhile is
 * let go here, the one place that knows it.
 */
class ScreenshotTaker : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool busy READ isBusy NOTIFY busyChanged )
  Q_PROPERTY( QStringList screens READ screens NOTIFY screensChanged )
  Q_PROPERTY( int currentScreen READ currentScreen NOTIFY screensChanged )
  Q_PROPERTY( bool keepInPictures READ keepsInPictures WRITE setKeepInPictures NOTIFY keepInPicturesChanged )
  Q_PROPERTY( bool full READ isFull NOTIFY heldChanged )
  Q_PROPERTY( QString picturesFolder READ picturesFolderForDisplay NOTIFY picturesFolderChanged )
  Q_PROPERTY( QString takeBlockedNote READ takeBlockedNote NOTIFY administratorChanged )
  Q_PROPERTY( QString pasteBlockedNote READ pasteBlockedNote NOTIFY administratorChanged )
public:
  /** @brief How often the hiding is checked. */
  static constexpr int c_defaultPollMsecs = 30;
  /** @brief How long after the windows are gone the grab still waits: a compositor fades them out. */
  static constexpr int c_defaultSettleMsecs = 200;
  /** @brief How long the hiding is waited for at most, gone or not. */
  static constexpr int c_defaultMaxWaitMsecs = 1500;
  /** @brief The most pictures held in memory at once, those being encoded among them: ten screens of WebP, a few megabytes at most. */
  static constexpr int c_maxHeld = 10;

  /**
   * @param backend The platform's screens and windows; not owned, must outlive this.
   * @param settings Where keepInPictures is kept (`[Screenshot] KeepInPictures`); nullptr: off, every picture held in memory.
   * @param parent Owner; null for a parentless object.
   */
  explicit ScreenshotTaker( ScreenshotBackendInterface& backend, QSettings* settings = nullptr, QObject* parent = nullptr );

  [[nodiscard]] bool isAvailable() const noexcept;
  [[nodiscard]] bool isBusy() const noexcept { return m_busy; }
  [[nodiscard]] QStringList screens() const;
  [[nodiscard]] int currentScreen() const;

  /** @brief Takes one picture of screen_index (-1: the screen BeeBEEP's window is on) for asker; taken(), held() or failed() follows. Nothing while busy. */
  Q_INVOKABLE void take( int screen_index = -1, QObject* asker = nullptr );
  /** @brief Takes one picture of another program's window, an id ScreenshotSourceModel listed: nothing hidden, the window grabbed itself; taken() or failed() follows. */
  Q_INVOKABLE void takeWindow( const QString& window_id, QObject* asker = nullptr );
  /**
   * @brief Holds a picture pasted into the composer as a screenshot not kept in Pictures is held: in memory, under a token, held() or failed() following.
   *
   * Named "Pasted image <date> <time>", the screenshot's own form, so the
   * receiver tells one from the other. **Deliberately never in the
   * Pictures folder, whatever keepInPictures says**: that switch keeps the
   * screenshots BeeBEEP takes, and a pasted picture is already the
   * person's own wherever it was copied from. Counted in c_maxHeld; a null
   * picture or a full taker is refused with failed() before this returns.
   * Not busy, and on every platform: a phone's clipboard can hold a
   * picture too.
   * @return Whether the picture is being encoded: false when failed() was emitted.
   */
  Q_INVOKABLE bool holdPasted( const QImage& picture, QObject* asker = nullptr );
  /**
   * @brief Holds a picture a Mini App's page shared, as holdPasted() holds a pasted one: never in the Pictures folder, counted in c_maxHeld, held() or failed() following.
   * @param picture Not null: judged and drawn anew before (SharedImage).
   * @param app_name The Mini App's own name: the file is "<app_name> <date> <time>", so the receiver reads where it came from.
   * @param asker The conversation it is for.
   * @return The token it will be held under; empty when failed() was emitted.
   */
  QString holdFromMiniApp( const QImage& picture, const QString& app_name, QObject* asker );
  /** @brief True while the picture of token is still being encoded: neither held nor failed yet. */
  [[nodiscard]] bool isEncoding( const QString& token ) const;
  /** @brief The extension a held picture will carry, heldFormat()'s: ".webp", ".png", or empty when the administrator's file types refuse both. */
  [[nodiscard]] Q_INVOKABLE QString heldExtension() const;

  /**
   * @brief The administrator's file types as the one rule that reads them (FileTransferController::allowsFileType()): file_name allowed or not.
   *
   * **The held format is decided here, from that rule** (heldFormat()):
   * WebP while the types allow it, else PNG, else none -- a screenshot
   * and a pasted picture are then blocked. Without a rule every type is
   * allowed, as without a list.
   */
  void setFileTypeRule( std::function<bool( const QString& file_name )> allows );
  /** @brief beebeep.rc's `[Screenshot] Enabled`: false turns the Screenshot entry off (takeBlockedNote()); a pasted picture is the file types' alone. True unless set. */
  void setAllowedByAdministrator( bool allowed );
  /** @brief "Blocked by the administrator" while the Screenshot entry is turned off -- by beebeep.rc, or by file types that refuse every held format; empty while it may be taken. */
  [[nodiscard]] QString takeBlockedNote() const;
  /** @brief "Blocked by the administrator" while the file types refuse every format a pasted picture could be held in; empty otherwise. */
  [[nodiscard]] QString pasteBlockedNote() const;
  /** @brief Lets go a picture the user gave up: a held one by its token, or a file of the Pictures folder this taker wrote. */
  Q_INVOKABLE void discard( const QString& path_or_token );

  /** @brief A held picture's name, "Screenshot <date> <time>.webp" (".png" where no WebP writer is found); empty for no such token. */
  [[nodiscard]] Q_INVOKABLE QString heldName( const QString& token ) const;
  /** @brief A held picture's bytes, let go here: what is sent. Empty for no such token. */
  [[nodiscard]] QByteArray takeHeld( const QString& token );
  /** @brief A held picture, decoded and scaled within requested (an invalid size: as it is); a null image for no such token. Any thread: the strip's image provider. */
  [[nodiscard]] QImage heldImage( const QString& token, const QSize& requested ) const;
  /** @brief c_maxHeld pictures are held or being encoded: no more is taken until one goes. */
  [[nodiscard]] bool isFull() const;

  /** @brief The test seam: the hiding's check, the settling and the most waited. */
  void setTimings( int poll_msecs, int settle_msecs, int max_wait_msecs );
  /** @brief Whether a picture is kept in picturesFolder() rather than held in memory: `[Screenshot] KeepInPictures`, true unless set; false without settings. */
  [[nodiscard]] bool keepsInPictures() const;
  void setKeepInPictures( bool keep );
  /** @brief The system's Pictures folder and BeeBEEP under it; empty where the system names none. */
  [[nodiscard]] static QString defaultPicturesFolder();
  [[nodiscard]] const QString& picturesFolder() const noexcept { return m_picturesFolder; }
  /** @brief picturesFolder() as the person reads it, with the platform's own separators. */
  [[nodiscard]] QString picturesFolderForDisplay() const;
  /** @brief The test seam: the folder a kept picture goes to. */
  void setPicturesFolder( const QString& folder );
  /** @brief The test seam: the format a held picture is written in ("webp"); one no writer knows stands for a Qt without the WebP plugin. */
  void setHeldFormatForTest( const QByteArray& format ) { m_heldFormat = format; }

signals:
  void busyChanged();
  void screensChanged();
  void keepInPicturesChanged();
  void picturesFolderChanged();
  /** @brief The picture is the file at path, kept in the Pictures folder: a PNG of size pixels; asker is who asked, null when gone or never said. */
  void taken( const QString& path, const QSize& size, QObject* asker );
  /** @brief The picture is held in memory under token, named name: a lossless WebP (or a PNG) of size pixels. In the order the pictures were taken; asker as in taken(). */
  void held( const QString& token, const QString& name, const QSize& size, QObject* asker );
  /** @brief A picture was held or let go: full may have changed. */
  void heldChanged();
  /** @brief The administrator's rule or switch was given: the blocked notes may have changed. */
  void administratorChanged();
  /** @brief No picture: what the user reads; asker as in taken(). */
  void failed( const QString& reason, QObject* asker );

private:
  /** Who asked for a picture: told apart gone from never said. */
  struct Asker
  {
    QPointer<QObject> object;
    bool said = false;
    [[nodiscard]] bool isGone() const { return said && object.isNull(); }
  };

  void onPoll();
  void grabNow();
  /** @brief Reserves the next "Screenshot <date>.png" in the Pictures folder, or a token in memory, and has picture written or encoded on the pool; or says failure. what names it in the log. */
  void save( const QImage& picture, const QString& error, const QString& what, const QString& failure );
  /** @brief The one way in for a picture that comes from outside, never kept in Pictures: refused with failed() while blocked or full, else encoded for memory. Its token; empty when refused. */
  QString holdGiven( const QImage& picture, const QString& name, const QString& what, const QString& failure, QObject* asker );
  /** @brief Has picture, named name (no extension), written to path on the pool -- or encoded into memory under a new token when path is empty; taken(), held() or failed() follows, in the order asked. The token. */
  QString encodeOnPool( const QImage& picture, const QString& name, const QString& path, const QString& what, const QString& failure, const Asker& asker );
  void finish();
  /** @brief The format a picture held in memory is written in: the preferred one (WebP) while a writer exists and the file types allow it, else "png" while they allow it, else empty. */
  [[nodiscard]] QByteArray heldFormat() const;
  /** @brief Whether the file types allow a file of extension (".png"). */
  [[nodiscard]] bool allowsType( const QString& extension ) const;

  /** A picture's bytes for memory and the extension of their format. */
  struct Encoded
  {
    QByteArray bytes;  ///< Empty for a picture written to the Pictures folder.
    QString extension; ///< ".webp" or ".png".
    bool ok = false;
  };

  /** @brief picture in format at its best lossless quality, else as a PNG with one warning; empty bytes when neither could be written. Any thread. */
  [[nodiscard]] static Encoded encode( const QImage& picture, const QByteArray& format );
  /** @brief picture as a PNG into path, the name save() reserved; ok when written whole. Any thread. */
  [[nodiscard]] static Encoded writePng( const QImage& picture, const QString& path );
  /** @brief token's encode ended: hands over, in the order taken, every picture whose encode ended and none before it still running. */
  void onEncoded( const QString& token, const Encoded& encoded );

  /** A picture held in memory, never on disk. */
  struct Held
  {
    QString name;
    QByteArray bytes;
  };

  /** A picture being encoded on the pool, in m_encoding in the order taken: held in memory, or written to the Pictures folder. */
  struct Encoding
  {
    QString token;
    QString name;      ///< Without its extension: the format decides it.
    QString path;      ///< The Pictures folder's file reserved for it; empty for one held in memory.
    QSize size;
    QString what;      ///< For the log.
    QString failure;   ///< What the user reads if it cannot be written.
    Asker asker;
    bool ended = false;
    Encoded encoded;
  };

  ScreenshotBackendInterface& m_backend;
  QSettings* mp_settings = nullptr;
  mutable QMutex m_heldMutex;  ///< m_held is read by the image provider on its own thread.
  QHash<QString, Held> m_held; ///< By token, in memory only.
  QList<Encoding> m_encoding;  ///< Interface thread only; the ones held in memory counted as held by isFull().
  QByteArray m_heldFormat = QByteArrayLiteral( "webp" ); ///< The preferred one; heldFormat() decides.
  std::function<bool( const QString& file_name )> m_allowsFileType;
  bool m_allowedByAdministrator = true;
  QString m_picturesFolder;
  bool m_busy = false;
  Asker m_asker; ///< Who asked for the grab under way.
  int m_screen = 0;
  int m_pollMsecs = c_defaultPollMsecs;
  int m_settleMsecs = c_defaultSettleMsecs;
  int m_maxWaitMsecs = c_defaultMaxWaitMsecs;
  int m_waitedMsecs = 0;
  QTimer m_pollTimer;
};

#endif // MM_SCREENSHOTTAKER_H
