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

#ifndef MM_FIREWALLFACTS_H
#define MM_FIREWALLFACTS_H

#include <QList>
#include <QMetaType>
#include <QString>

/**
 * @struct FirewallFacts
 * @brief What the system's firewall says about this program's inbound traffic right now: plain facts, no verdict.
 *
 * Filled by a FirewallProbeInterface (on Windows, Windows Defender
 * Firewall read through its COM policy object, as a standard user);
 * judged by SmartFirewallJudge. **Deliberately compiled on every
 * platform**: only the Windows probe fills one, but the judge and its
 * tests run everywhere, on facts a test writes by hand.
 *
 * **Only the rules that can concern us**: the inbound rules that name this
 * program, and the inbound rules that name no program but cover one of
 * our ports -- never the whole rule set (hundreds of rules).
 */
struct FirewallFacts
{
  /**
   * @enum Profile
   * @brief A firewall profile, with the bit Windows gives it, so a rule's profile mask reads directly.
   */
  enum class Profile
  {
    Domain = 1,
    Private = 2,
    Public = 4
  };

  /**
   * @enum Protocol
   * @brief Which traffic a rule covers, as far as we care: our chat is TCP, our discovery UDP.
   */
  enum class Protocol
  {
    Any,
    Tcp,
    Udp,
    Other /**< Neither of ours (ICMP, a numbered protocol): such a rule never concerns us. */
  };

  /**
   * @enum LocalPolicy
   * @brief Whether rules written on this machine are what decides, or an administrator's policy over them.
   */
  enum class LocalPolicy
  {
    LocalRulesDecide,       /**< The usual case: the rules read here are the ones applied. */
    PolicyOverridesLocal,   /**< A group policy ignores local rules: what is read here may not be applied. */
    InboundBlockedByPolicy  /**< A group policy blocks inbound traffic whatever the rules say. */
  };

  /**
   * @struct ProfileFacts
   * @brief One profile the machine is on now (more than one with a cable and a Wi-Fi of different kinds).
   */
  struct ProfileFacts
  {
    Profile profile{ Profile::Public };
    bool enabled{ true };               /**< The firewall is on for this profile. */
    bool blockAllInbound{ false };      /**< "Block all incoming connections", allow rules included. */
    bool defaultInboundBlocks{ true };  /**< What happens to inbound traffic no rule covers: blocked (the default) or allowed. */
    bool notificationsDisabled{ false }; /**< No prompt is ever shown on this profile: a program with no rule is just blocked. */
  };

  /**
   * @struct RuleFacts
   * @brief One inbound rule that names this program or covers one of our ports.
   */
  struct RuleFacts
  {
    QString name;
    QString grouping;
    bool allow{ true };
    bool enabled{ true };
    int profiles{ 0 };                 /**< Profile bits; every bit set for "all profiles". */
    Protocol protocol{ Protocol::Any };
    QString localPorts;                /**< As Windows writes it: empty or "*" for every port, else "6475" or "6475,7000-7010". */
    bool namesProgram{ false };        /**< The rule names this program; false: a rule for our ports with no program. */
  };

  bool isRead{ false };                /**< False when the firewall could not be read at all (COM refused, not Windows). */
  QList<ProfileFacts> currentProfiles;
  QList<RuleFacts> rules;
  int thirdPartyProducts{ 0 };         /**< Firewalls other than Windows' own registered with the system. */
  LocalPolicy localPolicy{ LocalPolicy::LocalRulesDecide };

  /** @brief One line for the log: every profile's facts and every rule read, so a support question can be answered from it. */
  [[nodiscard]] QString summary() const;

  /** @brief The profiles the machine is on now, for a sentence: "Public", "Private and Public"; "unknown" when none was read. */
  [[nodiscard]] QString currentProfileNames() const;

  /**
   * @return True when a rule naming this program carries the group the installers give theirs.
   *
   * "Allowed apps" lists such a rule under its group, "BeeBEEP"; the rules
   * Windows writes from its prompt have no group and are listed under their
   * name, the file's. So this, and not where the program lies, says which
   * row the person will find: an installation made with no rule of its own
   * has the prompt's.
   */
  [[nodiscard]] bool hasInstallerRule() const;

  /** @return True when an enabled block rule was read: the prompt was refused or cancelled, rather than never shown. */
  [[nodiscard]] bool hasEnabledBlockRule() const;
};

Q_DECLARE_METATYPE( FirewallFacts )

#endif // MM_FIREWALLFACTS_H
