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


#ifndef MM_MINIAPPVIEWCONTROLLER_H
#define MM_MINIAPPVIEWCONTROLLER_H

#include "MiniAppViewBackend.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>

class CoreClient;

/**
 * @class MiniAppViewController
 * @brief What the mini-app session screen asks before it creates anything: does the page go in a web view inside BeeBEEP, or to the system browser, and why.
 *
 * `webViewInUse` is true when a view can be made (MiniAppViewBackend) and
 * `[Plugins] miniAppOpenInBrowser` is not set; otherwise `browserReason`
 * names why the browser route is taken -- `setting` (the administrator or
 * the user chose it), `noBackend` (nothing to show a page in; on Linux the
 * add-on is not installed) or `noWebView2` (Windows without the WebView2
 * runtime) -- so the screen can say so once and say what changes it. The
 * rc value is read at every ask, not cached.
 *
 * **The phones' view hosts, by session** (MiniAppViewHost.qml): on a phone a
 * live mini-app session's web view is kept by a host in the window, never by
 * its screen, so the page outlives a Back. Shell.qml registers the host it
 * makes for a session; the session's screen, made later inside the screen
 * stack where Shell's own objects are out of reach, asks for it here.
 */
class MiniAppViewController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool webViewInUse READ webViewInUse CONSTANT )
  Q_PROPERTY( QString browserReason READ browserReason CONSTANT )
public:
  /**
   * @param client Core's published state; must outlive this controller.
   * @param availability MiniAppViewBackend::availability(), asked once at start; the view was initialised only when it was Available.
   * @param parent Owner; null for a parentless object.
   */
  MiniAppViewController( const CoreClient& client, MiniAppViewBackend::Availability availability, QObject* parent = nullptr );

  [[nodiscard]] bool webViewInUse() const;
  /** @brief Empty while the web view is in use; `setting`, `noBackend` or `noWebView2` otherwise. */
  [[nodiscard]] QString browserReason() const;

  /** @brief Shell.qml's host of session_id's web view (a phone); replaces one registered before. Gone with the host itself. */
  Q_INVOKABLE void registerHost( const QString& session_id, QObject* host );
  /** @brief Forgets session_id's host, if it is still the one registered. */
  Q_INVOKABLE void unregisterHost( const QString& session_id, QObject* host );
  /** @brief session_id's host; null when there is none (a desktop, a browser route, a session no longer running here). */
  Q_INVOKABLE [[nodiscard]] QObject* host( const QString& session_id ) const;

private:
  const CoreClient& m_client;
  MiniAppViewBackend::Availability m_availability;
  QHash<QString, QPointer<QObject>> m_hosts;
};

#endif // MM_MINIAPPVIEWCONTROLLER_H
