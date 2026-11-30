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

#ifndef MM_PRESETSESSIONPROBE_H
#define MM_PRESETSESSIONPROBE_H

#include "SessionActivityProbe.h"

#include <QTimer>

/**
 * @class PresetSessionProbe
 * @brief A session locked from the start for a set time, then active: `BEEBEEP_SESSION_INACTIVE_MSECS`, Debug builds only.
 *
 * What the multi-instance tests start a window under to see a start
 * while locked: the window's load waits, Core runs, the window comes at
 * the return. **Deliberately Debug only**: a released build always reads
 * the session's real state.
 */
class PresetSessionProbe final : public SessionActivityProbe
{
  Q_OBJECT

public:
  /**
   * @param inactive_msecs How long from now the session counts as locked.
   * @param parent Owner; null for a parentless object.
   */
  explicit PresetSessionProbe( int inactive_msecs, QObject* parent = nullptr );

  [[nodiscard]] bool isActive() const override { return m_active; }
  [[nodiscard]] QString reason() const override { return m_active ? QStringLiteral( "presetActive" ) : QStringLiteral( "presetInactive" ); }

private:
  QTimer m_returnTimer;
  bool m_active{ false };
};

#endif // MM_PRESETSESSIONPROBE_H
