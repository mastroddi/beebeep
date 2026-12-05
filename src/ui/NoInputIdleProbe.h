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

#ifndef MM_NOINPUTIDLEPROBE_H
#define MM_NOINPUTIDLEPROBE_H

#include "InputIdleProbe.h"

/**
 * @class NoInputIdleProbe
 * @brief The input of a platform with nothing to read: never idle by itself.
 *
 * A locked or away session still makes Away through the session's own
 * probe (IdleWatcher::setSessionActive()), where the platform has one.
 */
class NoInputIdleProbe final : public InputIdleProbe
{
  Q_OBJECT

public:
  using InputIdleProbe::InputIdleProbe;

  [[nodiscard]] bool isIdle() const override { return false; }
  void watch( qint64 ) override {}
  void noteInput() override {}
};

#endif // MM_NOINPUTIDLEPROBE_H
