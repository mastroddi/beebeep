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

#ifndef MM_SMARTMESHROUTE_H
#define MM_SMARTMESHROUTE_H

#include "CompactFragmentPayload.h"
#include "CompactMeshRouter.h"
#include "CompactSealedPayload.h"
#include "CompactTextPayload.h"

#include <QtGlobal>

/**
 * @class SmartMeshRoute
 * @brief Chooses whether a private text to a contact goes the ordinary way or in the compact form over the Bluetooth mesh.
 *
 * A link (LAN or a Bluetooth Message link, the user Online) or a relay
 * carries the whole message: the ordinary way, the compact form never.
 * With neither, a contact near at one hop (a Nearby claim) is dialed
 * first -- a link would carry everything the mesh cannot -- and gets the
 * compact form when that dial ends without a link; a contact heard over
 * the mesh (a Mesh claim) gets it at once. A contact with no claim at all
 * is left to the ordinary way, whose outbox waits for a link (or for a
 * claim, which asks again).
 *
 * What the mesh carries is a plain private text with a compact id, at
 * most c_maxTextBytes of UTF-8 -- the pieces a mesh message may take,
 * less the sealed envelope and the text's own header. A longer text, a
 * file, a poll, an edit is never cut to fit: it waits for a link.
 *
 * **Pure**: the caller states the facts.
 */
class SmartMeshRoute
{
public:
  /** @brief The most UTF-8 bytes of a text the mesh carries (1362): 8 packets of at most 181 bytes, each 176 of the envelope after its 5-byte fragment header, less 46 of envelope and text header. */
  static constexpr qsizetype c_maxTextBytes = ( CompactMeshRouter::c_maxEnvelopeSize - CompactFragmentPayload::c_overhead ) * CompactMeshRouter::c_maxPieces
                                              - CompactSealedPayload::c_overhead - 1 - CompactTextPayload::c_overhead;

  /** @brief Which way a contact's waiting texts go. */
  enum class Way
  {
    Ordinary,  // a link, a relay, or the outbox's wait for one
    DialFirst, // near at one hop: the ordinary way's dial, the compact form only if it fails
    Mesh       // the compact form, now
  };

  /** @brief What is true of the recipient now. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Recipient
  {
    bool hasLinkOrRelay{ false };    // Online, or a relay hop announced
    bool hasMeshClaim{ false };      // heard over the mesh
    bool hasNearbyClaim{ false };    // heard near at one hop
    bool nearbyDialFailed{ false };  // the dial asked for them just ended without a link
  };

  /** @brief What is true of one message. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Text
  {
    bool isPrivateToRecipient{ false }; // their private chat, written here, them its only recipient
    bool isPlainText{ false };          // no attachment, poll, invitation, system line; not deleted
    bool hasCompactId{ false };
    qsizetype utf8Bytes{ 0 };
  };

  /** @brief The way for a recipient's waiting texts. */
  [[nodiscard]] static Way choose( const Recipient& recipient ) noexcept;

  /** @brief Whether the compact form can carry text at all, whichever the way. */
  [[nodiscard]] static bool carries( const Text& text ) noexcept;
};

#endif // MM_SMARTMESHROUTE_H
