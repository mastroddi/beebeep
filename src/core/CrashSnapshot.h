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

#ifndef MM_CRASHSNAPSHOT_H
#define MM_CRASHSNAPSHOT_H

#include <QDateTime>
#include <QJsonObject>
#include <QString>

/**
 * @namespace CrashSnapshot
 * @brief The memory snapshot Windows wrote of a crashed run, where a beta's installer asked for one (LocalDumps).
 *
 * **It holds pieces of memory, so possibly of messages and keys**: it stays on the machine, and leaves only in the file Send makes, when the person ticks its box.
 *
 * **Nothing of ours runs at the crash**: the system writes the file from outside the process, and this only finds it afterwards. No LOCALAPPDATA, no installer's key or no such file all read the same, no snapshot.
 */
namespace CrashSnapshot
{

/**
 * @brief How long a snapshot, or a crash file that holds one, stays on the disk.
 *
 * **Deliberately a week**: a snapshot is the master secret and the keys in a plain file, in every backup of the
 * profile; the person meets the notice at the very next start, and a week covers a weekend and more.
 */
inline constexpr int c_keptDays = 7;

/** @brief Where the installer tells Windows to write them, for the person running now; empty where there is no LOCALAPPDATA. */
[[nodiscard]] QString folder();

/**
 * @brief The snapshot of the run a crash report tells of.
 *
 * **Told by the program and the process id of Windows' own record**, as Windows names the file. Written before that run started, it is an older run's with the same id.
 * @param report The report's content.
 * @return Its full path; empty when there is none.
 */
[[nodiscard]] QString fileOf( const QJsonObject& report );

/**
 * @brief Removes every snapshot of BeeBEEP in a folder written more than c_keptDays before now.
 *
 * **Paired with a report or not**: a snapshot no report points to (its marker lost, another process id) is the same
 * keys on the disk, and nobody else would ever remove it.
 * @param snapshot_folder The folder Windows writes them in (folder()); empty does nothing.
 * @param now The time to measure from: a snapshot last written more than c_keptDays before it is removed.
 * @return How many were removed.
 */
int sweep( const QString& snapshot_folder, const QDateTime& now );

} // namespace CrashSnapshot

#endif // MM_CRASHSNAPSHOT_H
