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

#ifndef MM_FILETRANSFERDESTINATION_H
#define MM_FILETRANSFERDESTINATION_H

#include <QLatin1StringView>
#include <QString>

/**
 * @namespace FileTransferDestination
 * @brief Picks a collision-free path for a received file, and names its partial beside it.
 *
 * A small, stateless namespace: a pure function taking already-known values (a folder and a desired file
 * name) rather than touching Core state or Settings itself, so the
 * collision-avoidance logic is trivially unit-testable without a real
 * filesystem layout or a whole Core instance.
 */
namespace FileTransferDestination
{

/**
 * @brief Returns an absolute path under folder_path for file_name that does not currently exist on disk, nor its partial.
 *
 * **A name whose partial is there is taken** (partialPathFor()): another
 * download is writing it, and that name is the one it ends as.
 *
 * If `folder_path/file_name` is already taken, tries `file_name (1).ext`,
 * `file_name (2).ext`, and so on -- the same browser-style suffixing a user
 * already expects from every other download in their life, chosen over the
 * legacy codebase's own timestamp-suffixed variant (`Bee::uniqueFilePath()`)
 * for exactly that familiarity. Bails out after a generous but bounded
 * number of attempts (never an unbounded loop against a hostile or
 * pathological directory) by falling back to a short random suffix, which
 * -- unlike every numbered attempt before it -- is not itself re-checked for
 * collision: at that point something is already very wrong with this
 * folder, and refusing to ever finish would be worse than one incorrect
 * fallback name.
 *
 * **The name is the peer's**: it goes through RemoteFileName::sanitized()
 * here too, and the path made is checked, canonical against canonical, to
 * lie right inside folder_path -- **deliberately refused, never "fixed"**,
 * when it does not: something got past the sanitizer, and saving it
 * elsewhere would be the attack.
 *
 * @param folder_path The destination folder, existing; not created by this function -- the caller (Core) already ensures it exists.
 * @param file_name The attachment's own original file name (FileTransferRecord::fileName), as the peer wrote it.
 * @return An absolute path that did not exist at the moment this function checked; empty when it would not be right inside folder_path.
 */
[[nodiscard]] QString uniquePath( const QString& folder_path, const QString& file_name );

/**
 * @brief What a download's partial ends in: "report.pdf" is written as "report.pdf.beepart" beside where it will be, renamed when verified.
 *
 * As a browser's ".crdownload" or ".part": the bytes are written once, on
 * the disk they stay on, and the person sees a download is under way.
 * **The one sign of a file this side made**: nothing is ever removed as a
 * partial unless its path ends in it (isPartialPath()).
 */
inline constexpr QLatin1StringView c_partialSuffix( ".beepart" );

/** @brief final_path's partial: final_path and c_partialSuffix. */
[[nodiscard]] QString partialPathFor( const QString& final_path );

/** @brief True when path ends in c_partialSuffix after a name of its own: a partial this side wrote, the only kind it removes. */
[[nodiscard]] bool isPartialPath( const QString& path );

/** @brief The file partial_path becomes when verified: partial_path less c_partialSuffix; empty when it is not a partial. */
[[nodiscard]] QString finalPathOf( const QString& partial_path );

} // namespace FileTransferDestination

#endif // MM_FILETRANSFERDESTINATION_H
