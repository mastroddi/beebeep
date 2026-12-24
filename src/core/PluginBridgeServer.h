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


#ifndef MM_PLUGINBRIDGESERVER_H
#define MM_PLUGINBRIDGESERVER_H

#include "CommandManager.h"
#include "PluginBridgeToken.h"
#include "PluginConfig.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QUuid>

#include <functional>
#include <memory>

class BridgeSessionEndpoint;
#if defined( Q_OS_WIN )
class FirstPipeInstance;
#endif
class NetworkStats;
class PluginBridgeConnection;
class QIODevice;
class QLocalServer;
class QTcpServer;
class QWebSocket;

/**
 * @class PluginBridgeServer
 * @brief The plugin bridge: the local endpoint an external plugin's app connects to for its one session.
 *
 * **Not ConsoleServer**: the bridge takes the console's framing (one
 * JSON object per message, a reply per request in order, events at any
 * time) and its command registry, **none of its commands**. A connection
 * may do nothing but `auth`, once, with the session id and the one-time
 * token its launch received; the bridge keeps only the token's digest,
 * consumes it at the first success, and closes the connection on
 * anything else. Bound, it may name only its own session and that
 * session's participants: the registry's guard refuses anything else
 * before a handler runs. Every command mirrors one call of
 * PluginHostInterface; every event, one of PluginSessionInterface
 * (BridgeSessionEndpoint sends those).
 *
 * **Where it listens**: a QLocalServer only this OS user may connect to,
 * named per instance from the data folder (localServerNameFor()), in the
 * user's private runtime directory where there is one. **Deliberately on
 * Windows a new random name each run, taken as the pipe's first
 * instance**: pipe names are one namespace for every account, and a pipe
 * lives under its first instance's descriptor, so QLocalServer would join
 * one another account made first and open to all, and an app's
 * connection, its token with it, could land there. A name that exists is
 * refused: nothing listens and nothing is launched; and, when
 * `[Plugins] bridgeTcpPort` is set, 127.0.0.1 at that port (an ephemeral
 * one when taken) for a sandboxed app, which %ENDPOINT% then names.
 * **Listening starts at the first launch**, so an instance with no
 * external plugin opens no socket at all. Lives on Core's thread with the
 * sessions it serves. Owned by CoreBootstrap beside the loader.
 */
class PluginBridgeServer : public QObject
{
  Q_OBJECT
public:
  /** @brief Where the current [Plugins] numbers come from (the host's config, read at each use). */
  using ConfigSource = std::function<PluginConfig()>;

  /** @brief The protocol version the banner and the `auth` reply name: fields and commands only grow. */
  static constexpr int c_protocolVersion = 2;

  PluginBridgeServer( NetworkStats& stats, ConfigSource config_source, QObject* parent = nullptr );
  ~PluginBridgeServer() override;

  /** @brief The local server name for an instance whose data folder is data_folder: `beebeep-plugins-<md5 of its canonical path>`, a full path in the private runtime directory on Unix when it fits; on Windows `beebeep-plugins-<128 random bits>`, new at each call. */
  [[nodiscard]] static QString localServerNameFor( const QString& data_folder );

  /** @brief Sets the local server's name; before the first ensureListening(). */
  void setLocalServerName( const QString& name );

  /** @brief Where tokens come from: the system CSPRNG by default, a script in the tests. */
  void setTokenSource( PluginBridgeToken::ByteSource source );
  [[nodiscard]] const PluginBridgeToken::ByteSource& tokenSource() const noexcept { return m_tokenSource; }

  /** @brief The [Plugins] numbers now. */
  [[nodiscard]] PluginConfig config() const;

  /** @brief Listens if not listening yet (the local server, and loopback TCP when configured); false when the local server cannot. */
  bool ensureListening();
  [[nodiscard]] bool isListening() const;

  /** @brief What %ENDPOINT% and BEEBEEP_PLUGIN_ENDPOINT carry: `tcp:127.0.0.1:<port>` when TCP listens, else the local server's full name. */
  [[nodiscard]] QString endpoint() const;

#if defined( BEEBEEP_USE_MINI_APPS )
  /**
   * @brief A mini-app page's WebSocket, upgraded by MiniAppServer on its bundle's port: from here on a bridge connection like any other -- the banner, `auth`, the guard, every command.
   * @param socket Owned by the bridge from now on.
   */
  void acceptWebSocket( QWebSocket* socket );
#endif

  /** @brief A launch of session_id waits for its app: the token's digest and the endpoint it will attach to. Replaces an earlier one of the same session. */
  void expectLaunch( const QUuid& session_id, const QByteArray& token_digest, BridgeSessionEndpoint* endpoint );

  /** @brief session_id's launch is no longer awaited (its token is dead) -- only if it is still endpoint's own. */
  void withdrawLaunch( const QUuid& session_id, const BridgeSessionEndpoint* endpoint );

  /** @brief Counts a launch, started or not (pluginBridgeLaunches / pluginBridgeLaunchesFailed). */
  void countLaunch( bool started );

  /** @brief Counts a mini-app page back with its resume token (miniAppResumes). */
  void countMiniAppResume();

  /** @brief Counts an event dropped over the line bound (pluginBridgeOversize). */
  void countOversize();

  /** @brief The largest `bytes` an app may send or receive in one datum: what fits in a line after base64. */
  [[nodiscard]] qint64 maxDataBytes() const;

private:
  struct Expectation
  {
    QByteArray tokenDigest;
    QPointer<BridgeSessionEndpoint> endpoint;
  };

  void accept( QIODevice* socket );
  void adopt( PluginBridgeConnection* connection );
  void onMessage( PluginBridgeConnection* connection, const QByteArray& message );
  void authenticate( PluginBridgeConnection* connection, const QJsonObject& request );
  void refuse( PluginBridgeConnection* connection, const QString& why );
  void registerCommands();
  [[nodiscard]] QJsonObject guard( const QString& name, const QJsonObject& request, PluginBridgeConnection* connection );
  [[nodiscard]] QJsonObject handleSend( const QJsonObject& request, PluginBridgeConnection* connection, bool to_one ) const;
  [[nodiscard]] QJsonObject handleShareImage( const QJsonObject& request, PluginBridgeConnection* connection ) const;
  [[nodiscard]] int pendingConnections() const;

  NetworkStats& m_stats;
  ConfigSource m_configSource;
  PluginBridgeToken::ByteSource m_tokenSource;
  QString m_localServerName;
  QLocalServer* mp_localServer{ nullptr };
#if defined( Q_OS_WIN )
  std::unique_ptr<FirstPipeInstance> mp_firstInstance;   /**< Windows: the pipe's first instance, held from before listen() until it succeeds. */
#endif
  QTcpServer* mp_tcpServer{ nullptr };
  QHash<QUuid, Expectation> m_expected;
  QList<PluginBridgeConnection*> m_connections;
  CommandManager<PluginBridgeConnection> m_commands;
};

#endif // MM_PLUGINBRIDGESERVER_H
