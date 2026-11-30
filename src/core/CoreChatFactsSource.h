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

#ifndef MM_CORECHATFACTSSOURCE_H
#define MM_CORECHATFACTSSOURCE_H

#include "ChatFactsSource.h"

class Core;

/**
 * @class CoreChatFactsSource
 * @brief A ChatFactsSource that reads Core itself: for Core's own judgments, on its thread.
 *
 * Built where Core judges a poll or a search, from Core's live users
 * and groups: the rule's code never reads Core directly.
 */
class CoreChatFactsSource : public ChatFactsSource
{
public:
  /** @param core Must outlive this object. */
  explicit CoreChatFactsSource( const Core& core ) noexcept;

  [[nodiscard]] User localUser() const override;
  [[nodiscard]] User findUser( VNumber user_id ) const override;
  [[nodiscard]] Group findGroup( VNumber group_id ) const override;
  [[nodiscard]] UserList remoteUsers() const override;
  [[nodiscard]] bool isLegacyPeer( VNumber user_id ) const override;

private:
  const Core& m_core;
};

#endif // MM_CORECHATFACTSSOURCE_H
