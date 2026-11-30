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


#ifndef MM_MEDIAPICKER_H
#define MM_MEDIAPICKER_H

#include "MediaPickerBackendInterface.h"

#include <QObject>
#include <QString>
#include <QVariantList>

/**
 * @brief "Photos and videos" in the composer's "+" (context property `mediaPicker`): the system's own gallery picker, several items at once, each one a file for the composer's strip.
 *
 * **Why the system's picker and not Qt's FileDialog**: WhatsApp and
 * Telegram open the system's picker on iOS (PHPickerViewController): photos
 * and videos together, several at once, and no permission asked -- the app
 * receives only what was picked. Qt's own photo path is the old one-photo
 * picker over a deprecated library and asks for the whole library.
 *
 * **The files**: the backend copies each item into folder() -- a photo
 * scaled and re-encoded as a JPEG, so a receiver on any system opens it, a
 * video as it is -- named as the receiver will see it, never over another
 * (freePathFor()). sweep() at the start empties the folder of any day-old
 * file, as the screenshots' folder; discard() removes one the person took
 * out of the strip; one that was sent stays, since the transfer may stream
 * from it. **available** only where a backend exists (iOS and Android): the
 * entry is not shown elsewhere.
 *
 * **An avatar** comes through the same picker (pickPhoto()): one photo,
 * no video offered, as WhatsApp and Telegram pick a profile or group
 * picture from the gallery; its copy is the caller's to discard() once
 * read.
 */
class MediaPicker : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool busy READ isBusy NOTIFY busyChanged )

public:
  /** @brief How old a file left in the folder is when sweep() removes it at the start. */
  static constexpr qint64 c_staleAfterMsecs = 24LL * 60 * 60 * 1000;
  /** @brief The most items one pick takes: WhatsApp's own limit. */
  static constexpr int c_maxItems = 30;

  /**
   * @param backend The platform's picker; nullptr where there is none (available is then false).
   * @param folder Where the copies go (defaultFolder()).
   * @param parent Owner; null for a parentless object.
   */
  MediaPicker( MediaPickerBackendInterface* backend, const QString& folder, QObject* parent = nullptr );

  /** @brief A temporary folder of its own, beside the screenshots'. */
  [[nodiscard]] static QString defaultFolder();
  /** @brief folder/file_name, or "name (2).ext", "name (3).ext"... when that one is taken: a copy never replaces another. */
  [[nodiscard]] static QString freePathFor( const QString& folder, const QString& file_name );

  [[nodiscard]] bool isAvailable() const;
  [[nodiscard]] bool isBusy() const noexcept { return m_busy; }
  [[nodiscard]] const QString& folder() const noexcept { return m_folder; }

  /** @brief Opens the system's picker; picked() follows with what was chosen (nothing when the person cancels), failed() with what was not, then busy goes false. Ignored while busy. */
  Q_INVOKABLE void pick();
  /** @brief The same for one photo alone, no video offered: an avatar's; picked() brings one item at most. */
  Q_INVOKABLE void pickPhoto();
  /** @brief Removes a copy the person took out of the strip, or its thumbnail -- a file of this folder only. */
  Q_INVOKABLE void discard( const QString& path );
  /** @brief Removes the folder's files older than older_than_msecs: what a session before this one left. */
  void sweep( qint64 older_than_msecs = c_staleAfterMsecs );

signals:
  void busyChanged();
  /** @brief What was picked, in order: {path, thumbnail, video} each, thumbnail empty for a photo. */
  void picked( const QVariantList& items );
  /** @brief Some or all of the items could not be copied: the sentence to show, translated. */
  void failed( const QString& reason );

private:
  void start( MediaPickerBackendInterface::Kind kind, int max_items );
  void setBusy( bool busy );

  MediaPickerBackendInterface* mp_backend;
  QString m_folder;
  bool m_busy = false;
};

#endif // MM_MEDIAPICKER_H
