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

#ifndef MM_WINDOWSFOREGROUNDPROBE_H
#define MM_WINDOWSFOREGROUNDPROBE_H

#include "ForegroundProbeInterface.h"

/**
 * @class WindowsForegroundProbe
 * @brief Windows only: the foreground window's process (GetForegroundWindow) compared with ours.
 *
 * **No foreground window at all is "not ours"**: Windows has none for a
 * moment while it switches, and while the screen is locked; a notification
 * shown once too often costs less than a ring nobody sees.
 */
class WindowsForegroundProbe : public ForegroundProbeInterface
{
public:
  [[nodiscard]] bool isForegroundOurs() override;
};

#endif // MM_WINDOWSFOREGROUNDPROBE_H
