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

#ifndef MM_COMMITSTAMP_H
#define MM_COMMITSTAMP_H

#include <QString>

/**
 * @namespace CommitStamp
 * @brief The commit a binary names wherever it says which build it is: the log's first line, `--version`, the run marker.
 *
 * main() hands BEEBEEP_GIT_COMMIT and BEEBEEP_GIT_DIRTY to of() once (`core`
 * never includes Version.h), and every place that names the build shows that
 * one stamp. **Deliberately "+dirty" in the stamp itself**: a build made from
 * a tree with uncommitted changes holds code its commit does not, and a
 * support mail must not trace it to that commit.
 */
namespace CommitStamp
{

/**
 * @brief The stamp of a build: the full hash, followed by "+dirty" when the tree had uncommitted changes.
 * @param commit_hash The full hash, BEEBEEP_GIT_COMMIT; empty reads as "unknown".
 * @param dirty BEEBEEP_GIT_DIRTY: the tree had uncommitted changes when this binary was built.
 */
[[nodiscard]] QString of( const QString& commit_hash, bool dirty );

/** @brief The stamp with its hash cut to the length a person reads (7), "+dirty" kept; "unknown" stays whole. */
[[nodiscard]] QString shortened( const QString& stamp );

} // namespace CommitStamp

#endif // MM_COMMITSTAMP_H
