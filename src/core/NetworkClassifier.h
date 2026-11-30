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

#ifndef MM_NETWORKCLASSIFIER_H
#define MM_NETWORKCLASSIFIER_H

class ClockGuard;

#include "CircleNetworkRule.h"
#include "JoinedNetwork.h"
#include "LocalNetworkProbeInterface.h"
#include "NetworkClassification.h"
#include "NetworkClassifierConfig.h"

#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QString>
#include <QUuid>

/**
 * @class NetworkClassifier
 * @brief Knows which networks this machine is on, whether each is private or public, and which one a peer address belongs to.
 *
 * Owned by Core, fed by an externally owned LocalNetworkProbeInterface
 * (CoreServices sets the real LocalNetworkProbe; a bare-Core unit test
 * sets none, and then nothing is ever joined).
 *
 * **Deliberately inert until loadSaved()**: a refresh before the stored
 * classifications arrive from the database would mint a second row for
 * a network already classified. loadSaved() itself runs the first refresh.
 *
 * **The category is BeeBEEP's, the system's only spares a question**:
 * where the system classifies its networks
 * (Windows), a domain network and one it calls Private count as Private
 * with no question (decidedBySystem, followed while nobody decides); the
 * system's Public is no answer, since Windows makes every new network
 * that is not a domain's Public, and it is asked like any other. What the
 * person sets wins over the system's category, in both directions, and
 * changes nothing in the system.
 *
 * **Only a decided network is remembered**: a row is
 * written to the database once the person answered or the system decided.
 * A network nobody answered lives in memory only, forgotten when it is left
 * or when the application closes, so the question comes again at the next
 * start while it is still joined; the unanswered rows earlier builds saved
 * are deleted at loadSaved().
 *
 * **A network with no router counts as Public by rule** (decidedByRule): one
 * whose addresses are all link-local (169.254.0.0/16, fe80::/10) is a direct
 * cable, a LAN whose DHCP is down or a system's own interface, which nothing
 * here can tell apart, and Private would make strangers Contacts in the
 * second case. It is never asked, never written and never set by the person;
 * a Contact met there stays one by its proven key.
 *
 * **Deliberately persistence-agnostic**: every change to a remembered row is
 * handed out through classificationPersistRequested(), the same shape as
 * Core's blockedUserPersistRequested(), every row to forget through
 * classificationRemovalRequested(), and ServiceHost writes both on the
 * database thread.
 */
class NetworkClassifier : public QObject
{
  Q_OBJECT
public:
  explicit NetworkClassifier( QObject* parent = nullptr );

  /** @brief Returns whether network has addresses and every one is link-local (169.254.0.0/16, fe80::/10): no router gave it a routable one, so it is Public by rule. */
  [[nodiscard]] static bool isLinkLocalOnly( const JoinedNetwork& network );

  /** @brief Sets the probe refresh() asks, handing it config()'s numbers; not owned, must outlive this object (or be reset to nullptr first). */
  void setProbe( LocalNetworkProbeInterface* probe );

  /** @brief The tunable numbers -- see NetworkClassifierConfig. */
  [[nodiscard]] inline const NetworkClassifierConfig& config() const noexcept;

  /** @brief Sets them and hands them to the probe; the next refresh() uses them. */
  void setConfig( const NetworkClassifierConfig& config );

  /**
   * @brief Installs the clock the firstSeen/lastSeen stamps are read from -- ClockGuard, never the system clock.
   *
   * Owned by Core, which outlives this object. Left null (the default,
   * and what a standalone test gets) the system clock is used.
   */
  void setClockGuard( const ClockGuard* clock_guard ) noexcept;

  /**
   * @brief Installs the classifications read from the database and runs the first refresh().
   *
   * Rows with an empty networkId or a null rowId are ignored; with two rows
   * for one networkId the last one wins. An Unclassified row, which only
   * earlier builds saved, is dropped and handed to
   * classificationRemovalRequested().
   */
  void loadSaved( const QList<NetworkClassification>& saved_classifications );

