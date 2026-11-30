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

#ifndef MM_CORESTATECHATFACTSSOURCE_H
#define MM_CORESTATECHATFACTSSOURCE_H

#include "ChatFactsSource.h"

class CoreState;

/**
 * @class CoreStateChatFactsSource
 * @brief A ChatFactsSource that reads a published CoreState: for a reader on the interface's thread.
 *
 * Holds a reference: build it where the rule runs, from the state of
 * that moment, and never keep it across an event.
 */
class CoreStateChatFactsSource : public ChatFactsSource
{
public:
  /** @param state Must outlive this object. */
  explicit CoreStateChatFactsSource( const CoreState& state ) noexcept;

  [[nodiscard]] User localUser() const override;
  [[nodiscard]] User findUser( VNumber user_id ) const override;
  [[nodiscard]] Group findGroup( VNumber group_id ) const override;
  [[nodiscard]] UserList remoteUsers() const override;
  [[nodiscard]] bool isLegacyPeer( VNumber user_id ) const override;

private:
  const CoreState& m_state;
};

#endif // MM_CORESTATECHATFACTSSOURCE_H
