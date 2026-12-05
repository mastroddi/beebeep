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


#ifndef MM_SMARTIDENTITYJUDGE_H
#define MM_SMARTIDENTITYJUDGE_H

#include <QByteArray>
#include <QString>

/**
 * @class SmartIdentityJudge
 * @brief Decides what a link's proven static key means for the key pinned for its uuid.
 *
 * A direct link's handshake proves which static key the peer holds.
 * Core states the facts -- what is pinned, how it was trusted, what the
 * handshake proved, over which transport, whether another live link
 * already proves the pinned key, the auto-accept setting -- and carries
 * the verdict out at its existing call sites. **Decides, never acts**:
 * no Core, no user, no signal, so every row of the table is one line of
 * a test.
 *
 * | Pinned | Proven key | Other facts | Verdict |
 * |---|---|---|---|
 * | none | K | -- | FirstPin |
 * | K | K | -- | Proven |
 * | K (Verified) | K' | network | Rejected |
 * | K | K' | a live link proves K | Mismatch, **whatever the setting** |
 * | K | K' | Bluetooth | Mismatch, **whatever the setting** |
 * | K (Unverified) | K' | network, auto-accept on | ChangedAccepted |
 * | K (Unverified) | K' | network, auto-accept off | Mismatch |
 *
 * **Bluetooth verifies nothing**: a Bluetooth LE radio reaches through
 * walls for tens of metres and can be relayed, so a link over it proves
 * that a radio holding the key was near, not who holds it. Another key
 * over it always waits for the person (a recorded presence replayed near
 * this device would otherwise take a contact's pin unasked), and Core pins
 * every key Unverified whatever the transport: Verified is kept for a
 * check two people make together, which is not built.
 *
 * **The pin is never replaced while a live link proves it** (the fourth
 * row): without it, with auto-accept on, the last key to connect would
 * own the pin, and the real peer and whoever presents its uuid with
 * another key would take it from each other at every reconnect. With it
 * the first proven holder keeps the pin while it is online, the other
 * link is shown as the warning it is, and "Update key..." stays the
 * user's way out. The Rejected row stays above it: a key verified in
 * person has no acknowledgment path at all.
 */
class SmartIdentityJudge
{
public:
  /** @brief What Core does with the proven key. **Local-only, never serialized**, so no explicit values. */
  enum class Verdict
  {
    FirstPin,        /**< Nothing pinned yet: pin the proven key, Unverified (TOFU), over any transport. */
    Proven,          /**< The link proves the pinned key: nothing to pin. */
    Rejected,        /**< A different key over the network for a key verified in person: ignored, the warning shown. */
    ChangedAccepted, /**< A different key, accepted automatically: re-pinned, the Contact suspended. */
    Mismatch,        /**< A different key waiting for the user: the pin stays, the change is pending, the warning shown. */
    FirstPinToConfirm /**< A first key for someone known only as a 5.x user: pinned unconfirmed, whatever the setting; no native proof until the person confirms. */
  };

  /** @brief The facts Core states about one link's handshake. */
  struct Facts
  {
    QByteArray pinnedKey;                  /**< The key pinned for the uuid; empty when none is. */
    bool pinnedIsVerified{ false };        /**< Whether the pin was verified in person (User::Verified). */
    QByteArray provenKey;                  /**< The static key this link's handshake proved; never empty. */
    bool overBluetooth{ false };           /**< The link is a Bluetooth LE one: a radio near, never proof of who. */
    bool pinnedKeyProvenByLiveLink{ false }; /**< Another live direct link of the same uuid proves the pinned key right now. */
    bool autoAcceptKeyChanges{ true };     /**< Core::autoAcceptsE2EKeyChanges(). */
    bool knownAsLegacyUser{ false };       /**< The uuid is known here as a 5.x user (Core::isLegacyPeer()): anyone who knows its account and domain can present it. */
  };

