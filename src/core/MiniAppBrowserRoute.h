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


#ifndef MM_MINIAPPBROWSERROUTE_H
#define MM_MINIAPPBROWSERROUTE_H

#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QUuid>

#include <functional>

class QTimer;

/**
 * @class MiniAppBrowserRoute
 * @brief Opens a mini-app's page in the system browser where no web view carries it, through a one-time launch file.
 *
 * The route owns what it wrote: a session's launch file is deleted when the
 * page authenticated (done()), when the file's own lifetime
 * (`launchFileSecs`) runs out, when a new launch of the same session
 * replaces it, and when the route goes. A file left by a run that crashed is
 * removed at construction. **The opener is injected**: the process that has
 * a desktop gives QDesktopServices::openUrl(); one that has none (the
 * headless executables, the tests) gives nothing and open() says no.
 *
 * **The opener runs on the application's thread, posted**: the desktop is
 * the interface's, and the route -- Core's -- never waits for it. open()
 * answers once the file is written and handed over; a desktop that then
 * refuses it is told back to the route, which deletes that file and emits
 * openRefused(). The route outlives the application's event loop (it goes
 * with the process's start), so the answer always finds it.
 */
class MiniAppBrowserRoute : public QObject
{
  Q_OBJECT
public:
  /** @brief Opens a URL on the user's desktop, on the application's thread; true when it was handed over. */
  using Opener = std::function<bool( const QUrl& )>;

  /**
   * @param folder The user's private folder the launch files go under (the runtime folder, or the data folder where there is none).
   * @param launch_file_secs How long a file may stay before it is deleted whether the page came or not ([Plugins] miniAppLaunchFileSecs).
   * @param opener Opens the launch file's URL on the desktop; empty where there is none, and open() then says no.
   * @param parent Owner; null for a parentless object.
   */
  MiniAppBrowserRoute( const QString& folder, int launch_file_secs, Opener opener, QObject* parent = nullptr );
  ~MiniAppBrowserRoute() override;

  MiniAppBrowserRoute( const MiniAppBrowserRoute& ) = delete;
  MiniAppBrowserRoute& operator=( const MiniAppBrowserRoute& ) = delete;

  /** @brief True when something can open a URL: the route is worth offering. */
  [[nodiscard]] bool isAvailable() const noexcept { return static_cast<bool>( m_opener ); }

  /** @brief Writes the launch file for session_id's page_url and hands it to the opener (posted); false (with a debug line) when there is no opener or the file cannot be written. */
  bool open( const QUuid& session_id, const QUrl& page_url );

  /** @brief The page of session_id authenticated: its launch file, which held a token that is spent, is deleted now. */
  void done( const QUuid& session_id );

  /** @brief How many launch files are waiting to be deleted. */
  [[nodiscard]] int pendingCount() const noexcept { return static_cast<int>( m_files.size() ); }

signals:
  /** @brief The desktop did not open session_id's page: its launch file is gone. */
  void openRefused( const QUuid& session_id );

private:
  struct Entry
  {
    QString path;
    QTimer* timer{ nullptr };
  };

  void discard( const QUuid& session_id );

  /** @brief The desktop refused the file at path: discarded unless a newer launch of session_id replaced it meanwhile. */
  void onOpenRefused( const QUuid& session_id, const QString& path );

  QString m_folder;
  int m_launchFileSecs;
  Opener m_opener;
  QHash<QUuid, Entry> m_files;
};

#endif // MM_MINIAPPBROWSERROUTE_H
