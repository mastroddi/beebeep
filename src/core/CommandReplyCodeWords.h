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



#ifndef MM_COMMANDREPLYCODEWORDS_H
#define MM_COMMANDREPLYCODEWORDS_H

#include "CommandReplyCode.h"

#include <QString>
#include <QStringList>

/**
 * @namespace CommandReplyCodeWords
 * @brief Each CommandReplyCode's word, e.g. "scopeTooLow", and the list `help` gives as `codes`.
 */
namespace CommandReplyCodeWords
{

/**
 * @brief The code's word; empty for NumCommandReplyCodes.
 *
 * **Deliberately one word for two tables**: UserNotFound and LocalUser
 * answer GroupRefusal's own words, "userNotFound" and "localUser" -- the
 * console's user commands and the group commands refuse an unknown user,
 * or the local user's own id, alike, so a client tests one word whichever
 * command it sent.
 */
[[nodiscard]] QString codeWord( CommandReplyCode code );

/** @brief Every code a reply may carry in this build: this table's words, then every GroupRefusal's (GroupRefusalWords), then every CircleRefusal's (CircleRefusalWords), in their enums' order -- `legacyPeer` only with the legacy bridge, `userNotFound` and `localUser` once each. */
[[nodiscard]] QStringList allCodeWords();

} // namespace CommandReplyCodeWords

#endif // MM_COMMANDREPLYCODEWORDS_H
