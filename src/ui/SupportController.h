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


#ifndef MM_SUPPORTCONTROLLER_H
#define MM_SUPPORTCONTROLLER_H

#include <QObject>
#include <QString>
#include <QUrl>

class CoreClient;

/**
 * @class SupportController
 * @brief Settings > Help's "Ask for help" (context property `supportController`): makes the support file, then says where it is.
 *
 * The facts are gathered on Core's thread (CoreClient::askSupportFacts()); the files are read and the zip written on a worker
 * (SupportFile::write()), never on the interface's thread nor Core's -- a week of logs takes a while. What follows the file is
 * the screen's: the folder opened on a desktop, the system's share sheet on a phone, where no Downloads folder can be opened.
 * **Nothing is ever sent by BeeBEEP**: the person attaches the file themselves.
 */
class SupportController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool busy READ isBusy NOTIFY busyChanged )

public:
  explicit SupportController( CoreClient& core_client, QObject* parent = nullptr );

  /** @brief True from makeFile() until fileMade() or failed(). */
  [[nodiscard]] bool isBusy() const noexcept;

  /** @brief Makes the support file where received files go; refused while one is being made. */
  Q_INVOKABLE void makeFile();

signals:
  void busyChanged();

  /** @brief The file is written: its path, its folder (to open), its name (to say). */
  void fileMade( const QString& path, const QUrl& folder_url, const QString& file_name );

  /** @brief The file could not be written: the sentence to show, translated. */
  void failed( const QString& sentence );

private:
  void setBusy( bool busy );

  CoreClient& m_coreClient;
  bool m_busy{ false };
};

#endif // MM_SUPPORTCONTROLLER_H
