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

#ifndef MM_STARTATLOGINSTOREINTERFACE_H
#define MM_STARTATLOGINSTOREINTERFACE_H

#include <QString>

/**
 * @class StartAtLoginStoreInterface
 * @brief What one system keeps for "start with the session": the only places BeeBEEP writes it.
 *
 * **Deliberately no copy of ours**: isOn() asks the system every time, so what
 * the person turned off in the system's own settings is off here.
 */
class StartAtLoginStoreInterface
{
public:
  virtual ~StartAtLoginStoreInterface() = default;

  /** @brief Whether the system will start BeeBEEP at the next login, asked now. */
  [[nodiscard]] virtual bool isOn() const = 0;

  /** @brief The executable the entry names; empty when there is no entry or the system keeps no path. */
  [[nodiscard]] virtual QString registeredExecutable() const = 0;

  /** @brief Writes the entry for executable, clearing any "disabled" the system kept; false when it could not be written. */
  [[nodiscard]] virtual bool turnOn( const QString& executable ) = 0;

  /** @brief Removes the entry; false when it could not be removed. */
  [[nodiscard]] virtual bool turnOff() = 0;

  /** @brief Whether the person turned the entry off in the system's own settings and only they can turn it back on there. */
  [[nodiscard]] virtual bool isHeldOffBySystem() const { return false; }

  /** @brief Opens the system's page where the entry can be turned back on. */
  virtual void openSystemSettings() {}
};

#endif // MM_STARTATLOGINSTOREINTERFACE_H
