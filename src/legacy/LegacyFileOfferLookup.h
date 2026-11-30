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

#ifndef MM_LEGACYFILEOFFERLOOKUP_H
#define MM_LEGACYFILEOFFERLOOKUP_H

#include "LegacyFileInfo.h"

#include <QUuid>

#include <optional>

/**
 * @class LegacyFileOfferLookup
 * @brief What LegacyProtocolTranslator needs to know about file offers: the one interface between the translator and the file transfer engine.
 *
 * LegacyFileTransferServer is the real one; the translator's tests use an
 * in-memory fake. The translator only ever reads: registering an offer
 * the peer made is LegacyConnection's job, from the translator's Output.
 */
class LegacyFileOfferLookup
{
public:
  virtual ~LegacyFileOfferLookup() = default;

  /** @return The offer this side made to peer_uuid as message_id, to put on the wire; nothing when none was registered. */
  [[nodiscard]] virtual std::optional<LegacyFileInfo> outgoingOffer( const QUuid& message_id, const QUuid& peer_uuid ) const = 0;

  /** @return The message id of the offer this side made to peer_uuid with the old file id file_id, for its refusal. */
  [[nodiscard]] virtual std::optional<QUuid> outgoingMessageId( quint64 file_id, const QUuid& peer_uuid ) const = 0;

  /** @return The offer peer_uuid made as message_id, as received; nothing when none was registered. */
  [[nodiscard]] virtual std::optional<LegacyFileInfo> incomingOffer( const QUuid& message_id, const QUuid& peer_uuid ) const = 0;
};

#endif // MM_LEGACYFILEOFFERLOOKUP_H
