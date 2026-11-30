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

#ifndef MM_UNKNOWNTYPELEDGER_H
#define MM_UNKNOWNTYPELEDGER_H

#include "CoreTypes.h"

#include <QHash>
#include <QPair>
#include <QSet>

/**
 * @class UnknownTypeLedger
 * @brief What this run already did about a Message::Type one side did not know: the once-per-(peer, type) and once-per-run facts.
 *
 * Two directions, one ledger:
 * * **Received**: a peer sent us a type we do not know. The first time per
 *   (peer, type) Core logs it and answers with an UnknownTypeNotice;
 *   every later one is only counted.
 * * **Refused**: a peer told us it does not know a type we sent. From then
 *   on nothing of that type goes to that peer, and the user is told once.
 *
 * Plus the upgrade nudge, once per run in all: a network halfway through
 * an upgrade would otherwise show one per peer.
 *
 * **Deliberately per run, never persisted**: a peer may be upgraded before
 * the next start, and its version is relearned on every connect anyway
 * (UserSystemInfo). The raw qint32 value is kept, never a Message::Type:
 * on the received side it is by definition none of ours.
 */
class UnknownTypeLedger
{
public:
  /** @brief Records that user_id sent raw_type, which this build does not know; true only the first time for that pair this run. */
  [[nodiscard]] bool noteUnknownTypeReceived( VNumber user_id, qint32 raw_type );

  /** @brief Records that user_id cannot read raw_type; true only the first time for that pair this run. */
  [[nodiscard]] bool noteTypeRefused( VNumber user_id, qint32 raw_type );

  /** @brief Whether user_id said it cannot read raw_type this run. */
  [[nodiscard]] bool isTypeRefused( VNumber user_id, qint32 raw_type ) const;

  /**
   * @brief Whether a notice about raw_type can concern something we send: a type of our own range above the transport-level ones, or one noteTypeSentForTest() recorded.
   *
   * A notice about anything else is noise, never a reason to stop sending.
   */
  [[nodiscard]] bool isTypeWeSend( qint32 raw_type ) const;

  /** @brief Records a raw type Core::sendUnknownTypeForTest() posted: a notice about it is honored as a real newer build's would be, which is what the scenario proves. */
  void noteTypeSentForTest( qint32 raw_type );

  /** @brief True the first time it is asked this run, false ever after: the one upgrade nudge. */
  [[nodiscard]] bool takeNudge() noexcept;

private:
  using PeerType = QPair<VNumber, qint32>;

  QSet<PeerType> m_unknownReceived;
  QSet<PeerType> m_refused;
  QSet<qint32> m_typesSentForTest;
  bool m_nudgeTaken{ false };
};

#endif // MM_UNKNOWNTYPELEDGER_H
