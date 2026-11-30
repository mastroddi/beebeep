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

#ifndef MM_STARTREFUSALTEXT_H
#define MM_STARTREFUSALTEXT_H

#include <QByteArray>
#include <QString>

/**
 * @class StartRefusalText
 * @brief What a refused start said, picked from the standard error it wrote: the text a person is shown when no terminal reads it.
 *
 * A start is refused on two paths, both on standard error: a plain line
 * before the log exists (`CoreBootstrap::handleImmediateOptions()`,
 * `resolveDataFolder()`, the single-instance guard), and a line of the log's
 * own shape after (`HH:mm:ss.zzz [ERROR] category: text`, `Log`'s handler).
 * Kept: every plain line, and the text of every ERROR or FATAL line, its time,
 * level and category taken off; left out: the log's WARN lines (a debug
 * console's warning is not why the start ended). **Deliberately the last
 * lines only**, at most max_lines: the refusal is the last thing written.
 */
class StartRefusalText
{
public:
  /** @brief How many lines a refusal shows at most. */
  static constexpr int c_maxLines = 12;

  /** @brief The refusal's text in captured (UTF-8, any line ending), empty when nothing there says why. */
  [[nodiscard]] static QString fromCapturedStderr( const QByteArray& captured, int max_lines = c_maxLines );
};

#endif // MM_STARTREFUSALTEXT_H
