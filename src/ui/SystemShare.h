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


#ifndef MM_SYSTEMSHARE_H
#define MM_SYSTEMSHARE_H

#include <QObject>
#include <QString>

class QQuickItem;
class SystemShareInterface;

/**
 * @brief "Share..." on a file message (context property `systemShare`): the system's own share sheet, opened on the file, where the person picks AirDrop, Quick Share, a mail or another app.
 *
 * **Deliberately never a way of sending to a chat**: an app cannot choose
 * AirDrop or Quick Share, only open the sheet; what leaves through it lands
 * outside BeeBEEP, with no bubble, no progress and not BeeBEEP's encryption.
 * So the action stands beside "Open" on a file that is whole on this
 * device, its words never say "send", and nothing chooses it on its own.
 *
 * **available** only where a backend exists: the action is not shown
 * elsewhere (Linux has no system sheet), never a button that does nothing.
 */
class SystemShare : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )

public:
  /**
   * @param backend The platform's sheet; nullptr where there is none (available is then false).
   * @param parent Owner; null for a parentless object.
   */
  explicit SystemShare( SystemShareInterface* backend, QObject* parent = nullptr );

  [[nodiscard]] bool isAvailable() const;

  /**
   * @brief Opens the system's sheet on the file at path; failed() follows when it cannot.
   * @param path A local file that is whole on this device.
   * @param mime_type The file's type; empty: read from the file's name and content.
   * @param anchor The item the sheet points at (the message's bubble); its window is the sheet's.
   */
  Q_INVOKABLE void share( const QString& path, const QString& mime_type, QQuickItem* anchor );

signals:
  /** @brief The sheet could not open: the sentence to show, translated. */
  void failed( const QString& reason );

private:
  SystemShareInterface* mp_backend;
};

#endif // MM_SYSTEMSHARE_H
