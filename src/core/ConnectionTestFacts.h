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

#ifndef MM_CONNECTIONTESTFACTS_H
#define MM_CONNECTIONTESTFACTS_H

#include "ConnectionTestReplyPayload.h"
#include "DialEndFacts.h"
#include "DialOutcome.h"
#include "NetworkAddress.h"
#include "SmartFirewallJudge.h"

#include <QHostAddress>
#include <QList>
#include <QString>
#include <optional>

/**
 * @struct ConnectionTestFacts
 * @brief Everything a running connection test has learned so far -- the input to SmartConnectionTestDiagnosis.
 *
 * Filled in by Core as the network thread and the answerer report: the
 * lookup, where the address is, how the test's own dial ended, who
 * answered, the reply, our own listener and firewall. Facts only: what
 * they mean for the person is the diagnosis' to say.
 *
 * **Deliberately bare camelCase fields**: a plain data holder, in the
 * style of DialEndFacts.
 */
struct ConnectionTestFacts
{
  /**
   * @brief How the test's own dial ended, as far as Core knows.
   *
   * **Deliberately no explicit numeric values**: process-local.
   */
  enum class DialEnding
  {
    NotYet,           /**< Not dialed yet, or still connecting. */
    NotAllowed,       /**< Not dialed: the administrator's list leaves the address out. */
    Blocked,          /**< Not dialed: the person blocked this address. */
    AlreadyConnected, /**< Not dialed: a link to the address was already up; the request rides on it. */
    Handshaked,       /**< The dial reached a session key with a BeeBEEP 6. */
    Ended             /**< The dial ended without a handshake; dialOutcome and dialEndFacts say how. */
  };

  QString host;                               /**< As the person wrote it, without the port. */
  quint16 port{ 0 };                          /**< The port dialed. */
  bool isLiteralAddress{ false };             /**< host is an address: there was no name to look up. */
  bool isLookupDone{ false };                 /**< The name was looked up (always true for a literal address once the test starts). */
  QList<QHostAddress> lookedUpAddresses;      /**< Every address the name resolved to. */
  bool isOnlyThisDevice{ false };             /**< The name resolved only to this installation itself. */
  NetworkAddress dialedAddress;               /**< The address chosen and dialed; invalid until known. */
  bool isDialedAddressThisDevice{ false };    /**< The address dialed is one of this machine's own (another instance here). */
  bool isOnOwnNetwork{ false };               /**< The address dialed is inside the subnet of a network this device is on. */
  QString ownNetworkName;                     /**< That network's name (JoinedNetwork::name), when isOnOwnNetwork. */

  DialEnding dialEnding{ DialEnding::NotYet };
  std::optional<DialOutcome> dialOutcome;     /**< With DialEnding::Ended: classifyDialEnd()'s verdict. */
  DialEndFacts dialEndFacts;                  /**< With DialEnding::Ended: what the socket recorded. */
  qint64 connectMsecs{ -1 };                  /**< From the dial's start to its TCP connect (or handshake when the connect was not timed); -1 if never. */
  bool isLegacyRetrying{ false };             /**< The legacy bridge is trying an old HELLO on the address after the native one went unanswered. */
  bool isLegacyAnswered{ false };             /**< That old HELLO completed: a BeeBEEP 5 answered. */
  bool isLegacySearchSilent{ false };         /**< With isLegacyWithheld: a person's search sends no old datagram either (the administrator announces only to the listed hosts), so a 5.x there would not dial in. */
  bool isLegacyWithheld{ false };             /**< The listener sent no Hello and the old HELLO was not tried: a network password is set, and the old HELLO would carry its hash. */
  std::optional<LinkByeReason> linkEndedBye;  /**< After the handshake, the answerer closed the test's link with this Bye before replying (its circles judged us out of sight). */

  QString peerAppVersion;                     /**< The answerer's version as its UserPreferences said, if they came; the reply's wins. */
  std::optional<ConnectionTestReplyPayload> reply; /**< The answerer's reply, once it came. */
  bool isRequestRefused{ false };             /**< The answerer cannot read the request (UnknownTypeNotice): an older 6.x. */
  bool isReplyTimedOut{ false };              /**< No reply came in time. */

  quint16 localListenPort{ 0 };               /**< Our listening port; 0 when nothing listens. */
  SmartFirewallJudge::Verdict firewallVerdict{ SmartFirewallJudge::Verdict::Unknown }; /**< This machine's firewall for our ports (Windows), Unknown elsewhere. */
};

#endif // MM_CONNECTIONTESTFACTS_H
