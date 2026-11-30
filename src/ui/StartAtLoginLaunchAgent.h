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

#ifndef MM_STARTATLOGINLAUNCHAGENT_H
#define MM_STARTATLOGINLAUNCHAGENT_H

#include "StartAtLoginStoreInterface.h"

/**
 * @class StartAtLoginLaunchAgent
 * @brief macOS: the launch agent in the bundle, registered through SMAppService.
 *
 * **Deliberately an agent, not mainAppService**: only a property list can pass
 * --started-at-login. registeredExecutable() is empty: the agent is relative to the
 * bundle, so a moved application needs nothing written.
 */
class StartAtLoginLaunchAgent : public StartAtLoginStoreInterface
{
public:
  [[nodiscard]] bool isOn() const override;
  [[nodiscard]] QString registeredExecutable() const override;
  [[nodiscard]] bool turnOn( const QString& executable ) override;
  [[nodiscard]] bool turnOff() override;
  [[nodiscard]] bool isHeldOffBySystem() const override;
  void openSystemSettings() override;
};

#endif // MM_STARTATLOGINLAUNCHAGENT_H
