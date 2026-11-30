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

#ifndef MM_CONNECTIONTESTSTEP_H
#define MM_CONNECTIONTESTSTEP_H

#include <QMetaType>
#include <QString>
#include <QVariantMap>

/**
 * @struct ConnectionTestStep
 * @brief One step of a connection test as the person reads it: which step, its verdict, a code saying what was found and the details that go with it.
 *
 * Made by SmartConnectionTestDiagnosis from ConnectionTestFacts; the
 * interface turns code and details into a sentence, the console sends them
 * as they are.
 *
 * **Codes as words, not enums**: what a step can find differs per step,
 * and the console and QML both compare words (`notFound`, `refused`);
 * one enum per step would buy nothing but a translation table. The words
 * are listed per step in SmartConnectionTestDiagnosis.
 *
 * **Deliberately bare camelCase fields**: a plain data holder, in the
 * style of DialEndFacts.
 */
struct ConnectionTestStep
{
  /**
   * @brief The steps, in the order they are shown and tried.
   *
   * **Deliberately no explicit numeric values**: process-local, never
   * persisted, never sent; the console spells them by stepName().
   */
  enum class Step
  {
    Name,      /**< The name looked up, to which addresses. */
    Place,     /**< Inside one of our own networks, this device, or elsewhere. */
    Tcp,       /**< TCP to the port: connected, refused, no answer -- and in how long. */
    Answerer,  /**< Who answered: BeeBEEP 6, BeeBEEP 5, another network password, another program. */
    TheirView, /**< Whether the address and port dialed are the answerer's own; how it sees us. */
    WayBack,   /**< The answerer dials our listening port back. */
    OurSide,   /**< Our listener and this machine's firewall. */
    NumSteps   /**< Sentinel one past the last real step; never itself a step. */
  };

  /**
   * @brief How a step went.
   *
   * **Deliberately no explicit numeric values**: process-local; the
   * console spells them by verdictName().
   */
  enum class Verdict
  {
    Pending,      /**< Not known yet: the test is still running. */
    Passed,       /**< Fine. */
    Failed,       /**< Not fine: the first failed step names the cause. */
    Warning,      /**< Works, but something is unusual (a port forward, a firewall rule). */
    Info,         /**< A fact, neither good nor bad (where the address is). */
    Skipped,      /**< Not tried: an earlier step failed. */
    NotAvailable  /**< The other side cannot say (a 5.x, an older 6.x, no reply). */
  };

  Step step{ Step::Name };
  Verdict verdict{ Verdict::Pending };
  QString code;        /**< What was found, one word of the step's list; empty while Pending. */
  QVariantMap details; /**< The values the sentence needs: addresses, milliseconds, a version, a port. */

  bool operator==( const ConnectionTestStep& ) const = default;

  /** @brief The step's own name, as the console spells it ("name", "tcp", "wayBack"...); "unknown" outside the range. */
  [[nodiscard]] static QString stepName( Step step );
  /** @brief The verdict's own name, as the console spells it ("passed", "notAvailable"...). */
  [[nodiscard]] static QString verdictName( Verdict verdict );
};

Q_DECLARE_METATYPE( ConnectionTestStep )

#endif // MM_CONNECTIONTESTSTEP_H
