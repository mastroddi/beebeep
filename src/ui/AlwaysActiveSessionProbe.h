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

#ifndef MM_ALWAYSACTIVESESSIONPROBE_H
#define MM_ALWAYSACTIVESESSIONPROBE_H

#include "SessionActivityProbe.h"

/**
 * @class AlwaysActiveSessionProbe
 * @brief The session of a platform with nothing to read: always on the screen.
 *
 * **Deliberately a probe, not a missing watcher**: SessionActivityWatcher
 * then exists everywhere, so the QML binds to `sessionActivity` and the C++
 * goes through whenActive() the same way on every platform, and each acts
 * at once here.
 */
class AlwaysActiveSessionProbe final : public SessionActivityProbe
{
  Q_OBJECT

public:
  using SessionActivityProbe::SessionActivityProbe;

  [[nodiscard]] bool isActive() const override { return true; }
  [[nodiscard]] QString reason() const override { return QString(); }
};

#endif // MM_ALWAYSACTIVESESSIONPROBE_H
