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



#ifndef MM_MINIAPPSERVER_H
#define MM_MINIAPPSERVER_H

#include "MiniAppAppearance.h"
#include "MiniAppBundle.h"

#include <QAbstractHttpServer>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QUrl>
#include <QUuid>

#include <functional>

class MiniAppBrowserRoute;
class NetworkStats;
class PluginBridgeServer;
class QTcpServer;
class QWebSocket;

/**
 * @class MiniAppServer
 * @brief The loopback web server a mini-app's page is served from: its bundle's files under a per-session capability path, and the WebSocket it speaks the plugin bridge on.
 *
 * **Only the HTTP side**: the upgraded WebSocket goes to
 * PluginBridgeServer::acceptWebSocket(), where the banner, `auth`, the
 * guard and every command are the external bridge's, byte for byte -- one
 * command set, two carriers.
 *
 * **One port, so one origin, per bundle**: a browser keys `localStorage`
 * and `sessionStorage` by scheme, host and port, so a port per bundle keeps
 * one bundle's storage from another's, and a port remembered per bundle
 * (setPortMemory()) keeps it across runs -- the card table's preferences
 * would otherwise start over at every session. A bundle's port is bound
 * (127.0.0.1 only) with its first open session and closed with its last;
 * the remembered port first, `[Plugins] miniAppPort` for a bundle never
 * served, an ephemeral one when that is taken (then remembered instead).
 *
 * **Every request is a lookup, never a path join**: `/s/<32 hex>/<file>`,
 * the capability minted per session and dead with it, the file from the
 * session's MiniAppBundle in memory, `beebeep.js` BeeBEEP's own. Anything
 * else is a 404 with no body -- the server says nothing about what exists --
 * but `/favicon.ico`, which a browser asks the origin's root for by itself:
 * the bundle's icon as checked at registration (MiniAppBundle::iconPng()),
 * a PNG under that name, or a 404 when it has none. **Deliberately no
 * `<link rel="icon">` asked of the pages and no change to the CSP**: the
 * browsers ask for that name unprompted, and `default-src 'self'` covers it.
 * The `Host` header must be this port's own (a DNS-rebound name gets 421),
 * GET only (405); a request target over 4096 bytes (414) and any body (413)
 * are Qt's parser's to refuse, before the server sees a byte. Every response carries the Content-Security-Policy of
 * contentSecurityPolicy(), which makes "a bundle makes no request off its
 * page" the browser's rule rather than a promise.
 */
class MiniAppServer : public QAbstractHttpServer
{
  Q_OBJECT
public:
  using PortRecall = std::function<quint16( const QString& bundle_id )>;
  using PortRemember = std::function<void( const QString& bundle_id, quint16 port )>;

  /**
   * @param stats Counts the pages served and the requests refused; borrowed, must outlive this object.
   * @param bridge Where upgraded WebSockets go; also the source of the [Plugins] parameters.
   * @param parent Owner; null for a parentless object.
   */
  MiniAppServer( NetworkStats& stats, PluginBridgeServer& bridge, QObject* parent = nullptr );
  /** @brief Cuts every page still connected through it, while it can still free their sockets -- see PluginBridgeWebSocketConnection::cutOff(). */
  ~MiniAppServer() override;

  /** @brief How a bundle's port is recalled and remembered (the user's settings); without it every bundle starts from miniAppPort. */
  void setPortMemory( PortRecall recall, PortRemember remember );

  /**
   * @brief Serves bundle for session_id under a new capability path, binding the bundle's port if it is its first session.
   * @return The page's URL, `http://127.0.0.1:<port>/s/<capability>/<entry>`, without any token; empty when no port could be bound.
   */
  [[nodiscard]] QUrl openSession( const QUuid& session_id, const QString& bundle_id, const MiniAppBundle& bundle );
  /** @brief session_id is no longer served: its path is a 404 from now on, and the bundle's port closes with its last session. */
  void closeSession( const QUuid& session_id );
  /** @brief The page URL openSession() gave for session_id; empty when it is not served. */
  [[nodiscard]] QUrl pageUrl( const QUuid& session_id ) const;
  /** @brief How BeeBEEP looks and speaks, told to every page at connect: the process sets the language at start and the interface the colour scheme as it changes. */
  [[nodiscard]] MiniAppAppearance& appearance() noexcept { return m_appearance; }

  /** @brief The system-browser route (null where none is built, as in a test): given by the process, which owns it and outlives the sessions. */
  void setBrowserRoute( MiniAppBrowserRoute* route ) noexcept { mp_browserRoute = route; }
  [[nodiscard]] MiniAppBrowserRoute* browserRoute() const noexcept { return mp_browserRoute; }

  /** @brief The port bundle_id is bound on now; 0 when it has no open session. */
  [[nodiscard]] quint16 portOf( const QString& bundle_id ) const;

  /** @brief The Content-Security-Policy every response of a bundle on port carries. */
  [[nodiscard]] static QByteArray contentSecurityPolicy( quint16 port );
  /** @brief The WebSocket path of a session's page, relative to its capability path. */
  static const QString c_bridgePath;

protected:
  bool handleRequest( const QHttpServerRequest& request, QHttpServerResponder& responder ) override;
  void missingHandler( const QHttpServerRequest& request, QHttpServerResponder& responder ) override;

private:
  struct Served
  {
    QString bundleId;
    QString capability;
    MiniAppBundle bundle;
    QUrl pageUrl;
  };

  [[nodiscard]] QTcpServer* bindBundlePort( const QString& bundle_id );
  [[nodiscard]] QString mintCapability() const;
  [[nodiscard]] QHttpServerWebSocketUpgradeResponse verifyUpgrade( const QHttpServerRequest& request );
  /** @brief The session a request on its port names, when the Host header is that port's own; nullptr otherwise (*host_ok says which). */
  [[nodiscard]] const Served* sessionOf( const QHttpServerRequest& request, QString* rest, bool* host_ok ) const;
  /** @brief A session served on port, its bundle's: nullptr when none. */
  [[nodiscard]] const Served* sessionOnPort( quint16 port ) const;
  void refuse( QHttpServerResponder& responder, int status );
  void onNewWebSocket();

  NetworkStats& m_stats;
  PluginBridgeServer& m_bridge;
  MiniAppAppearance m_appearance;
  MiniAppBrowserRoute* mp_browserRoute{ nullptr };
  PortRecall m_portRecall;
  PortRemember m_portRemember;
  QByteArray m_sdkScript;
  QHash<QUuid, Served> m_sessions;
  QHash<QString, QUuid> m_sessionByCapability;
  QList<QPointer<QWebSocket>> m_upgraded; /**< Every socket handed to the bridge, gone or not: the destructor cuts those still connected. */
  QHash<QString, QTcpServer*> m_ports; /**< Per bundle ever served this run: listening while it has a session, closed (kept) after. */
};

#endif // MM_MINIAPPSERVER_H
