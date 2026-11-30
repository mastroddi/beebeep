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



#ifndef MM_MINIAPPSESSION_H
#define MM_MINIAPPSESSION_H

#include "BridgeSessionEndpoint.h"
#include "MiniAppBundle.h"

#include <QLatin1StringView>
#include <QUrl>

#include <functional>

class MiniAppServer;

/**
 * @class MiniAppSession
 * @brief One session of a mini-app: its bundle served to a web page that speaks the plugin bridge over a WebSocket.
 *
 * The bridge side is BridgeSessionEndpoint's, exactly the external app's;
 * this class adds the page. At the first onStarted() it reads the bundle
 * into memory, has MiniAppServer serve it under a new capability path and
 * awaits a page presenting a one-time launch token (`[Plugins]
 * bridgeTokenSecs`); relaunch() gives the page's URL with the session id and
 * a fresh token in its fragment (`#session=...&token=...`), which the browser
 * never sends to the server.
 *
 * **A page may come back** (a reload, a view recreated), which an external
 * app may not: the `auth` reply carries a single-use **resume token** and
 * `reconnectSecs`; when the page goes, the bridge awaits that token alone
 * for `[Plugins] miniAppReconnectSecs`, with the data held meanwhile, and
 * only then is the page gone for good (BridgeSessionEndpoint: persistent
 * suspended, live ended `Error`). The resume token is valid only while no
 * page is attached -- a second holder of a token is a copy of it and never
 * wins -- and every `auth` rotates it. **A new launch replaces the page**:
 * relaunch() while a page is attached closes that page with the
 * WebSocket's normal close code and the reason "replaced" before awaiting
 * the new one.
 */
class MiniAppSession : public BridgeSessionEndpoint
{
  Q_OBJECT
  Q_PROPERTY( bool ready READ isReady NOTIFY readyChanged )
  Q_PROPERTY( int browserRefusals READ browserRefusals NOTIFY browserOpenRefused )
public:
  /** @brief Reads the bundle when the session opens; an invalid bundle, with *error set, if it cannot. */
  using BundleSource = std::function<MiniAppBundle( QString* error )>;

  /** @brief The WebSocket close reason of a page a new launch replaced, under the normal close code (1000). */
  static constexpr QLatin1StringView c_closeReplacedReason{ "replaced" };

  MiniAppSession( const QUuid& session_id, const QString& plugin_id, const QString& plugin_name, const PluginMode& mode, PluginHostInterface* host,
                  PluginBridgeServer& server, MiniAppServer& mini_app_server, BundleSource bundle_source, QObject* parent = nullptr );
  ~MiniAppSession() override;

  /**
   * @brief A new launch: a fresh one-time token awaited for bridgeTokenSecs, a page already attached closed as "replaced".
   * @return The page's URL with the token in its fragment; empty when the session is not served (not open yet, or over).
   */
  [[nodiscard]] QUrl relaunch();

  /**
   * @brief True while the page is served, so relaunch() can give a URL.
   *
   * **Why it is a property**: the session's screen opens when the session starts, a moment before the host calls
   * onStarted() and the bundle is read and served; the screen asks for its page when this turns true, not when it is built.
   */
  [[nodiscard]] bool isReady() const noexcept { return m_served; }

  /** @brief The screen's way to a page for its web view: a new launch (relaunch()), as a call QML can make. */
  Q_INVOKABLE [[nodiscard]] QUrl newLaunchUrl();

  /**
   * @brief Opens the page in the system browser through the one-time launch file (MiniAppBrowserRoute); false when no route is built here or it cannot.
   *
   * A new launch like newLaunchUrl(): a page already attached is replaced.
   * True once the file is handed to the desktop, which answers later: a
   * refusal then comes as browserOpenRefused().
   */
  Q_INVOKABLE bool openInBrowser();

  /**
   * @brief How many times the desktop refused a page openInBrowser() handed it, this session object's life long.
   *
   * **Deliberately a count, as a property**: the refusal comes after the call has answered, so the screen, which sees
   * the session only through the published state, learns it from this value growing; a property is published by
   * itself, a signal would need a way of its own across the threads.
   */
  [[nodiscard]] int browserRefusals() const noexcept { return m_browserRefusals; }

  // PluginSessionInterface
  void onSuspended() override;
  void onEnded( PluginSessionControlPayload::Reason reason ) override;
  [[nodiscard]] QObject* stateObject() override;

  // BridgeSessionEndpoint
  [[nodiscard]] QJsonObject authenticated() override;

signals:
  void readyChanged();

  /** @brief The desktop did not open the page openInBrowser() handed it (it answers later than the call). */
  void browserOpenRefused();

protected:
  void open() override;
  [[nodiscard]] QString unavailableText( bool never_came ) const override;
  void onAppGone() override;

private:
  /** @brief MiniAppBrowserRoute::openRefused(): this session's, told as browserOpenRefused(). */
  void onBrowserOpenRefused( const QUuid& session_id );

  MiniAppServer& m_miniAppServer;
  BundleSource m_bundleSource;
  QByteArray m_resumeDigest;
  bool m_served{ false };
  bool m_everAttached{ false };
  int m_browserRefusals{ 0 };
  bool m_awaitingResume{ false };
};

#endif // MM_MINIAPPSESSION_H
