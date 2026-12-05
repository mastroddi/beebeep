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

#ifndef MM_OPENFILELIMIT_H
#define MM_OPENFILELIMIT_H

/**
 * @namespace OpenFileLimit
 * @brief The process's limit on open files: raised once at start, and what it allows of identified links.
 *
 * Every link is a socket, and a socket is a file: past the soft limit the
 * process can open no database, no attachment, no log. macOS starts an app
 * from the Finder or at login at 256 under an unlimited hard limit, raised
 * here to 10240; Linux desktops at 1024 or more, a systemd service at 1024
 * under a hard 524288. Windows has no such limit on sockets.
 */
namespace OpenFileLimit
{

/** @brief The most identified links automatic sizing ever gives, whatever the limit. */
constexpr int c_maxAutomaticLinks = 1024;

/** @brief Identified links when the limit is unknown (Windows): c_maxAutomaticLinks. */
constexpr int c_linksWithoutALimit = c_maxAutomaticLinks;

/**
 * @brief Raises the soft limit on open files toward the hard one, logged once; nothing on Windows.
 *
 * On macOS to at most OPEN_MAX (10240): setrlimit() refuses more there,
 * whatever the hard limit says. A refusal is logged and the limit kept.
 * @return The soft limit in force afterwards; -1 where there is none (Windows) or it cannot be read.
 */
int raiseSoftLimit();

/**
 * @brief The open files the process may hold now: the soft limit, on macOS at most `kern.maxfilesperproc`; -1 where there is none (Windows) or it cannot be read.
 *
 * **macOS's kernel has the last word**: a soft limit above
 * `kern.maxfilesperproc` (61440 on a Mac mini) is never reached.
 */
[[nodiscard]] int softLimit() noexcept;

/**
 * @brief Identified links a soft limit allows: a quarter of it, at most c_maxAutomaticLinks.
 *
 * **Deliberately a quarter**: the other three quarters are the databases,
 * the attachments, the logs, the plugins' pipes and the sockets still
 * handshaking. 1024 links on a Mac once raised (10240 open files), 64
 * on one whose raise was refused (256).
 * @param soft_limit As softLimit() gives it; -1 for none.
 */
[[nodiscard]] constexpr int automaticMaxIdentifiedLinks( int soft_limit ) noexcept
{
  if( soft_limit < 0 )
    return c_linksWithoutALimit;
  const int quarter = soft_limit / 4;
  return quarter < 1 ? 1 : ( quarter > c_maxAutomaticLinks ? c_maxAutomaticLinks : quarter );
}

} // namespace OpenFileLimit

#endif // MM_OPENFILELIMIT_H
