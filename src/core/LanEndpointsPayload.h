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
#ifndef MM_LANENDPOINTSPAYLOAD_H
#define MM_LANENDPOINTSPAYLOAD_H

#include "LanEndpoint.h"

#include <QByteArray>
#include <QList>

/**
 * @class LanEndpointsPayload
 * @brief Network payload carried by a Message::Type::LanEndpoints: the addresses this node listens on in its local networks.
 *
 * Sent over a Bluetooth link, to a peer the link proves, so that two peers
 * linked there try each other's address on a Wi-Fi they share where the
 * broadcast does not reach (client isolation, a subnet beyond it).
 * **Deliberately a message of its own, not a field of the preferences**: a
 * fact of the transport, not a preference; it goes over Bluetooth only (a
 * LAN peer already knows our address) and changes with the network, not
 * with the person.
 *
 * **Read entry by entry**: an entry whose address does not parse, whose
 * prefix does not fit its family or whose port is 0 is skipped, never the
 * payload refused; a count above c_maxEndpoints is a corrupt or hostile
 * frame, refused before anything is allocated. The writer sends at most
 * c_maxEndpoints.
 */
class LanEndpointsPayload
{
public:
  /** @brief The most entries a payload carries: no node has this many local networks. */
  static constexpr int c_maxEndpoints = 16;

  /** @brief Constructs an empty payload. */
  LanEndpointsPayload() = default;

  /** @brief Constructs a payload of endpoints; past c_maxEndpoints the rest is not written. */
  explicit LanEndpointsPayload( const QList<LanEndpoint>& endpoints );

  /** @brief The endpoints carried. */
  [[nodiscard]] inline const QList<LanEndpoint>& endpoints() const noexcept;

  /**
   * @brief Serializes this payload into its binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag, false only if the buffer is truncated, below the oldest readable version or counts more than c_maxEndpoints entries.
   * @return The reconstructed payload; default-constructed on failure.
   */
  [[nodiscard]] static LanEndpointsPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<LanEndpoint> m_endpoints;
};

inline const QList<LanEndpoint>& LanEndpointsPayload::endpoints() const noexcept { return m_endpoints; }

#endif // MM_LANENDPOINTSPAYLOAD_H
