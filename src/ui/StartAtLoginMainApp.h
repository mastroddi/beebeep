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

#ifndef MM_STARTATLOGINMAINAPP_H
#define MM_STARTATLOGINMAINAPP_H

#include "StartAtLoginStoreInterface.h"

#include <memory>

/**
 * @class StartAtLoginMainApp
 * @brief macOS: BeeBEEP itself as the session's login item, through SMAppService.mainAppService.
 *
 * **Deliberately the application, not a launch agent**: LaunchServices opens
 * it at login as a click would, so turning the switch on starts nothing
 * beside a running BeeBEEP, and the open event says the launch was a login
 * (LoginLaunchDetector) -- no argument needed. registeredExecutable() is
 * empty: the item is the bundle, so a moved application needs nothing
 * written.
 *
 * **Deliberately only a build signed for release** (create()): the system
 * records the signature of the build that registers an item and keeps that
 * record past any unregister, so a development build's registration could
 * make the system refuse a released build's login start; and a login item
 * is found by bundle identifier, so a development copy in a build folder
 * could be the one started at the person's login.
 *
 * **The launch agent of earlier builds is moved here once** (create()): an
 * agent turned on becomes this login item, one the person held off in
 * System Settings is removed and stays off. Its property list stays in the
 * bundle for that alone: the system reads an agent whose list has left the
 * bundle as not found and refuses to unregister it, while launchd keeps it.
 */
class StartAtLoginMainApp : public StartAtLoginStoreInterface
{
public:
  /** @brief What the earlier builds' launch agent is, as the system says. */
  enum class AgentState
  {
    NotRegistered,
    Enabled,
    RequiresApproval,
    NotFound
  };

  /** @brief What its move to the login item does. */
  enum class AgentMove
  {
    Nothing,             /**< No agent: nothing to move. */
    UnregisterAndTurnOn, /**< On: the agent goes, the login item is turned on in its place. */
    UnregisterOnly       /**< Held off by the person: the agent goes, start at login stays off. */
  };

  /** @brief The login item of this build, or nothing (one warning logged) when isSignedForRelease() is false; moves an earlier build's agent first. */
  [[nodiscard]] static std::unique_ptr<StartAtLoginStoreInterface> create();

  /** @brief Whether the running code is signed Developer ID or by the Mac App Store; ad-hoc and development signatures are not. */
  [[nodiscard]] static bool isSignedForRelease();

  /** @brief The move for an agent in agent_state. */
  [[nodiscard]] static AgentMove agentMoveFor( AgentState agent_state ) noexcept;

  [[nodiscard]] bool isOn() const override;
  [[nodiscard]] QString registeredExecutable() const override;
  [[nodiscard]] bool turnOn( const QString& executable ) override;
  [[nodiscard]] bool turnOff() override;
  [[nodiscard]] bool isHeldOffBySystem() const override;
  void openSystemSettings() override;

private:
  /** @brief Moves an earlier build's launch agent to the login item (agentMoveFor()); the one place that touches the agent. */
  static void moveLaunchAgent();
};

#endif // MM_STARTATLOGINMAINAPP_H
