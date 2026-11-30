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


#ifndef MM_WINDOWSUSERSID_H
#define MM_WINDOWSUSERSID_H

#include <QString>

/**
 * @namespace WindowsUserSid
 * @brief Windows: this process's user as an SID string, for a security descriptor that names it.
 */
namespace WindowsUserSid
{

/** @brief The SID of the process token's user ("S-1-5-21-..."); empty when Windows does not say. */
[[nodiscard]] QString current();

} // namespace WindowsUserSid

#endif // MM_WINDOWSUSERSID_H
