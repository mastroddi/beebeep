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


#ifndef MM_BRIDGESESSIONENDPOINT_H
#define MM_BRIDGESESSIONENDPOINT_H

#include "PluginMode.h"
#include "PluginSessionInterface.h"
#include "SharedImageRefusal.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>

class PluginBridgeConnection;
class PluginBridgeServer;
class PluginHostInterface;

/**
 * @class BridgeSessionEndpoint
 * @brief One session whose plugin is an app on the plugin bridge: turns the session's calls into bridge events and holds the data until the app has it.
 *
 * The host sees a PluginSessionInterface like any other; behind it an app
 * on the local bridge, whatever started it and whatever carries it -- a
 * process BeeBEEP launched (ExternalPluginEndpoint) or a web page BeeBEEP
 * serves. What the two share lives here: the events, the attach, the hold,
 * and what happens when the app is gone. How the app is started is open(),
 * what the user reads when it never came or went is unavailableText(), and
 * what "gone" means may be widened by onAppGone().
 *
 * **Nothing is acked before the app has it**: from onStarted() until the
 * app authenticated, and again once it is gone, the endpoint asks the host
 * to hold its data (PluginHostInterface::setDataHeld()) -- kept unacked, so
 * a Durable comes again from its sender and a Bounded fails there at its
 * deadline, each class telling its own truth. **The app gone, or never
 * come** before its token dies: a persistent session is suspended (a
 * resume starts the app again, with a new token), a live one is ended with
 * `Error` -- a table waiting on nobody learns it only one failed play at a
 * time. The user reads why through notify().
 */
class BridgeSessionEndpoint : public QObject, public PluginSessionInterface
{
  Q_OBJECT
public:
  BridgeSessionEndpoint( const QUuid& session_id, const QString& plugin_id, const QString& plugin_name, const PluginMode& mode, PluginHostInterface* host,
                         PluginBridgeServer& server, QObject* parent = nullptr );
  ~BridgeSessionEndpoint() override;

  // PluginSessionInterface
  void onStarted( const QList<PluginParticipant>& participants ) override;
  void onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes ) override;
  void onParticipantPresenceChanged( const QUuid& participant, bool online ) override;
  void onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path ) override;
  void onDeliveryFailed( quint32 sequence ) override;
  void onLiveChannelReady() override;
  void onLiveChannelClosed() override;
  void onSuspended() override;
  void onEnded( PluginSessionControlPayload::Reason reason ) override;

  // What the bridge asks
  [[nodiscard]] const QUuid& sessionId() const noexcept { return m_sessionId; }
  [[nodiscard]] PluginHostInterface* host() const noexcept { return mp_host; }
  /** @brief The session's mode is persistent: it may be suspended, and is when its app goes. */
  [[nodiscard]] bool isPersistent() const noexcept { return m_mode.persistent; }
  /** @brief The facts the `auth` reply carries: sessionId, localUserId, pluginId, modeId, participants. */
  [[nodiscard]] QJsonObject sessionFacts() const;
  /** @brief True when user_id takes part in the session (the bridge's guard). */
  [[nodiscard]] bool isParticipant( const QUuid& user_id ) const;
  /** @brief The app authenticated on connection: `started`, then every participant's path and presence as they are now, then what the host held. */
  void attach( PluginBridgeConnection* connection );
  /** @brief connection is gone; nothing happens unless it is the one this endpoint is attached to (a replaced page's closes later). */
  void onConnectionClosed( PluginBridgeConnection* connection );
  /** @brief The app passed `auth`: the facts its reply carries -- sessionFacts(), and whatever a carrier adds (a mini-app's resume token). */
  [[nodiscard]] virtual QJsonObject authenticated();
  /**
   * @brief The app hands the person an image, a piece at a time: bytes are the next piece, more says another follows.
   * @return SharedImageRefusal::NotOffered unless a carrier takes images (MiniAppSession).
   */
  [[nodiscard]] virtual SharedImageRefusal takeImagePiece( const QByteArray& bytes, bool more );

protected:
  /** @brief Where the app stands. */
  enum class AppState
  {
    Idle,      /**< Not started yet. */
    Launching, /**< Started, its token waiting for the connect. */
    Attached,  /**< Authenticated: events flow. */
    Gone,      /**< Closed, never came, or could not be started: the session is being suspended or ended. */
    Over       /**< onSuspended()/onEnded() ran: nothing more is sent. */
  };

  /** @brief Starts the app, once, at the first onStarted(): expectToken() and hand the token over, or appUnavailable( true ). */
  virtual void open() = 0;
  /** @brief What the user reads when the app never came (never_came) or went, per the mode's persistence. */
  [[nodiscard]] virtual QString unavailableText( bool never_came ) const = 0;
  /** @brief The attached app's connection is gone; by default the app is gone for good. */
  virtual void onAppGone();

  /**
   * @brief Mints a one-time token, gives the bridge its digest for this session and arms its life (timeout_msecs); the state becomes Launching.
   * @return The token itself, which the caller hands to the app and then wipes (PluginBridgeToken::wipe()).
   */
  [[nodiscard]] QByteArray expectToken( int timeout_msecs );
  /** @brief An app is awaited for timeout_msecs with no token out yet (whoever starts it asks for one later); the state becomes Launching. */
  void awaitApp( int timeout_msecs );
  /** @brief The bridge awaits an app presenting the token whose digest is token_digest, for timeout_msecs; the state becomes Launching. */
  void expectDigest( const QByteArray& token_digest, int timeout_msecs );
  /**
   * @brief Lets the attached app go without the session taking it for gone: its connection closed with reason (the "replaced" close of a mini-app page), the data held again, the state Launching.
   *
   * The caller then expects the next app (expectToken()).
   */
  void detach( const QString& reason );
  /** @brief The app never came (never_came) or is gone: hold the data, tell the user, then suspend a persistent session and end a live one. */
  void appUnavailable( bool never_came );

  /** @brief Sends the attached app an event; nothing without one. */
  void sendEvent( const QString& name, const QJsonObject& data );

  [[nodiscard]] AppState appState() const noexcept { return m_state; }
  [[nodiscard]] const QString& pluginId() const noexcept { return m_pluginId; }
  [[nodiscard]] const QString& pluginName() const noexcept { return m_pluginName; }
  [[nodiscard]] const PluginMode& mode() const noexcept { return m_mode; }
  [[nodiscard]] PluginBridgeServer& server() const noexcept { return m_server; }

private:
  void connectionLost();
  void finish( const QString& event_name, const QJsonObject& data );

  const QUuid m_sessionId;
  const QString m_pluginId;
  const QString m_pluginName;
  const PluginMode m_mode;
  PluginHostInterface* mp_host;
  PluginBridgeServer& m_server;
  QList<PluginParticipant> m_participants;
  QHash<QUuid, bool> m_online;
  QPointer<PluginBridgeConnection> m_connection;
  QTimer m_tokenTimer;
  AppState m_state{ AppState::Idle };
};

#endif // MM_BRIDGESESSIONENDPOINT_H
