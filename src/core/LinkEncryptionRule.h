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

#ifndef MM_LINKENCRYPTIONRULE_H
#define MM_LINKENCRYPTIONRULE_H

#include "BuildKind.h"
#include "ConnectionSocketConfig.h"

/**
 * @namespace LinkEncryptionRule
 * @brief The one rule on whether a normal link may ever be clear: never in a released BeeBEEP.
 *
 * Encryption is negotiated in the Hello, and a peer that did not ask for
 * it used to get a clear link: on it nothing after the identity proof is
 * authenticated. Every honest build asks; the door was open only to a bug,
 * a debug switch or a hostile fork. So **every link requires encryption**
 * (both configs default to Required), a Hello without the flag is refused
 * with EncryptionPolicyIncompatible, and the two flag bits stay on the wire
 * with that meaning reserved.
 *
 * **Release clamps, whatever the config says** (effective()): neither a
 * code bug nor a configuration can open a clear normal link in a released
 * build. **Deliberately lifted by one thing only, later**: the amateur-radio
 * mode, clear by law but signed, explicit and visible to the person -- its
 * own kind of link, never a value of this config. A Debug build keeps the
 * policy it is given, for tests and for reading a wire capture
 * (forClearLinksAllowed(), the Debug-only `clearLinksAllowed` parameter).
 */
namespace LinkEncryptionRule
{

/**
 * @brief The policy a link actually applies.
 * @param configured What its config says.
 * @param is_debug_build The build's kind; a parameter only so a Debug test runner can prove the Release clamp.
 * @return configured in a Debug build, Required in any other.
 */
[[nodiscard]] EncryptionPolicy effective( EncryptionPolicy configured, bool is_debug_build = BuildKind::c_isDebug ) noexcept;

/** @brief The configured policy for the Debug switch: Optional (a peer that wants a clear link gets one) when allowed, else Required. */
[[nodiscard]] EncryptionPolicy forClearLinksAllowed( bool allowed ) noexcept;

} // namespace LinkEncryptionRule

#endif // MM_LINKENCRYPTIONRULE_H
