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

#ifndef MM_RCPARAMETERLAYER_H
#define MM_RCPARAMETERLAYER_H

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

/**
 * @struct RcParameterLayer
 * @brief The order in which the start applies the named parameters of the command line (--param) and of beebeep.rc, and which ones the rc locks.
 *
 * Precedence: default, beebeep6.ini, --param, set_parameter at run time --
 * **then the rc on top**: a name the rc sets is the installation's, applied
 * after the command line and locked against set_parameter. **A release
 * build refuses a --param on a name the rc sets**, and says so; **a
 * development build applies it after the rc** -- a measurement may need
 * another number than the office's -- and says that too. The lock holds in
 * both: set_parameter never changes an rc name.
 */
struct RcParameterLayer
{
  QList<QPair<QString, QString>> toApply; /**< (name, value) in the order to apply. */
  QStringList locked;                     /**< The names the rc sets. */
  QStringList warnings;                   /**< One line per --param refused, overriding, or malformed. */

  /**
   * @brief The plan for one start.
   * @param rc_parameters The rc's (name, value), RcPolicy::namedParameters().
   * @param command_line Each --param as written, "name=value".
   * @param development_build Whether a --param may override an rc name.
   */
  [[nodiscard]] static RcParameterLayer plan( const QList<QPair<QString, QString>>& rc_parameters, const QStringList& command_line, bool development_build );
};

#endif // MM_RCPARAMETERLAYER_H
