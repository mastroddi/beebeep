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

#ifndef MM_LEGACYRCKEY_H
#define MM_LEGACYRCKEY_H

/**
 * @struct LegacyRcKey
 * @brief One key a 5.x client read from its beebeep.rc, and what this version makes of it.
 *
 * The 5.x rc held its own `[BeeBEEP]` keys and could overrule any of the
 * user's settings, section by section ([Gui], [Chat], ...). Each is used
 * (translated into a key of RcKeys), not used (BeeBEEP has a counterpart
 * the rc cannot set yet) or has no meaning here (ports, ciphers, the old
 * window's look).
 */
struct LegacyRcKey
{
  /** @brief What this version makes of the key. */
  enum class Verdict
  {
    Used,      /**< Read and translated: `translation` says into what. */
    NotUsed,   /**< BeeBEEP has a counterpart; the rc cannot set it yet. */
    NoMeaning  /**< Nothing here it could set. */
  };

  /** @brief How a used key's value becomes this version's; None for every other. */
  enum class Translation
  {
    None,
    HostsAnnounceOnlyToListed,     /**< `[HostsFile] AnnounceOnlyToListed`, the same boolean. */
    HostsAcceptOnlyFromListed,     /**< `[HostsFile] AcceptOnlyFromListed`, the same boolean. */
    DataFolderPath,                /**< `[DataFolder] Path`, the same path. */
    DataFolderAppendAccount,       /**< True: "/{account}" appended to that path. */
    CirclesNames,                  /**< `[Circles] Names`, the workgroups, where the filter is on. */
    CirclesFilter,                 /**< The workgroups' filter: false is `[Circles] Names` with none. */
    UpdatesCheck,                  /**< `[Updates] Check`: false is `off`, true `notify`. */
    FileTransferAllowedExtensions, /**< `[FileTransfer] AllowedExtensions`, the same list. */
    PresenceAwayOn,                /**< `[Presence] AwayAfterMinutes`: false is 0, true the timeout (5.x's 10 without one). */
    PresenceAwayTimeout            /**< The minutes of `[Presence] AwayAfterMinutes`, with the switch on. */
  };

  const char* section;      /**< The 5.x section, as written. */
  const char* key;          /**< The 5.x key, as written. */
  Verdict verdict;          /**< What this version makes of it. */
  Translation translation;  /**< How, for a used key. */
  const char* defaultValue; /**< What a 5.x client wrote for it when nobody chose, as text; nullptr when it hung on the platform. */
};

#endif // MM_LEGACYRCKEY_H
