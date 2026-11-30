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

#ifndef MM_STARTATLOGINRUNKEY_H
#define MM_STARTATLOGINRUNKEY_H

#include "StartAtLoginStoreInterface.h"

#include <QSettings>

#include <memory>

/**
 * @class StartAtLoginRunKey
 * @brief Windows: the value "BeeBEEP 6" in the user's Run key, read with what Task Manager says of it.
 *
 * **Deliberately through QSettings handed in**: native on Windows, a plain
 * file in a test, so all but the registry itself runs everywhere.
 * **Never the value "BeeBEEP"**: that one is BeeBEEP 5.x's.
 */
class StartAtLoginRunKey : public StartAtLoginStoreInterface
{
public:
  /**
   * @param run HKCU's ...\\CurrentVersion\\Run.
   * @param approved HKCU's ...\\Explorer\\StartupApproved\\Run, where Task Manager marks a value disabled.
   */
  StartAtLoginRunKey( std::unique_ptr<QSettings> run, std::unique_ptr<QSettings> approved );

  /** @brief The value's name: never the 5.x one. */
  static constexpr auto c_valueName = "BeeBEEP 6";

  [[nodiscard]] bool isOn() const override;
  [[nodiscard]] QString registeredExecutable() const override;
  [[nodiscard]] bool turnOn( const QString& executable ) override;
  [[nodiscard]] bool turnOff() override;

private:
  std::unique_ptr<QSettings> mp_run;
  std::unique_ptr<QSettings> mp_approved;
};

#endif // MM_STARTATLOGINRUNKEY_H