  /**
   * @brief Asks the probe which networks this machine is on and brings the classifications up to date.
   *
   * A network joined for the first time gets a row (Public by rule with
   * only link-local addresses, else the system's category where it
   * decides, else Unclassified); a network joined again gets its lastSeen
   * and name updated; a system-decided category that changed is followed,
   * and the rule is applied again to a row nobody decided. A row nobody
   * decided is dropped once its network is left. Every changed decided row
   * is handed to classificationPersistRequested(), a decided row that
   * became undecided to classificationRemovalRequested(). No-op before
   * loadSaved() or with no probe. Signals fire only after every row is
   * updated.
   */
  void refresh();

  /** @brief Returns the networks the last refresh() found this machine on. */
  [[nodiscard]] inline const QList<JoinedNetwork>& joinedNetworks() const noexcept;

  /**
   * @brief Returns the networkId of the joined network peer_address is on; empty if it is on none of them, or on one not identified yet.
   *
   * An IPv4-mapped IPv6 address is matched as IPv4. A link-local IPv6
   * address carrying a scope id only matches the interface that scope names.
   */
  [[nodiscard]] QString networkIdForAddress( const QHostAddress& peer_address ) const;

  /** @brief Returns the stored classification for network_id; a default-constructed one (null rowId) if the network was never joined. */
  [[nodiscard]] NetworkClassification classification( const QString& network_id ) const;

  /** @brief Returns every stored classification, in no particular order. */
  [[nodiscard]] QList<NetworkClassification> classifications() const;

  /** @brief Returns whether network_id is a known network classified Private; an empty or unknown id, Unclassified and Public all count as not private. */
  [[nodiscard]] bool isPrivate( const QString& network_id ) const;

  /** @brief The circles rule as the joined networks, their classes and config()'s vpnCirclesPrivate stand now: a value for the network thread. */
  [[nodiscard]] CircleNetworkRule circleNetworkRule() const;

  /**
   * @brief Classifies network_id as Private or Public on the user's behalf.
   *
   * **Wins over the system's category** for good: decidedBySystem goes,
   * so a later change of the system's is no longer followed.
   * @return False for an unknown network, a network Public by rule (decidedByRule) or a category other than Private/Public; true otherwise, including when nothing changed.
   */
  bool setCategory( const QString& network_id, NetworkCategory category );

signals:
  /** @brief Emitted when refresh() finds a different set of joined networks (ids, names or addresses) than before. */
  void joinedNetworksChanged();

  /** @brief Emitted when a network nobody classified yet is joined (first time or again) -- the moment to ask the user. */
  void unclassifiedNetworkJoined( const QString& network_id );

  /** @brief Emitted when network_id's category changes, by setCategory() or by the system; previous_category lets a listener undo that network's promotions. */
  void categoryChanged( const QString& network_id, NetworkCategory previous_category, NetworkCategory category );

  /** @brief Emitted whenever a decided classification is created or changed and must be written to the database. */
  void classificationPersistRequested( const NetworkClassification& classification );

  /** @brief Emitted when a row is no longer decided (an earlier build's unanswered row, or a system's Private withdrawn) and must be deleted from the database. */
  void classificationRemovalRequested( const QUuid& row_id );

private:
  LocalNetworkProbeInterface* mp_probe = nullptr;
  NetworkClassifierConfig m_config;
  const ClockGuard* mp_clockGuard = nullptr; /**< See setClockGuard(); null means the system clock. */
  bool m_savedLoaded = false;
  QList<JoinedNetwork> m_joinedNetworks;
  QHash<QString, NetworkClassification> m_classifications; /**< Keyed by networkId. */
};

inline const QList<JoinedNetwork>& NetworkClassifier::joinedNetworks() const noexcept { return m_joinedNetworks; }
inline const NetworkClassifierConfig& NetworkClassifier::config() const noexcept { return m_config; }

#endif // MM_NETWORKCLASSIFIER_H