  /**
   * @brief What Core does with an identity card handed over in an admin's signed snapshot. **Local-only, never serialized**, so no explicit values.
   *
   * | Pinned E2E | Pinned signing | Card | Verdict |
   * |---|---|---|---|
   * | any | any | keys not one identity's | Discarded |
   * | none | -- | any | Introduce |
   * | K | S | K, S | Consistent |
   * | K | none | K, its pair | AddsSigningKey |
   * | K | S | K, S' | Discarded |
   * | K (gossip alone) | -- | K' | ReportsKey |
   * | K (any other) | -- | K' | Discarded |
   *
   * **The pair first**: a card's E2E key must be its signing key's
   * conversion (Ed25519Utils::isIdentityPair()). The E2E key is public, so
   * without it anybody could hand over a card binding their own signing
   * key to someone else's uuid and E2E key; with it the signing key is
   * proved by arithmetic, and a missing one is added under any pin,
   * Verified included -- it is the verified key's own.
   *
   * **A different E2E key is a key report of source Introduced only over
   * a pin gossip alone gave**: an introduction is above gossip and below
   * a handshake, so it may take the place of anyone's word, through
   * Core::applyE2EIdentityUpdate()'s key-report flow -- replaced with
   * auto-accept on, pending with it off -- and a gossiping Mallory does
   * not beat an admin's card. **Never over anything more**: a pin a
   * handshake proved, one an admin introduced, one the person accepted or
   * verified is discarded, or an admin's card could hand a member's
   * messages to a key the admin made. A pin verified in person takes
   * nothing from a card but a newer name and color and the signing key
   * its own E2E key proves. A different signing key under the same E2E
   * key cannot be its pair.
   */
  enum class CardVerdict
  {
    Introduce,      /**< Nothing pinned for the uuid: pin both keys, introduced by the snapshot's signer. */
    Consistent,     /**< Both keys equal the pins: only a newer name and color apply. */
    AddsSigningKey, /**< The E2E key equals a pin with no signing key, and the card's keys are one identity's: its signing key is pinned, and a newer name and color apply. */
    ReportsKey,     /**< Another E2E key than a pin gossip alone gave: a key report of source Introduced. */
    Discarded       /**< Keys that are not one identity's, another key than a pin resting on more than gossip, or another signing key under the pinned E2E key: nothing applies, counted. */
  };

  /** @brief The facts Core states about one card: what is pinned for its uuid, and what the card carries. */
  struct CardFacts
  {
    QByteArray pinnedE2EKey;     /**< The E2E key pinned for the card's uuid; empty when none is (an unknown uuid, or a placeholder). */
    QByteArray pinnedSigningKey; /**< The signing key pinned for it; empty when none is. */
    bool pinnedIsVerified{ false }; /**< Whether the E2E pin was verified in person (User::Verified). */
    bool pinnedOnGossipAlone{ false }; /**< Whether only gossip ever spoke for the E2E pin (Core::isPinOnGossipAlone()). */
    QByteArray cardE2EKey;       /**< The card's E2E key. */
    QByteArray cardSigningKey;   /**< The card's signing key. */
    bool cardKeysArePair{ false }; /**< Ed25519Utils::isIdentityPair( cardE2EKey, cardSigningKey ). */
  };

  SmartIdentityJudge() = delete;

  /** @brief The verdict for one link's proven key -- see the class comment's table. */
  [[nodiscard]] static Verdict judge( const Facts& facts ) noexcept;

  /** @brief The verdict for one identity card -- see CardVerdict's table. */
  [[nodiscard]] static CardVerdict judgeCard( const CardFacts& facts ) noexcept;

  /** @brief True for the three verdicts where the proven key differs from the pinned one. */
  [[nodiscard]] static bool isDifferentKey( Verdict verdict ) noexcept;

  /** @brief A stable English name for verdict, for logs ("FirstPin", "Proven", "Rejected", "ChangedAccepted", "Mismatch"). */
  [[nodiscard]] static QString verdictName( Verdict verdict );
};

#endif // MM_SMARTIDENTITYJUDGE_H
