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


#ifndef MM_LINKMESSAGEGATE_H
#define MM_LINKMESSAGEGATE_H

#include "Message.h"

/**
 * @class LinkMessageGate
 * @brief What one link lets through once only: today the peer's PreferencesExchange, the one each side sends as the
 *        link comes up.
 *
 * Applying an exchange may make Core apply the peer's kept preferences again, up to 256 KiB, and send ours whole: a
 * peer that repeats a few-byte exchange would keep Core busy for nothing. **Deliberately per connection, never per
 * peer**: Core does not know which link a message came on, and a peer that restarted while a relay kept it in reach
 * sends its new link's exchange to a Core that never saw it go -- per peer, that one would be lost. A relayed message
 * travels inside its `Relay` envelope, so it is never taken for this link's own and never uses up its slot.
 *
 * One instance per connection, consulted where each transport hands a message on (Connection, BluetoothConnection).
 */
class LinkMessageGate
{
public:
  /** @return False for a message this link has already had its share of: it is dropped, and counted in dropped(). */
  [[nodiscard]] bool admits( const Message& message ) noexcept;

  /** @brief The messages admits() refused on this link. */
  [[nodiscard]] quint64 dropped() const noexcept { return m_dropped; }

private:
  bool m_exchangeSeen{ false };
  quint64 m_dropped{ 0 };
};

#endif // MM_LINKMESSAGEGATE_H
