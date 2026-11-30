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


#ifndef MM_MANUALCONNECTCONTROLLER_H
#define MM_MANUALCONNECTCONTROLLER_H

#include "CoreTypes.h"
#include "ManualDialTarget.h"
#include "NetworkAddress.h"

#include <QObject>
#include <QString>
#include <QVariantMap>

class CoreClient;
class CoreStateUsers;

/**
 * @class ManualConnectController
 * @brief The "+" screen's "Connect to a known address": one dial asked for by hand, followed until the person can read how it went.
 *
 * The person writes an address or a host name and a port and presses
 * **Connect**; state() then says, under the field, what is happening:
 * the name being looked up, the dial on its way, no answer yet (the dial is
 * retried on its own), the name not found, the address not allowed by the
 * administrator (a list of addresses in the rc, nothing dialed) -- and connected, when a user
 * comes online at the address, whichever side dialed (our parallel
 * Announce may have made the other side dial back).
 *
 * **The answer where the question was asked**: nothing here raises a
 * notification; the screen shows state() next to the field the person just
 * filled in.
 *
 * **Strings as states, not an enum**: QML compares them as it compares
 * ConsoleController's scopes, without a registered type.
 *
 * **Core answers, never at once**: the dial is asked of Core through
 * CoreClient, and what Core says of the address (a relay reaching the peer
 * there, one of our networks) is asked again at each change of state; a
 * dial reset or replaced meanwhile drops the answer that arrives late.
 */
class ManualConnectController : public QObject
{
  Q_OBJECT
  /** @brief "idle", "lookingUp", "connecting", "noAnswer", "notFound", "notAllowed" or "connected". */
  Q_PROPERTY( QString state READ state NOTIFY stateChanged )
  /** @brief The host as the person wrote it, for the status line; empty while idle. */
  Q_PROPERTY( QString host READ host NOTIFY stateChanged )
  /** @brief The address being dialed (`ip:port`), once known; empty before. */
  Q_PROPERTY( QString address READ address NOTIFY stateChanged )
  /**
   * @brief The address dialed is inside the subnet of a network this device is on.
   *
   * Then "no answer" is no longer "check the address": the colleague read it
   * from a running BeeBEEP, so what keeps the two apart is almost always that
   * device's firewall or a Wi-Fi that keeps its devices apart -- what the
   * screen says, with the ways out.
   */
  Q_PROPERTY( bool targetOnOwnNetwork READ isTargetOnOwnNetwork NOTIFY stateChanged )
  /**
   * @brief The relay we talk to the peer at the dialed address through, right now: its name; empty when there is none (Core::relayedUserAt()).
   *
   * Then "no answer" is certain: the peer runs and a third one reaches
   * both, so only the direct way is closed -- the network keeps the two
   * devices apart, and no check on either side would change that.
   */
  Q_PROPERTY( QString relayName READ relayName NOTIFY stateChanged )
  /** @brief The peer at the dialed address that relayName() reaches: its name, or the address when no name is known yet; empty with relayName(). */
  Q_PROPERTY( QString relayedName READ relayedName NOTIFY stateChanged )

public:
  /**
   * @brief Follows Core's manual dials, through client.
   * @param client Must outlive this controller.
   * @param parent Optional QObject parent.
   */
  explicit ManualConnectController( CoreClient& client, QObject* parent = nullptr );

  [[nodiscard]] QString state() const;
  [[nodiscard]] const QString& host() const noexcept;
  [[nodiscard]] QString address() const;
  [[nodiscard]] bool isTargetOnOwnNetwork() const;
  [[nodiscard]] QString relayName() const;
  [[nodiscard]] QString relayedName() const;

  /**
   * @brief True when host is spelled as an address or a host name and port is 1 to 65535: what enables the Connect button.
   *
   * A port written after the host (`name:6476`) counts in place of port.
   */
  [[nodiscard]] Q_INVOKABLE bool isValid( const QString& host, int port ) const;

  /**
   * @brief The host and the port of text when it carries both (`192.168.1.37:6475`, `[fd7a::1]:6475`), for the screen to put each in its own field.
   *
   * **So the two fields never disagree**: an address copied from "Your
   * address" holds its port, and left whole in the host field it would win
   * over a Port field still showing another number. **Only when a port is
   * written**: a bare IPv6 address keeps its colons, which are not a port
   * (HostEndpoint::fromString()'s rule).
   * @param text The host field's text, as typed or pasted.
   * @return `host` (an IPv6 address without its brackets) and `port`; empty when text has no port or does not parse.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap splitPort( const QString& text ) const;

  /**
   * @brief Dials host, an address or a host name -- see Core::connectToHost().
   *
   * The host is checked for its spelling only (HostEndpoint::fromString());
   * a name is looked up on the network thread. A port written after the host
   * wins over port. Already connected to that address: connected at once.
   * **Deliberately a code, not a text**: the screen owns its strings, and the
   * codes match the console's own (`networkNotStarted`).
   * @param host An address or a host name, as typed.
   * @param port A TCP port in [1, 65535].
   * Core's own refusal comes after, as dialRefused(): the state is then
   * left as it was. Accepted, the state follows the dial.
   * @return An empty string if the dial was asked for; "invalidAddress" if host/port didn't parse: nothing attempted, the state left as it was.
   */
  [[nodiscard]] Q_INVOKABLE QString connectTo( const QString& host, int port );

  /** @brief Back to "idle", forgetting the dial followed so far: the screen opened again. */
  Q_INVOKABLE void reset();

signals:
  void stateChanged();
  /** @brief Core refused the dial connectTo() asked for: "networkNotStarted" while the network services are not up yet. */
  void dialRefused( const QString& refusal );

private:
  enum class State
  {
    Idle,
    LookingUp,
    Connecting,
    NoAnswer,
    NotFound,
    NotAllowed,
    Connected
  };

  void onManualHostLookedUp( const QString& host_name, const NetworkAddress& network_address );
  void onHostNotFound( const QString& host_name );
  void onManualDialUnanswered( const NetworkAddress& network_address );
  void onManualDialRefused( const NetworkAddress& network_address );
  void onUserConnected();
  /** @brief Asks Core what it knows of m_target's host again; the answer re-announces the state when it differs. */
  void refreshDialTarget();
  /** @brief The users as Core published them last. */
  [[nodiscard]] const CoreStateUsers& users() const;

  /** @brief "connected" when a user online now is at m_target's host, else "connecting". */
  void followTarget( const NetworkAddress& network_address );
  [[nodiscard]] bool isTargetOnline() const;
  /** @brief The peer at m_target's host reached through a relay right now, or ID_INVALID. */
  [[nodiscard]] VNumber relayedTarget() const;
  void setState( State state );

  CoreClient& m_client;
  State m_state{ State::Idle };
  QString m_host;          /**< As written, without a port. */
  NetworkAddress m_target; /**< The address dialed; invalid while a name is looked up. */
  ManualDialTarget m_dialTarget; /**< Core's last answer on m_target's host. */
  quint64 m_dial{ 0 };     /**< Counts the dials and resets: an answer for an older one is dropped. */
};

#endif // MM_MANUALCONNECTCONTROLLER_H
