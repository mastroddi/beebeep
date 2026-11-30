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

#ifndef MM_SMARTFIREWALLJUDGE_H
#define MM_SMARTFIREWALLJUDGE_H

#include "FirewallFacts.h"

#include <QString>

/**
 * @class SmartFirewallJudge
 * @brief Decides from the firewall's facts whether other users can reach BeeBEEP on the networks this machine is on now.
 *
 * **Decides, never reads and never acts**: a FirewallProbeInterface states
 * the facts, whoever shows the verdict shows it. Pure and compiled on every
 * platform, so every case below is a test row anywhere.
 *
 * **The rules, in order**:
 * 1. Facts not read -> Unknown.
 * 2. A firewall other than Windows' own is registered -> ThirdParty: it
 *    decides, and nothing of it can be read.
 * 3. Each current profile on its own: the firewall off -> Open; "block
 *    all inbound" -> Blocked; an enabled block rule covering our TCP or
 *    our UDP -> Blocked (a block rule wins over any allow); enabled allow
 *    rules covering **both** TCP and UDP -> Allowed; **one protocol only
 *    -> Blocked**, since discovery is UDP and chat is TCP and either one
 *    missing leaves the user alone; no rule at all -> whatever the
 *    profile does with traffic no rule covers: let through -> Open;
 *    blocked -> PromptComes, **unless we already listen or the profile
 *    shows no prompts** -> Blocked.
 * 4. The profiles combined, the worst first: Blocked, PromptComes,
 *    Allowed, Open (a cable on a private network and a Wi-Fi on a public
 *    one: the public one decides what the person sees).
 * 5. An administrator's policy over the local rules turns every verdict
 *    but Open into Policy: the rules read here may not be the ones
 *    applied, so nothing certain can be said.
 *
 * **Why "no rule while we listen" is Blocked**: Windows writes a pair of
 * block rules for a program the moment it first listens, and turns them
 * into allow rules only when its prompt is answered Allow; an open prompt
 * is already a block. No rule *and* listening therefore means the prompt
 * could not be shown (prompts off), and nothing gets in.
 */
class SmartFirewallJudge
{
public:
  /**
   * @enum Verdict
   * @brief What the firewall does to BeeBEEP's inbound traffic. Explicit values: the console names them.
   */
  enum class Verdict
  {
    Unknown = 0,     /**< Not read (not Windows, not read yet, or the firewall could not be read). */
    Open = 1,        /**< The firewall is off, or lets through what no rule covers. */
    Allowed = 2,     /**< Allow rules for our TCP and UDP on every current profile. */
    Blocked = 3,     /**< A block rule, "block all inbound", a rule for one protocol only, or no rule while we listen. */
    PromptComes = 4, /**< No rule yet: Windows asks at our first listen. */
    ThirdParty = 5,  /**< Another firewall decides, and it cannot be read. */
    Policy = 6,      /**< An administrator's policy decides over the local rules. */
    NumVerdicts
  };

  SmartFirewallJudge() = delete;

  /**
   * @brief The verdict on these facts for our TCP listening port and UDP discovery port.
   * @param facts What the probe read; the rules that cannot concern us are not in it.
   * @param tcp_port Our TCP listening port, to which an inbound rule must apply.
   * @param udp_port Our UDP discovery port, to which an inbound rule must apply.
   * @param is_listening True once our listener is up: from then on "no rule" means blocked, not "the prompt comes".
   */
  [[nodiscard]] static Verdict judge( const FirewallFacts& facts, quint16 tcp_port, quint16 udp_port, bool is_listening );

  /** @brief The verdict's name for the console and the logs: an empty string for Unknown. */
  [[nodiscard]] static QString verdictName( Verdict verdict );

  /**
   * @brief True when a rule's local port list covers this port.
   *
   * Windows writes the list as "*" or empty (every port), single ports and
   * ranges separated by commas ("6475,7000-7010"); a keyword it uses for
   * system rules ("RPC", "Teredo", ...) covers none of ours.
   */
  [[nodiscard]] static bool portsCover( const QString& local_ports, quint16 port );

  /** @brief True when this rule concerns traffic of the given protocol to the given port. */
  [[nodiscard]] static bool ruleCovers( const FirewallFacts::RuleFacts& rule, FirewallFacts::Protocol protocol, quint16 port );
};

#endif // MM_SMARTFIREWALLJUDGE_H
