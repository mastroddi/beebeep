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


#ifndef MM_WINDOWSACCESSJUDGE_H
#define MM_WINDOWSACCESSJUDGE_H

#include <QString>

/**
 * @namespace WindowsAccessJudge
 * @brief Windows: whether a file or folder's owner and access list leave it to this user alone, judged from the descriptor's SDDL text.
 *
 * **Ours** is an owner that is this user or the computer's own accounts:
 * SYSTEM, the Administrators group, TrustedInstaller. A folder made while
 * elevated is owned by Administrators, and an administrator can take any
 * folder anyway: no stranger's. Any other account or group is not ours.
 *
 * **Only ours** is an owner that is ours and a list in which no entry
 * allows a write -- data, append, extended attributes, attributes (enough
 * to make a reparse point), delete, delete a child, the list, the owner,
 * GENERIC_WRITE, GENERIC_ALL, MAXIMUM_ALLOWED -- to anyone else than this
 * user, SYSTEM, Administrators, TrustedInstaller and OWNER RIGHTS. **An
 * allow-list, deliberately**: any account not named fails, whoever it is.
 * A missing or null list is everyone's. An entry for the children only
 * (inherit-only) does not apply to the object and is skipped: each child
 * is judged on its own list. **Deny entries are never trusted** to cancel
 * an allow: skipped, so the answer can only be stricter than Windows'.
 *
 * **Deliberately every entry judged on its own list, never relaxed by a
 * folder above nobody else can enter**, as Linux does: Windows gives every
 * account "Bypass traverse checking" (SeChangeNotifyPrivilege) by default,
 * so an entry another account may write is reachable by its full path
 * through folders that account cannot list.
 *
 * Pure: the caller reads the descriptor (owner and DACL) and passes its
 * text, so a test builds any descriptor, another account's included.
 */
namespace WindowsAccessJudge
{

/** @brief Whether owner_sid ("S-1-...") is user_sid or one of the computer's own accounts. */
[[nodiscard]] bool isOurOwner( const QString& owner_sid, const QString& user_sid );

/**
 * @brief Whether the descriptor leaves the object to user_sid alone: an owner that is ours, and nobody else allowed to write.
 * @param descriptor_sddl The owner and the DACL in SDDL ("O:...D:..."); false when it does not parse or holds no owner.
 * @param user_sid This process's user ("S-1-5-21-...").
 */
[[nodiscard]] bool isOnlyOurs( const QString& descriptor_sddl, const QString& user_sid );

} // namespace WindowsAccessJudge

#endif // MM_WINDOWSACCESSJUDGE_H
