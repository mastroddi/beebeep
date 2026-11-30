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


#ifndef MM_PLUGINBRIDGECONNECTION_H
#define MM_PLUGINBRIDGECONNECTION_H

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QPointer>
#include <QTimer>
#include <QUuid>

class BridgeSessionEndpoint;

/**
 * @class PluginBridgeConnection
 * @brief One app's connection to the plugin bridge, whatever carries it: the auth timer, the one session it is bound to, the bounds, the flush.
 *
 * One JSON object in, one JSON object out: how a message is framed is
 * the carrier's -- a `\n`-terminated line on a local or loopback TCP
 * socket (PluginBridgeStreamConnection), a WebSocket text message for a
 * mini-app's page. **Deliberately one class per carrier under one
 * base**, never a second bridge: the auth rule, the guard and the
 * commands live once, in PluginBridgeServer, and every carrier reaches
 * them the same way.
 *
 * Unauthenticated until the bridge binds it to the session whose token it
 * presented (bindTo()), then bound for the session's life on this side --
 * **never rebound**: one token opens one connection, and one connection
 * serves one session. Owned by PluginBridgeServer; deleted on the next
 * event-loop turn once closed, so a slot running on it always finishes.
 */
class PluginBridgeConnection : public QObject
{
  Q_OBJECT
public:
  /**
   * @param max_message_bytes [Plugins] bridgeMaxLineBytes, named after the first carrier's lines: the longest message either way,
   *        its framing aside -- a stream's line without its newline, a WebSocket's text message. A longer one from the app closes
   *        the connection; a longer one to it is not sent.
   * @param max_buffered_bytes [Plugins] bridgeMaxBufferedBytes: the unread output data may fill (state and replies up to twice it).
   * @param auth_timeout_msecs [Plugins] bridgeAuthTimeoutSecs in milliseconds: unauthenticated this long, closed.
   * @param parent The owner (PluginBridgeServer); null for a parentless connection.
   */
  PluginBridgeConnection( qint64 max_message_bytes, qint64 max_buffered_bytes, int auth_timeout_msecs, QObject* parent = nullptr );

  /** @brief True once bindTo() ran: the connection serves a session. */
  [[nodiscard]] bool isBound() const noexcept { return !m_sessionId.isNull(); }
  /** @brief The session this connection serves; null before bindTo(). */
  [[nodiscard]] const QUuid& sessionId() const noexcept { return m_sessionId; }
  /** @brief The endpoint of that session; nullptr before bindTo() and once the session is gone. */
  [[nodiscard]] BridgeSessionEndpoint* endpoint() const noexcept;
  /** @brief True once close() ran, or the carrier went away. */
  [[nodiscard]] bool isClosed() const noexcept { return m_closed; }

  /** @brief Binds the connection to session_id's endpoint (the auth passed) and stops the auth timer. */
  void bindTo( const QUuid& session_id, BridgeSessionEndpoint* endpoint );

  /** @brief What tryWriteMessage() did. */
  enum class WriteResult
  {
    Written,          /**< On its way. */
    OverMessageBound, /**< Longer than bridgeMaxLineBytes: nothing written, and it never will be. */
    Busy,             /**< The app has not read enough: nothing written; drained() says when to try again. */
    Closed            /**< The connection is closing or gone. */
  };

  /** @brief Writes one JSON object as one message if the app's unread output leaves room for it; never closes the connection. */
  WriteResult tryWriteMessage( const QJsonObject& object );

  /**
   * @brief Writes one small JSON object (a reply, a state event) as one message, allowed past the data's buffer bound up to twice it; beyond that the app is too slow and its connection is closed (the console's rule).
   * @return False when nothing was written: over the message bound (the caller counts it), too slow, or closed.
   */
  bool writeMessage( const QJsonObject& object );

  /**
   * @brief Closes the connection once what was written is flushed; closed() follows the carrier's own disconnect.
   *
   * An app that never reads what is left is cut off after the same time a connection has for its auth
   * (bridgeAuthTimeoutSecs). Safe to call more than once and from any slot.
   */
  void close();

  /**
   * @brief close() with a reason the carrier can tell the app: a WebSocket's reason text, under the normal close code; a byte stream has no such thing and just closes.
   *
   * "replaced": a new launch of the session took the page's place. **Deliberately no code of our own**: an
   * application's code (4000-4999) does not fit Qt's close-code enum, and a cast into it is undefined behaviour;
   * the reason carries the meaning.
   */
  void closeWith( const QString& reason );

signals:
  /** @brief One complete message (a line without its newline, a WebSocket text message) arrived. */
  void messageReceived( const QByteArray& message );
  /** @brief The unauthenticated connection's time is up; the server closes it. */
  void authTimedOut();
  /** @brief After a Busy tryWriteMessage(), the app has read enough: half the buffer bound is free again. */
  void drained();
  /** @brief The connection is gone: the app closed it, a bound was crossed, or close() ran and the carrier went. Emitted once. */
  void closed();

protected:
  /** @brief The bound on one message from the app, for the carrier's own framing. */
  [[nodiscard]] qint64 maxMessageBytes() const noexcept { return m_maxMessageBytes; }
  /** @brief The reason closeWith() gave; empty for a plain close(). */
  [[nodiscard]] const QString& closeReason() const noexcept { return m_closeReason; }
  /** @brief A carrier hands over one complete message; may close the connection or unbind its endpoint. */
  void receive( const QByteArray& message );
  /** @brief A carrier's bytes were written: drained() when a waiting writer has room again. */
  void onCarrierBytesWritten();
  /** @brief The carrier is gone (the app closed it, or the flush ended): closed(), once. */
  void onCarrierGone();
  /** @brief The app broke a bound of the carrier's framing, or never read its last messages: cut off at once. */
  void abort();

  /** @brief Output written to the carrier and not yet taken by the app. */
  [[nodiscard]] virtual qint64 carrierBytesToWrite() const = 0;
  /** @brief Writes one message in the carrier's framing. */
  virtual void carrierWrite( const QByteArray& message ) = 0;
  /** @brief Starts a graceful close once the output is flushed; true when the carrier is gone already. */
  virtual bool carrierDisconnect() = 0;
  /** @brief Drops the carrier at once. */
  virtual void carrierAbort() = 0;

private:
  qint64 m_maxMessageBytes;
  qint64 m_maxBufferedBytes;
  QTimer m_authTimer;
  QUuid m_sessionId;
  QPointer<BridgeSessionEndpoint> m_endpoint;
  QTimer m_flushTimer;
  QString m_closeReason;
  bool m_closed{ false };
  bool m_closedEmitted{ false };
  bool m_waitingForDrain{ false };
};

#endif // MM_PLUGINBRIDGECONNECTION_H
