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

#ifndef MM_STARTATLOGINDESKTOPFILE_H
#define MM_STARTATLOGINDESKTOPFILE_H

#include "StartAtLoginStoreInterface.h"

/**
 * @class StartAtLoginDesktopFile
 * @brief Linux: the XDG Autostart entry, ~/.config/autostart/beebeep.desktop.
 */
class StartAtLoginDesktopFile : public StartAtLoginStoreInterface
{
public:
  /** @param file_path The entry; defaultPath() unless a test names its own. */
  explicit StartAtLoginDesktopFile( const QString& file_path = defaultPath() );

  /** @brief beebeep.desktop in the user's autostart folder, under $XDG_CONFIG_HOME. */
  [[nodiscard]] static QString defaultPath();

  [[nodiscard]] bool isOn() const override;
  [[nodiscard]] QString registeredExecutable() const override;
  [[nodiscard]] bool turnOn( const QString& executable ) override;
  [[nodiscard]] bool turnOff() override;

private:
  QString m_filePath;
};

#endif // MM_STARTATLOGINDESKTOPFILE_H
