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

#ifndef MM_SMARTWAITINGLINE_H
#define MM_SMARTWAITINGLINE_H

#include "WaitingLine.h"
#include "WaitingMessages.h"

/**
 * @brief Says in one line why a chat's own messages wait: one reason for all of them, and who.
 *
 * **One reason, not one per person**: the line is a sentence above the
 * composer, not a table. Our network down is every recipient's reason
 * at once and wins; then a key change the person has not confirmed, which
 * names only those recipients (their copies wait for the person, not the
 * network); "not visible to you" only when it is true of everyone
 * waited for, since a mixed group would be misread as all of them; any
 * other mix is "offline", what each of them is as far as the person can
 * act. A recipient reachable now (WaitingReason::Leaving) is not waited
 * for in the line's sense -- the copy is on its way -- so it is neither
 * named nor counted, and a chat whose recipients are all reachable has no
 * line. **The date only for one person**: "offline since 2 October" is a
 * fact about one contact; for several it would be whose?
 */
class SmartWaitingLine
{
public:
  /** How many recipients a line names before "and N others". */
  static constexpr int c_namedRecipientsMax = 2;

  /** @brief The line for waiting, as Core::waitingMessagesIn() answered it. */
  [[nodiscard]] static WaitingLine summarize( const WaitingMessages& waiting );
};

#endif // MM_SMARTWAITINGLINE_H
