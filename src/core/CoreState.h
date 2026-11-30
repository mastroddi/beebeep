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

#ifndef MM_CORESTATE_H
#define MM_CORESTATE_H

#include "CoreStateApp.h"
#include "CoreStateChats.h"
#include "CoreStateNetwork.h"
#include "CoreStatePlugins.h"
#include "CoreStateSettings.h"
#include "CoreStateUsers.h"

/**
 * @class CoreState
 * @brief What the interface reads of Core: one value per domain, as Core held it at the end of a turn, immutable once published.
 *
 * Built by CorePublisher on Core's thread, handed to CoreClient as a
 * `std::shared_ptr<const CoreState>`, read on the interface's thread (or
 * any other: nothing in it changes after publication). A domain no signal
 * touched in a turn is carried over from the previous state, shared.
 *
 * **Deliberately one member per domain, each its own class**: a domain's
 * rebuild and its getters live in their own files, so two domains are
 * never changed in the same lines.
 */
class CoreState
{
public:
  /** @brief The users and groups. */
  [[nodiscard]] inline const CoreStateUsers& users() const noexcept;

  /** @brief The application's own: problems, search, the default chat's cap, the clock, Core's numbers. */
  [[nodiscard]] inline const CoreStateApp& app() const noexcept;

  /** @brief The choices kept in the settings and the secret store. */
  [[nodiscard]] inline const CoreStateSettings& settings() const noexcept;

  /** @brief Per chat: the last message, the counts, muted, archived, the draft, what waits, who is typing. */
  [[nodiscard]] inline const CoreStateChats& chats() const noexcept;
  [[nodiscard]] inline const CoreStatePlugins& plugins() const noexcept;

  /** @brief The networks and their classification, the firewall, the search distance, the connection test. */
  [[nodiscard]] inline const CoreStateNetwork& network() const noexcept;

private:
  friend class CorePublisher; // the only writer, before publication

  CoreStateUsers m_users;
  CoreStateApp m_app;
  CoreStateSettings m_settings;
  CoreStateChats m_chats;
  CoreStatePlugins m_plugins;
  CoreStateNetwork m_network;
};

inline const CoreStateUsers& CoreState::users() const noexcept { return m_users; }
inline const CoreStateApp& CoreState::app() const noexcept { return m_app; }
inline const CoreStateSettings& CoreState::settings() const noexcept { return m_settings; }
inline const CoreStateChats& CoreState::chats() const noexcept { return m_chats; }
inline const CoreStatePlugins& CoreState::plugins() const noexcept { return m_plugins; }
inline const CoreStateNetwork& CoreState::network() const noexcept { return m_network; }

#endif // MM_CORESTATE_H
