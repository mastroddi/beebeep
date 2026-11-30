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

#ifndef MM_UPDATEPOLICY_H
#define MM_UPDATEPOLICY_H

#include <QString>

/**
 * @struct UpdatePolicy
 * @brief The administrator's `[Updates]` in beebeep.rc: whether BeeBEEP checks for a newer version, and where.
 *
 * Read by RcPolicy::updatePolicy() from the rc file alone, never the
 * user's ini: an office that installs its own versions turns it off for
 * every user (`Check=off`), or points it at its own mirror (`Source=`).
 */
struct UpdatePolicy
{
  /** @brief The file read when the rc names no Source. */
  static constexpr char c_defaultSource[] = "https://www.beebeep.net/updates/latest.json";

  bool checks{ true };                                  /**< `Check=notify` (the default) or `Check=off`. */
  QString source{ QString::fromLatin1( c_defaultSource ) }; /**< `Source=`: the file's https URL; its signature is the same URL plus ".sig". */
};

#endif // MM_UPDATEPOLICY_H
