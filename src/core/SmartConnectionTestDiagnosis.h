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

#ifndef MM_SMARTCONNECTIONTESTDIAGNOSIS_H
#define MM_SMARTCONNECTIONTESTDIAGNOSIS_H

#include "ConnectionTestFacts.h"
#include "ConnectionTestStep.h"

#include <QList>
#include <QString>

/**
 * @class SmartConnectionTestDiagnosis
 * @brief What a connection test's facts mean: each step's verdict and code, and the one most likely cause when something failed.
 *
 * Core and NetworkManager only state facts (ConnectionTestFacts); every
 * judgment of the test lives here, so a misreading is corrected in one
 * place and tested without a network.
 *
 * The codes, per step:
 * - **name**: `address` (no lookup), `found` (details `addresses`), `notFound`, `onlyThisDevice`.
 * - **place**: `thisDevice`, `ownNetwork` (details `network`), `elsewhere`.
 * - **tcp**: `connected` (details `msecs`), `alreadyConnected`, `refused`, `noAnswer`, `unreachable`, `notAllowed`, `blocked`.
 * - **answerer**: `beebeep6` (details `version`), `beebeep5`, `otherPassword` (details `orNewer` for a Hello sealed newer),
 *   `outOfSight`, `incompatible` (details `reason`), `otherProgram`.
 * - **theirView**: `matches`, `notTheirAddress`, `notTheirPort` (details `observedHost`, `observedPort`, `listenPort`),
 *   `noReply`, `olderVersion`, `notAvailable` (a 5.x).
 * - **wayBack**: `connected` (details `msecs`), `refused`, `noAnswer`, `unreachable`, `rateLimited`, `notTried`, `noReply`,
 *   `olderVersion`, `notAvailable`.
 * - **ourSide**: `listening` (details `port`), `notListening`, `firewallBlocks`.
 *
 * The causes: `none` (everything passed), `checkName`, `thisDevice`,
 * `notAllowed`, `blocked`, `notRunning`, `firewallOrIsolation`,
 * `routerOrVpn`, `notThere`, `networkPassword`, `noSharedCircle`,
 * `incompatibleSettings`, `otherProgram`, `ourFirewall`, `oneWay`,
 * `notListening`; empty while a step is still pending.
 *
 * **Deliberately static and stateless**: the facts are the whole input,
 * so the same facts always read the same.
 */
class SmartConnectionTestDiagnosis
{
public:
  SmartConnectionTestDiagnosis() = delete;

  /**
   * @brief Every step, in ConnectionTestStep::Step's order, as the facts read now.
   * @param facts What the test has learned so far.
   * @return Exactly ConnectionTestStep::Step::NumSteps steps; those not known yet are Pending.
   */
  [[nodiscard]] static QList<ConnectionTestStep> steps( const ConnectionTestFacts& facts );

  /**
   * @brief The most likely cause, from the first step that failed.
   *
   * A failed way back is our firewall when this machine's firewall blocks
   * our ports, a one-way network otherwise; a dial that got no answer is
   * a firewall or a Wi-Fi that keeps devices apart on our own network,
   * a router or a VPN elsewhere.
   * @param facts The same facts steps() read.
   * @param steps What steps() returned for them.
   * @return One of the class comment's causes; empty while any step is Pending.
   */
  [[nodiscard]] static QString cause( const ConnectionTestFacts& facts, const QList<ConnectionTestStep>& steps );

  /** @brief True when no step is Pending: the test has nothing left to learn. */
  [[nodiscard]] static bool isFinished( const QList<ConnectionTestStep>& steps );

private:
  [[nodiscard]] static ConnectionTestStep nameStep( const ConnectionTestFacts& facts );
  [[nodiscard]] static ConnectionTestStep placeStep( const ConnectionTestFacts& facts, const ConnectionTestStep& name );
  [[nodiscard]] static ConnectionTestStep tcpStep( const ConnectionTestFacts& facts, const ConnectionTestStep& name );
  [[nodiscard]] static ConnectionTestStep answererStep( const ConnectionTestFacts& facts, const ConnectionTestStep& tcp );
  [[nodiscard]] static ConnectionTestStep theirViewStep( const ConnectionTestFacts& facts, const ConnectionTestStep& answerer );
  [[nodiscard]] static ConnectionTestStep wayBackStep( const ConnectionTestFacts& facts, const ConnectionTestStep& answerer );
  [[nodiscard]] static ConnectionTestStep ourSideStep( const ConnectionTestFacts& facts );
  /** @brief What a step that depends on the answerer is when the answerer has no reply to give: Pending, Skipped, or NotAvailable with its code; std::nullopt when a reply is there to read. */
  [[nodiscard]] static std::optional<ConnectionTestStep> withoutReply( ConnectionTestStep::Step step, const ConnectionTestFacts& facts, const ConnectionTestStep& answerer );
};

#endif // MM_SMARTCONNECTIONTESTDIAGNOSIS_H
