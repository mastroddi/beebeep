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


#ifndef MM_COMPACTENVELOPEKIND_H
#define MM_COMPACTENVELOPEKIND_H

#include <QByteArray>
#include <QtGlobal>

/**
 * @enum CompactEnvelopeKind
 * @brief How a compact packet is protected -- the byte after its version, on every narrow link.
 *
 * A compact packet is an envelope around a content (CompactContentKind):
 * the envelope says how it is protected, the content what it is, and the
 * two grow apart. **Explicit values, append-only**, a trailing sentinel to
 * range-check untrusted input; 0 is never a kind, so a zeroed buffer reads
 * as nothing.
 *
 * **The byte's ranges, fixed from 6.0.0** -- what a relay does with a kind
 * it does not know (CompactMeshRouter):
 * * 0x01-0x3F: the kinds below, append-only; an unknown one is carried
 *   and stored for links that come later.
 * * 0x40-0x7F: **ephemeral** (isEphemeralCompactEnvelopeKind()): relayed,
 *   never stored nor pushed to a later link -- live content that is
 *   worthless a minute on. One space shared by every later use (live
 *   voice, an alert's updates), append-only like the rest. **A Fragment is
 *   never ephemeral**: a relay cannot see inside a piece, so a longer
 *   ephemeral kind brings its own fragment kind inside this range.
 * * 0x50-0x5F, inside it: **public ephemeral**
 *   (isPublicEphemeralCompactEnvelopeKind()), reserved from 6.0.0 for what
 *   strangers will say to each other later, no kind defined yet: a relay
 *   treats any of them as the square's -- the Public class and share, the
 *   beep's hop limit, judged fresh at Public's offsets (its first 103
 *   bytes Public's layout, a shorter one malformed), never stored.
 * * 0x60-0x7F, inside it: **urgent** (isUrgentCompactEnvelopeKind()):
 *   ephemeral and served first by a relay, within the same caps.
 * * 0x80-0xFF: carried and stored as any unknown kind.
 */
enum class CompactEnvelopeKind : quint8 {
  Sealed = 1,               /**< AES-256-GCM to one person; the content's kind is hidden too (CompactSealedPayload). */
  Signed = 2,               /**< Ed25519 in clear, with short ids and a callsign (CompactSignedPayload). */
  Tagged = 3,               /**< Clear content, a truncated MAC per recipient (CompactTaggedPayload). */
  Fragment = 4,             /**< A piece of a longer envelope (CompactFragmentPayload). */
  LinkPresence = 5,         /**< A central's presence on the link it keeps, in a link-local frame only (CompactLinkPresencePayload). */
  Public = 6,               /**< To whoever hears it, signed by the key it carries whole (CompactPublicPayload): a person's beep, a venue's announcement. */
  LinkSquareHave = 7,       /**< The keys of the square's BEEPs a node holds, said to a neighbour at link-up, in a link-local frame only (CompactSquareHavePayload). */
  NumCompactEnvelopeKinds,  /**< Sentinel one past the last real kind of the first range; never itself a kind. */

  // The urgent range, 0x60-0x7F: ephemeral, served first by every relay, never stored.
  PublicUrgent = 0x60,      /**< A call for help: Public's layout, in the urgent range (CompactPublicPayload). */
  NumUrgentCompactEnvelopeKinds /**< Sentinel one past the last real urgent kind; never itself a kind. */
};

/** @brief True for a byte naming a kind this build knows: refuses 0, and anything from either range's sentinel up to the next range. */
[[nodiscard]] constexpr bool isValidCompactEnvelopeKind( quint8 value ) noexcept
{
  return ( value >= 1 && value < static_cast<quint8>( CompactEnvelopeKind::NumCompactEnvelopeKinds ) )
         || ( value >= static_cast<quint8>( CompactEnvelopeKind::PublicUrgent ) && value < static_cast<quint8>( CompactEnvelopeKind::NumUrgentCompactEnvelopeKinds ) );
}

static_assert( static_cast<quint8>( CompactEnvelopeKind::NumCompactEnvelopeKinds ) <= 0x40, "the first range ends where the ephemeral one begins" );
static_assert( static_cast<quint8>( CompactEnvelopeKind::NumUrgentCompactEnvelopeKinds ) <= 0x80, "the urgent range ends at 0x7F" );

/** @brief The first and last ephemeral kind byte: relayed, never stored. */
inline constexpr quint8 c_firstEphemeralCompactEnvelopeKind = 0x40;
inline constexpr quint8 c_lastEphemeralCompactEnvelopeKind = 0x7F;

/** @brief The public ephemeral range, 0x50-0x5F: the square's, whatever a later build puts there. */
inline constexpr quint8 c_firstPublicEphemeralCompactEnvelopeKind = 0x50;
inline constexpr quint8 c_lastPublicEphemeralCompactEnvelopeKind = 0x5F;

/** @brief The first urgent kind byte: from it to the last ephemeral one, served first. */
inline constexpr quint8 c_firstUrgentCompactEnvelopeKind = 0x60;

/** @brief True for a kind byte a relay carries on but never stores: 0x40-0x7F, known to this build or not. */
[[nodiscard]] constexpr bool isEphemeralCompactEnvelopeKind( quint8 value ) noexcept
{
  return value >= c_firstEphemeralCompactEnvelopeKind && value <= c_lastEphemeralCompactEnvelopeKind;
}

/** @brief True for a kind byte of the public ephemeral range, 0x50-0x5F: relayed as the square's, never stored. */
[[nodiscard]] constexpr bool isPublicEphemeralCompactEnvelopeKind( quint8 value ) noexcept
{
  return value >= c_firstPublicEphemeralCompactEnvelopeKind && value <= c_lastPublicEphemeralCompactEnvelopeKind;
}

/** @brief True for an ephemeral kind byte a relay serves before the others: 0x60-0x7F. */
[[nodiscard]] constexpr bool isUrgentCompactEnvelopeKind( quint8 value ) noexcept
{
  return value >= c_firstUrgentCompactEnvelopeKind && value <= c_lastEphemeralCompactEnvelopeKind;
}

/** @brief The raw kind byte of a packet, 0 when it has none: for the ranges above, whatever the build knows. */
[[nodiscard]] inline quint8 compactEnvelopeKindByteOf( const QByteArray& packet ) noexcept
{
  return packet.size() >= 2 ? static_cast<quint8>( packet.at( 1 ) ) : 0;
}

/**
 * @brief Reads the envelope kind of a whole packet, without decoding it, to pick the class that does.
 * @param packet The packet as the link carried it (untrusted).
 * @param ok Set to true only when the packet holds a kind byte and isValidCompactEnvelopeKind() accepts it.
 * @return The kind; meaningless when ok is false.
 */
[[nodiscard]] inline CompactEnvelopeKind compactEnvelopeKindOf( const QByteArray& packet, bool* ok ) noexcept
{
  const quint8 value = compactEnvelopeKindByteOf( packet );
  if( ok != nullptr )
    *ok = isValidCompactEnvelopeKind( value );
  return static_cast<CompactEnvelopeKind>( value );
}

#endif // MM_COMPACTENVELOPEKIND_H
