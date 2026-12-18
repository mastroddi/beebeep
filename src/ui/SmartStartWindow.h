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

#ifndef MM_SMARTSTARTWINDOW_H
#define MM_SMARTSTARTWINDOW_H

/**
 * @class SmartStartWindow
 * @brief Decides how the desktop window comes up: open, hidden in the tray, or minimized.
 *
 * **Deliberately open unless the login started it or the person chose
 * otherwise** ("At start", StartWindowSetting: minimized, or hidden in the
 * tray -- minimized where the desktop has none), and open whatever the
 * choice for a new build or a question only the person can answer.
 */
class SmartStartWindow
{
public:
  enum class Way { Open, Hidden, Minimized };

  /** @brief What the person (or the administrator's rc) chose for every start. */
  enum class Chosen { Normal, Minimized, Tray };

  /** @brief What the choice depends on. */
  struct Facts
  {
    bool startedAtLogin = false;
    bool trayAvailable = false;
    bool firstStartOfThisBuild = false;
    bool needsThePerson = false; /**< First run, the database password, the identity. */
    Chosen chosen = Chosen::Normal;
  };

  [[nodiscard]] static Way choose( const Facts& facts ) noexcept;
};

#endif // MM_SMARTSTARTWINDOW_H
