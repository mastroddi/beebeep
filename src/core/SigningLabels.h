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


#ifndef MM_SIGNINGLABELS_H
#define MM_SIGNINGLABELS_H

/**
 * @brief Every label a SigningIdentity signature is made under, in this one file and nowhere else.
 *
 * sign() and verify() take a label as `const char (&)[N]` and sign
 * `label || NUL || bytes` (SigningIdentity): the label is never on the
 * wire, it keeps two kinds of signed bytes from ever being the same
 * string. **Append-only**: a label never changes once shipped -- a new
 * meaning is a new label with a new version suffix.
 */
namespace SigningLabels
{

/** The binding of a signing key to its owner's uuid and E2E key (IdentityBinding). */
inline constexpr char c_binding[] = "beebeep-binding-v1";

/** A reachability claim on the LAN (AnnouncePayload). */
inline constexpr char c_announce[] = "beebeep-announce-v1";

/** A withdrawal of that claim (ByePayload). */
inline constexpr char c_bye[] = "beebeep-bye-v1";
/** An Announce id's key saying whose it is, over the owner's uuid (AnnounceBindingPayload::proofOf()). */
inline constexpr char c_announceBinding[] = "beebeep-announce-binding-v1";

/** An identity card, signed by its owner (IdentityCardPayload). */
inline constexpr char c_identityCard[] = "beebeep-identity-card-v1";

/** One aspect of a group, signed by the admin who set it (GroupAspectSigning). */
inline constexpr char c_groupAspect[] = "beebeep-group-aspect-v1";

/** An admin telling a peer it is no longer a member of a group (GroupNotMemberPayload). */
inline constexpr char c_groupNotMember[] = "beebeep-group-not-member-v1";

/** An invitee's "I join group G", over the group, the invitation and the time (GroupInvitationAnswer). */
inline constexpr char c_groupJoin[] = "beebeep-group-join-v1";

/** A Signed compact packet on a narrow link, over its version, kind and every byte after the signature (CompactSignedPayload). */
inline constexpr char c_compact[] = "beebeep-compact-v1";

/** A Public compact packet, to whoever hears it, over its version, kind, carried key and every byte after the signature (CompactPublicPayload). */
inline constexpr char c_compactPublic[] = "beebeep-compact-public-v1";

/** BeeBEEP's announcer key authorising a venue: over the venue's public key, its name, the expiry and the serial (CompactAnnouncementPayload). */
inline constexpr char c_announcerAuthorisation[] = "beebeep-announcer-authorisation-v1";

} // namespace SigningLabels

#endif // MM_SIGNINGLABELS_H
