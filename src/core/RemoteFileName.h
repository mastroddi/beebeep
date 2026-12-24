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

#ifndef MM_REMOTEFILENAME_H
#define MM_REMOTEFILENAME_H

#include <QString>

/**
 * @namespace RemoteFileName
 * @brief Makes a file name a peer chose into one that can only ever name a file inside the folder it is saved in.
 *
 * A received attachment's name is the sender's to write, and a hostile one
 * writes `../../.bashrc`, `C:\Users\x\Startup\a.lnk`, `\\host\share\a` or
 * `CON`. sanitized() keeps the name a person reads, as far as it is a
 * file's name on any system:
 * * **the last component only**, whatever the platform: a name never selects
 *   a folder. Split on `/`, and on the backslash where it is a Windows path
 *   (a drive, a root, a share, one going through `..`); a backslash inside a
 *   name, which Linux and macOS allow, becomes '_' as the other signs do, so
 *   `back\slash.txt` is never cut to `slash.txt`;
 * * **every control, line or paragraph separator and format character**
 *   (Unicode's Cc, Zl, Zp, Cf: C0 and C1, U+2028, U+2029, U+FEFF, the
 *   zero-width spaces, the bidirectional controls), a surrogate pair whole,
 *   becomes one '_': it makes the name shown differ from the name saved --
 *   Qt draws nothing after U+009C, so "invoice.pdf" U+009C "x.rdp" reads
 *   "invoice.pdf", and "invoice" U+202E "fdp.exe" reads "invoiceexe.pdf" --
 *   ZWNJ and ZWJ excepted (words and emoji need them, and they hide nothing);
 * * `:` `*` `?` `<` `>` `|` and the double quote become '_': a drive ("C:"),
 *   an alternate data stream ("a.txt:x"), wildcards;
 * * **trailing dots and spaces go**: Windows drops them, so ".. " would be
 *   "..";
 * * **a Windows device name** (CON, NUL, COM1, "con.txt" too: the base
 *   before the first dot) gets a leading '_';
 * * **nothing left, or only dots**: "file";
 * * **a name ending in ".beepart"**, in any case, has that dot become '_'
 *   ("report.beepart" is "report_beepart"), last of all, after the cut: the
 *   kept file would otherwise look like a download's partial
 *   (FileTransferDestination::c_partialSuffix), and the one sign that a
 *   file may be removed would take a file the person keeps;
 * * **at most c_maxCharacters, and at most c_maxUtf8Bytes**, the base cut
 *   before the extension and never inside a character, so a name never
 *   fails at the file system's own limit -- 255 bytes on ext4, btrfs, xfs,
 *   where 100 CJK characters are already 300 -- with room left for the
 *   " (n)" FileTransferDestination::uniquePath() may add and the
 *   ".beepart" the download is written under.
 *
 * **On every platform, deliberately** (5.x did part of it on Windows only):
 * a file received on Linux may be copied to a Windows share, and a name
 * that is safe on every receiver is the same name on every receiver.
 * Applied where a received attachment becomes this side's message (both the
 * native and the BeeBEEP 5 road arrive there), and again by
 * FileTransferDestination::uniquePath(), which also checks the path it
 * makes stays inside its folder.
 */
namespace RemoteFileName
{

/** @brief The longest name kept, in UTF-16 units: well under every file system's 255. */
inline constexpr int c_maxCharacters = 200;

/**
 * @brief The longest name kept, in UTF-8 bytes: 255, the Linux file systems' limit, less the longest suffix
 * FileTransferDestination::uniquePath() adds to a name already taken (" (" + 8 hex digits + ")", 11 bytes), less the
 * partial's FileTransferDestination::c_partialSuffix (8 bytes) the download is written under, less 4 to spare.
 */
inline constexpr int c_maxUtf8Bytes = 232;

/** @brief What a name with nothing usable becomes. */
inline constexpr char c_fallbackName[] = "file";

/** @brief remote_file_name made safe as one file's name (see the namespace); never empty. */
[[nodiscard]] QString sanitized( const QString& remote_file_name );

/**
 * @brief file_name as it is shown: every character not drawn as itself (sanitized()'s Cc, Zl, Zp, Cf, ZWNJ and ZWJ kept) made '_', nothing else changed.
 *
 * For a name already stored -- by a build before a character joined the
 * rule, or on disk -- so what is shown is never what that character hides;
 * the stored name and the file keep theirs. **Deliberately not the path and
 * Windows characters** (`<` `>` `:` and the like): drawn as they are, a name
 * holding them is shown as written.
 */
[[nodiscard]] QString shownName( const QString& file_name );

} // namespace RemoteFileName

#endif // MM_REMOTEFILENAME_H
