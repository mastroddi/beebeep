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

#ifndef MM_CRASHPLATFORMFACTS_H
#define MM_CRASHPLATFORMFACTS_H

#include <QDateTime>
#include <QJsonObject>

/**
 * @namespace CrashPlatformFacts
 * @brief What the operating system itself recorded about a run that did not end, for its crash report.
 */
namespace CrashPlatformFacts
{

/**
 * @brief The system's own record of this program's end since started_at.
 *
 * **One function, one place**: a platform with a record to read fills it here, and the report carries the object as it is.
 * @param started_at When the run started; invalid when its marker could not be read.
 * @return The facts as a JSON object; empty where the system keeps no such record or none is read yet.
 */
[[nodiscard]] QJsonObject since( const QDateTime& started_at );

} // namespace CrashPlatformFacts

#endif // MM_CRASHPLATFORMFACTS_H
