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

#ifndef MM_USER_H
#define MM_USER_H

#include "CoreTypes.h"
#include "NetworkAddress.h"
#include "PeerPresence.h"
#include "UserAvatar.h"
#include "UserPreferences.h"
#include "UserProfile.h"
#include "UserSystemInfo.h"
#include "UserRole.h"
#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QMetaType>
#include <QUuid>

#include <algorithm>
#include <utility>

/**
 * @class User
 * @brief Core representation of a peer in the BeeBEEP P2P network.
 *
 * Encapsulates unique identifiers (numeric ID and private network QUuid), profile metadata,
 * hardware/system info, network endpoint coordinates and roles/permissions.
 */
class User
{
public:
  /**
   * @enum Status
   * @brief Connection presence status.
   */
  enum Status { Offline = 0, Online  = 1 };

  /** @brief Default constructor for uninitialized user. */
  User() = default;

  /**
   * @brief Constructs a User with assigned numeric identifier and private network QUuid.
   * @param id The VNumber numeric user ID.
   * @param user_private_uuid The globally unique network UUID identifying this user across peers.
   */
  explicit User( VNumber id, const QUuid& user_private_uuid = QUuid() );

  // Unique Identifiers

  /** @brief Returns numeric identifier (VNumber). */
  [[nodiscard]] inline VNumber id() const noexcept;
  /** @brief Sets numeric identifier (VNumber). */
  inline void setId( VNumber id ) noexcept;

  /** @brief Returns global private network QUuid. */
  [[nodiscard]] inline const QUuid& privateUuid() const noexcept;
  /** @brief Sets global private network QUuid. */
  inline void setPrivateUuid( const QUuid& uuid ) noexcept;

  /**
   * @brief Checks if user is valid (non-invalid ID and non-null private UUID).
   */
  [[nodiscard]] inline bool isValid() const noexcept;

  /**
   * @brief Checks if this instance represents the local user (`ID_LOCAL_USER`).
   */
  [[nodiscard]] inline bool isLocal() const noexcept;

  // Core Aggregated Objects

  /** @brief Returns const reference to user profile. */
  [[nodiscard]] inline const UserProfile& profile() const noexcept;
  /** @brief Returns non-const reference to user profile. */
  inline UserProfile& profile() noexcept;
  /** @brief Sets user profile. */
  inline void setProfile( const UserProfile& profile );

  /** @brief Returns const reference to system metadata. */
  [[nodiscard]] inline const UserSystemInfo& systemInfo() const noexcept;
  /** @brief Returns non-const reference to system metadata. */
  inline UserSystemInfo& systemInfo() noexcept;
  /** @brief Sets system metadata. */
  inline void setSystemInfo( const UserSystemInfo& sys_info );

  /** @brief Returns const reference to this user's declared preferences (see UserPreferences). */
  [[nodiscard]] inline const UserPreferences& preferences() const noexcept;
  /** @brief Returns non-const reference to this user's declared preferences. */
  inline UserPreferences& preferences() noexcept;
  /** @brief Sets this user's declared preferences. */
  inline void setPreferences( const UserPreferences& preferences );

  /** @brief Returns const reference to this user's avatar (see UserAvatar). */
  [[nodiscard]] inline const UserAvatar& avatar() const noexcept;
  /** @brief Returns non-const reference to this user's avatar. */
  inline UserAvatar& avatar() noexcept;
  /** @brief Sets this user's avatar. */
  inline void setAvatar( const UserAvatar& avatar );

  // Connection & Status

  /** @brief Returns current online/offline status flag. */
  [[nodiscard]] inline int status() const noexcept;
  /** @brief Sets online/offline status flag. */
  inline void setStatus( int status ) noexcept;

  /** @brief The peer's presence status as shown here (Busy, In a call...): session-only, never in toJsonObject(), cleared with the last link. */
  [[nodiscard]] inline const PeerPresence& peerPresence() const noexcept;
  /** @brief Sets peerPresence(). */
  inline void setPeerPresence( const PeerPresence& presence ) noexcept;

  /** @brief Returns IP address and port endpoint. */
  [[nodiscard]] inline const NetworkAddress& networkAddress() const noexcept;
  /** @brief Sets IP address and port endpoint. */
  inline void setNetworkAddress( const NetworkAddress& addr );

  /** @brief Returns timestamp of last seen active connection. */
  [[nodiscard]] inline const QDateTime& lastConnection() const noexcept;
  /** @brief Sets timestamp of last seen active connection. */
  inline void setLastConnection( const QDateTime& dt );

  /**
   * @brief Returns the ActiveDayCalendar day this peer was last seen on; 0 if never stamped.
   *
   * **What Core::removeInactiveUsers() counts from, not
   * lastConnection()**: a date is only as good as the system clock that
   * wrote it, and a wrong one would get contacts removed.
   * lastConnection() stays what the UI shows as "last seen".
   */
  [[nodiscard]] inline int lastSeenActiveDay() const noexcept;
  /** @brief Sets the ActiveDayCalendar day this peer was last seen on -- always together with setLastConnection(). */
  inline void setLastSeenActiveDay( int active_day ) noexcept;

  // Visibility: what the inactive-user sweep left of this peer.

  /**
   * @brief Returns the ActiveDayCalendar day the inactive-user sweep hid this peer on; 0 while it is shown.
   *
   * **Hidden, never erased, when it left traces** (appearsInHistory(), a
   * group, a Contact, a block): a hidden peer stays in UserManager and in
   * the database, so every message keeps its name, colour and avatar,
   * and the lists leave it out. It is shown again, under the same id,
   * when it comes back.
   */
  [[nodiscard]] inline int hiddenSinceActiveDay() const noexcept;
  /** @brief Hides this peer since active_day, or shows it again with 0. */
  inline void setHiddenSinceActiveDay( int active_day ) noexcept;
  /** @brief Whether the inactive-user sweep hid this peer -- hiddenSinceActiveDay() above 0. */
  [[nodiscard]] inline bool isHidden() const noexcept;

  /**
   * @brief Whether a message from or to this peer was ever saved here: a message of theirs in any chat, or a copy of ours to them.
   *
   * What the inactive-user sweep reads to hide instead of erase, since the
   * sender of a stored message is inside its encrypted payload. **A row
   * saved before it existed reads true**: such a peer is hidden, never
   * erased, the side that loses nothing.
   */
  [[nodiscard]] inline bool appearsInHistory() const noexcept;
  /** @brief Marks this peer as appearing in the history -- see appearsInHistory(). */
  inline void setAppearsInHistory( bool value ) noexcept;

  /**
   * @brief The neighbour whose identity card made this row, the null uuid for a row made any other way.
   *
   * What the per-neighbour count of rows made from cards and the sweep of
   * those never met read. **Stored with the row**: the count would
   * otherwise start again at every restart, and a neighbour's limit with it.
   */
  [[nodiscard]] inline const QUuid& cardMintedBy() const noexcept;
  /** @brief Records the neighbour whose card made this row -- see cardMintedBy(). */
  inline void setCardMintedBy( const QUuid& neighbour_uuid ) noexcept;

  /**
   * @brief The highest replay counter of a sealed relay envelope accepted from this person (RelayReplayWindow); 0 when none.
   *
   * Kept with the row so that a restart refuses a replay too: every counter
   * at or below it is taken as seen. Only ever raised, **except by a new
   * pinned key** (setE2ePublicKey()): the counters belong to the key that
   * sealed them, and an origin that lost its settings with its clock behind
   * would otherwise be refused for ever under its new one.
   */
  [[nodiscard]] inline quint64 relayReplayHighest() const noexcept;
  /** @brief Records the highest replay counter accepted -- see relayReplayHighest(). */
  inline void setRelayReplayHighest( quint64 counter ) noexcept;
  /**
   * @brief The relayReplayHighest() of the keys this row's pin replaced, newest last: the SHA-256 of each key and its highest.
   *
   * At most c_relayReplayKeysRemembered; a key whose highest was 0 is not
   * kept. Written by setE2ePublicKey() alone.
   */
  [[nodiscard]] inline const QList<std::pair<QByteArray, quint64>>& relayReplayOfReplacedKeys() const noexcept;
  /** How many replaced keys relayReplayOfReplacedKeys() keeps: a pin going back and forth between a few. */
  static constexpr int c_relayReplayKeysRemembered = 4;

  // Relationship: what this peer is to the local user, as stored:
  // local-only, never on the wire, never told to the peer. Plain data
  // here; the rules for who may change it and when live in Core.

  /**
   * @enum Relationship
   * @brief What this peer is to the local user, as stored.
   *
   * **Deliberately not about the identity key**: whether e2ePublicKey() was
   * confirmed is trustLevel()'s, a separate axis. **Deliberately the stored
   * value only**: what the permissions read also depends on the network the
   * peer is seen on and on whether its key is proven, which Core works out.
   * Explicit numeric values since this is persisted.
   */
  enum Relationship { Discovered = 0, Contact = 1, NumRelationships };

  /** @brief Returns what this peer is to the local user, as stored. */
  [[nodiscard]] inline Relationship relationship() const noexcept;
  /** @brief Sets what this peer is to the local user -- see relationship(). */
  inline void setRelationship( Relationship relationship ) noexcept;

  /**
   * @enum RelationshipOrigin
   * @brief Who last decided relationship().
   *
   * **Deliberately kept for both values of relationship()**: `Discovered`
   * with `Manual` is a peer the user demoted by hand, which a private
   * network must never promote again; `Contact` with `PrivateNetwork` is a
   * promotion relationshipNetworkId() can take back when that network is
   * reclassified as public. Explicit numeric values since this is persisted.
   */
  enum RelationshipOrigin { Undecided = 0, PrivateNetwork = 1, Manual = 2, NumRelationshipOrigins };

  /** @brief Returns who last decided relationship(). */
  [[nodiscard]] inline RelationshipOrigin relationshipOrigin() const noexcept;
  /** @brief Sets who last decided relationship(). */
  inline void setRelationshipOrigin( RelationshipOrigin origin ) noexcept;

  /**
   * @brief Returns the private network that promoted this peer, when relationshipOrigin() is `PrivateNetwork`; empty otherwise.
   *
   * **Deliberately an opaque string**: how a network is fingerprinted
   * (gateway MAC on desktop, SSID/BSSID on mobile) belongs to the network
   * classification, not to User.
   */
  [[nodiscard]] inline const QString& relationshipNetworkId() const noexcept;

  /** @brief A Contact that network_id made, by being private, and that reverting the network's promotions turns back (Core::usersPromotedByNetwork()). */
  [[nodiscard]] inline bool isPromotedByNetwork( const QString& network_id ) const noexcept;
  /** @brief Sets relationshipNetworkId(). */
  inline void setRelationshipNetworkId( const QString& network_id );

  /**
   * @brief Whether this Contact's permissions are suspended because its pinned E2E key was replaced away from a private network.
   *
   * Key-change suspension. **Deliberately persisted**: kept only in
   * memory, an impostor whose fresh key was accepted would get the
   * Contact's permissions back at the next restart. relationship() itself
   * stays Contact; Core::effectiveRelationship() reads this. Set and
   * cleared by Core only.
   */
  [[nodiscard]] inline bool isContactSuspendedByKeyChange() const noexcept;
  /** @brief Sets isContactSuspendedByKeyChange(). */
  inline void setContactSuspendedByKeyChange( bool suspended ) noexcept;

  /**
   * @brief Returns whether this peer is a favorite: local-only, never synced, false by default.
   *
   * **Only orders the user list**: it grants no permission of its
   * own -- profile, gallery, automatic downloads and relaying follow
   * relationship() instead.
   */
  [[nodiscard]] inline bool isFavorite() const noexcept;
  /** @brief Sets whether this peer is a favorite -- see isFavorite()'s own doc comment. */
  inline void setFavorite( bool value ) noexcept;

  /**
   * @brief The contacts the local user chose to keep apart from this peer ("Keep both"): never suggested as the same person again.
   *
   * Kept in this peer's row, so it goes with it. Local, never on the wire.
   */
  [[nodiscard]] inline const QList<QUuid>& keptApartFrom() const noexcept;
  /** @brief Adds contact_uuid to keptApartFrom(), once. */
  inline void addKeptApartFrom( const QUuid& contact_uuid );

  // End-to-end identity -- e2ePublicKey() is the TOFU-pinned raw X25519
  // public key for this peer's QUuid, empty until one has ever been
  // pinned; trustLevel() is Unverified until Core promotes it: replacing
  // an anchor needs a source of equal or higher trust, and an in-person
  // Bluetooth match promotes silently. This class only holds the key and
  // its level: UserIdentityPayload/GossipEntry carry the key, and Core
  // makes the pin/replace decision.

  /** @brief Returns the TOFU-pinned raw X25519 E2E public key for this peer; empty if none pinned yet. */
  [[nodiscard]] inline const QByteArray& e2ePublicKey() const noexcept;
  /**
   * @brief Sets the pinned E2E public key -- callers decide whether replacing an existing one is allowed; this setter itself has no opinion.
   *
   * A replacement moves relayReplayHighest() to the key it belongs to: the
   * replaced key's highest is remembered (relayReplayOfReplacedKeys()), and
   * the new key starts from its own remembered highest, or 0 when it is new
   * here. **Deliberately remembered, never reset to 0 alone**: a pin that
   * went to another key and came back would otherwise accept again, once
   * each, every envelope the old key sealed -- a hop that kept them replays
   * a typing, a read, a vote.
   */
  void setE2ePublicKey( const QByteArray& key );

  /**
   * @brief Returns the Ed25519 signing public key pinned for this peer with e2ePublicKey(); empty if none pinned yet.
   *
   * **Follows e2ePublicKey()**: pinned only when a link proving
   * e2ePublicKey() brings a binding that verifies over this uuid and
   * that key, and cleared whenever e2ePublicKey() is replaced. A
   * signature under it is worth what that pin is worth
   * (trustLevel(), isContactSuspendedByKeyChange()).
   */
  [[nodiscard]] inline const QByteArray& signingPublicKey() const noexcept;
  /** @brief Sets the pinned signing public key -- Core decides when (see signingPublicKey()). */
  inline void setSigningPublicKey( const QByteArray& key );


  /**
   * @brief The uuid of the admin whose signed group snapshot introduced this peer's keys; null when they were not pinned that way.
   *
   * "Introduced by Fabio": above a key only gossip reported, below one a
   * handshake proved or one verified in person. **Only the direct signer**:
   * an introduction by someone we know only by introduction names that
   * someone. Set by Core::applyIdentityCard() when it pins the card's keys,
   * cleared by every other pin and when a handshake proves the same key
   * (the source moves up). Persisted, never on the wire.
   */
  [[nodiscard]] inline const QUuid& introducedBy() const noexcept;
  /** @brief Sets introducedBy() -- Core decides when. */
  inline void setIntroducedBy( const QUuid& introducer_uuid ) noexcept;

  /**
   * @brief This peer's own identity card as last received, IdentityCardPayload bytes; empty when none.
   *
   * Kept to be forwarded in the snapshots of the groups she is a member
   * of, never re-signed nor rebuilt: only its owner can sign it. Stored
   * only once verified with keys equal to both pins (Core). Persisted,
   * like the pins it matches.
   */
  [[nodiscard]] inline const QByteArray& identityCard() const noexcept;
  /** @brief Sets identityCard(). */
  inline void setIdentityCard( const QByteArray& card_bytes );

  /**
   * @enum TrustLevel
   * @brief How this installation came to trust e2ePublicKey() for this peer.
   *
   * Explicit numeric values since this is compared/persisted.
   */
  enum TrustLevel { Unverified = 0, Verified = 1 };

  /** @brief Returns how e2ePublicKey() came to be trusted. */
  [[nodiscard]] inline TrustLevel trustLevel() const noexcept;
  /** @brief Sets how e2ePublicKey() came to be trusted. */
  inline void setTrustLevel( TrustLevel level ) noexcept;

  /**
   * @brief Whether this peer reported an E2E key different from e2ePublicKey() that still waits for the user's confirmation.
   *
   * Manual mode only (Core::autoAcceptsE2EKeyChanges() off). **Deliberately
   * a persisted flag, not a timestamp comparison**: the peer only re-sends
   * its identity (and key) when asked with an older profile lastModified(),
   * and the full UserProfile it sends right after would update that
   * timestamp anyway -- so Core::onPeerConnected() asks with no timestamp
   * at all while this is true, and the change is reported again after a
   * restart. Set by Core::applyE2EIdentityUpdate(), cleared whenever a key
   * is pinned. Local-only, never on the wire.
   */
  [[nodiscard]] inline bool isE2eKeyChangePending() const noexcept;
  /** @brief Sets isE2eKeyChangePending(). */
  inline void setE2eKeyChangePending( bool pending ) noexcept;

  /**
   * @brief Whether the E2E key pinned for this peer replaced another one and the user has not confirmed it yet.
   *
   * Set when a key that existed is replaced without the user: accepted
   * automatically, by a handshake or a third peer's report. What the user
   * wrote waits meanwhile (Core::isHeldForKeyChange()): the new key may be
   * someone who guessed the uuid. **Deliberately never for a first key**,
   * which replaces nothing. Cleared by Core::confirmE2EKeyChange(), by an
   * acknowledged mismatch and by a key verified in person. Persisted, so a
   * restart keeps holding; local-only, never on the wire.
   */
  [[nodiscard]] inline bool isE2eKeyChangeUnconfirmed() const noexcept;
  /** @brief Sets isE2eKeyChangeUnconfirmed(). */
  inline void setE2eKeyChangeUnconfirmed( bool unconfirmed ) noexcept;

  /**
   * @brief When this identity first proved itself to us natively; invalid when it never did.
   *
   * Set once, by Core::noteNativeProof(), at the first of: a native
   * handshake over a direct link (LAN or Bluetooth) proving a static key for
   * this uuid -- the first pin included, a key that disagrees with the pin
   * excluded; a sealed relay envelope from this uuid that opens with its
   * key; an in-person verification (a key pinned as Verified).
   * **Deliberately not from gossip or an identity card**: they prove
   * nothing about who speaks. **About the identity, not the key**: a later
   * key change keeps it. A BeeBEEP 5 HELLO presenting this uuid is refused
   * once it is set (a 5.x HELLO carries no key). Local-only, never on the
   * wire.
   */
  [[nodiscard]] inline const QDateTime& nativeProofAt() const noexcept;
  /** @brief Sets nativeProofAt(). */
  inline void setNativeProofAt( const QDateTime& proof_at ) noexcept;

  /**
   * @brief The greatest stamp a Bluetooth IK message 1 from this person carried (BluetoothHelloStampGuard); 0 when none.
   *
   * Kept with the row, so a replayed message 1 is refused after a restart
   * too. Only ever raised. **Deliberately kept across a new pinned key**:
   * the stamp counts the dialer's installation, not its key, and a pin
   * going back to an old key must not make that key's sniffed dials
   * answerable again. Local-only, never on the wire.
   */
  [[nodiscard]] inline quint64 bluetoothHelloStamp() const noexcept;
  /** @brief Raises bluetoothHelloStamp() to stamp; a lower one leaves it. */
  inline void raiseBluetoothHelloStamp( quint64 stamp ) noexcept;

  /**
   * @brief The keys the person said are not this person's, newest last: a handshake proving one of them is refused.
   *
   * Filled by Core::refuseE2EKeyChange() ("Not <name>") for a 5.x
   * user's first key. **At most c_maxRefusedE2eKeys**, the oldest dropped:
   * a few are enough for an impostor who tries again, and the row stays
   * small. Local-only, never on the wire.
   */
  [[nodiscard]] inline const QList<QByteArray>& refusedE2eKeys() const noexcept;
  /** @brief Adds key to refusedE2eKeys(), once, dropping the oldest past the limit. */
  void addRefusedE2eKey( const QByteArray& key );
  /** @brief How many refused keys a row keeps. */
  static constexpr int c_maxRefusedE2eKeys = 4;

  /**
   * @brief When a first key the person must confirm was pinned (Core::isFirstKeyToConfirm()); invalid when none waits.
   *
   * With keyToConfirmFrom() and isKeyToConfirmOverBluetooth(), what the
   * review of those keys shows the person to judge by: when and where the
   * key first showed up. Set by Core::pinE2EIdentity() for such a key;
   * cleared, with the place, by every other pin, by "It's <name>" and by
   * "Not <name>" (clearKeyToConfirm()). **Deliberately kept with the
   * row**: the waiting key is, so after a restart the review still says
   * when and where. Local-only, never on the wire.
   */
  [[nodiscard]] inline const QDateTime& keyToConfirmSince() const noexcept;
  /** @brief Sets keyToConfirmSince(). */
  inline void setKeyToConfirmSince( const QDateTime& since ) noexcept;
  /**
   * @brief The host address of the first direct network link that proved the key to confirm; empty when not known or over Bluetooth.
   *
   * Taken once, from the first direct link up while the key waits, and
   * never overwritten: the place the key first showed up is what the
   * person judges. **Never from a relay**: a key reached only through
   * others leaves it empty until a direct or Bluetooth link comes.
   */
  [[nodiscard]] inline const QString& keyToConfirmFrom() const noexcept;
  /** @brief Sets keyToConfirmFrom(). */
  inline void setKeyToConfirmFrom( const QString& host ) noexcept;
  /** @brief Whether the first direct link that proved the key to confirm was over Bluetooth, nearby. */
  [[nodiscard]] inline bool isKeyToConfirmOverBluetooth() const noexcept;
  /** @brief Sets isKeyToConfirmOverBluetooth(). */
  inline void setKeyToConfirmOverBluetooth( bool over_bluetooth ) noexcept;
  /** @brief Clears keyToConfirmSince(), keyToConfirmFrom() and isKeyToConfirmOverBluetooth(): no key waits, nothing of its place is kept. */
  inline void clearKeyToConfirm() noexcept;

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief Whether this peer is reached through the legacy 5.x bridge right now.
   *
   * **Deliberately runtime-only**: never persisted, never in toJsonObject(),
   * never on the wire. It routes nothing (NetworkManager already picks the
   * native or legacy connection by user id); Core sets it when the bridge
   * makes the peer ready (Core::onLegacyPeerConnected()), clears it when
   * the peer disconnects, and keeps such a peer out of relaying. A peer
   * cannot be connected natively and through the bridge at once, so the
   * flag has one owner. Offline knowledge ("this contact was legacy") is
   * Core::isLegacyPeer()'s instead.
   */
  [[nodiscard]] inline bool isLegacy() const noexcept;
  /** @brief Sets isLegacy(). */
  inline void setLegacy( bool legacy ) noexcept;
#endif

  // Roles & Capabilities

  /** @brief Returns current role bitmask flags. */
  [[nodiscard]] inline UserRole::Roles roles() const noexcept;
  /** @brief Replaces current role flags. */
  inline void setRoles( UserRole::Roles roles ) noexcept;
  /** @brief Checks if a specific role flag is enabled. */
  [[nodiscard]] inline bool hasRole( UserRole::Role role ) const noexcept;
  /** @brief Enables a specific role flag. */
  inline void addRole( UserRole::Role role ) noexcept;
  /** @brief Disables a specific role flag. */
  inline void removeRole( UserRole::Role role ) noexcept;

  // Helper convenience methods

  /** @brief Helper checking if user has `UserRole::Helper` flag. */
  [[nodiscard]] inline bool isHelper() const noexcept;
  /** @brief Helper checking if user has `UserRole::Relay` flag. */
  [[nodiscard]] inline bool isRelay() const noexcept;

  // Comparison Operators

  /** @brief Checks equality by non-null private UUID match or fallback to numeric ID. */
  inline bool operator==( const User& other ) const noexcept;
  inline bool operator!=( const User& other ) const noexcept;

  /** @brief Three-way comparison operator based on profile sorting order. */
  [[nodiscard]] std::weak_ordering operator<=>( const User& other ) const noexcept;

  // Persistence (local database, not the network wire format)

  /**
   * @brief Serializes the persisted subset of this User (id, uuid, profile, preferences, lastConnection, lastSeenActiveDay) for local database storage.
   *
   * **Deliberately narrower than the full object**: avatar()
   * (binary image bytes -- base64-into-JSON has the same real cost the
   * network wire format avoids by staying binary, see Message's own class
   * comment), systemInfo() (its sync is still undesigned), and the
   * remaining live/session-only fields (status(), networkAddress(),
   * roles()) are never included -- fromJsonObject() leaves all
   * of those at their default-constructed value on the result.
   * lastConnection(), lastSeenActiveDay(), the relationship fields (relationship(),
   * relationshipOrigin(), relationshipNetworkId(),
   * isContactSuspendedByKeyChange()), isFavorite(), keptApartFrom(), e2ePublicKey(), and
   * trustLevel() are the deliberate exceptions to "live/session-only
   * fields stay excluded" -- a relationship forgotten on every restart
   * would turn every contact back into a stranger; lastConnection() needs
   * to survive a restart to be shown directly in the UI (see
   * UserListModel) and lastSeenActiveDay() to drive
   * Core::removeInactiveUsers()'s own cleanup sweep,
   * and a TOFU-pinned E2E
   * identity that silently reverted to "unpinned" on every restart would
   * defeat the entire point of pinning it.
   * All of them are kept rather than losing them every relaunch. This is a
   * local-database convention distinct from UserProfilePayload/
   * UserPreferencesPayload's own binary wire format: trusted, locally
   * written data, not bytes parsed from an untrusted peer.
   *
   * e2ePublicKey() has no natural JSON representation (raw bytes) and is
   * base64-encoded as a plain string -- no other field in this codebase
   * has needed that before now; every other binary payload stays in its
   * own dedicated BLOB column instead (see DatabaseMain's own users
   * table), but a single ~44-character string alongside a handful of
   * other small fields inside one already-encrypted-at-rest JSON payload
   * isn't worth a dedicated column the way avatar/gallery bytes are.
   */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /**
   * @brief Restores the persisted subset of this User from a QJsonObject previously produced by toJsonObject().
   */
  void fromJsonObject( const QJsonObject& json );

private:
  VNumber m_id{ ID_INVALID };
  QUuid m_privateUuid;

  UserProfile m_profile;
  UserSystemInfo m_systemInfo;
  UserPreferences m_preferences;
  UserAvatar m_avatar;

  NetworkAddress m_networkAddress;
  int m_status{ User::Offline };
  PeerPresence m_peerPresence;
  QDateTime m_lastConnection;
  int m_lastSeenActiveDay{ 0 };
  int m_hiddenSinceActiveDay{ 0 };
  bool m_appearsInHistory{ false };
  QUuid m_cardMintedBy;
  quint64 m_relayReplayHighest{ 0 };
  QList<std::pair<QByteArray, quint64>> m_relayReplayOfReplacedKeys;

  Relationship m_relationship{ User::Discovered };
  RelationshipOrigin m_relationshipOrigin{ User::Undecided };
  QString m_relationshipNetworkId;
  bool m_contactSuspendedByKeyChange{ false };

  bool m_isFavorite{ false };
  QList<QUuid> m_keptApartFrom;

  QByteArray m_e2ePublicKey;
  QByteArray m_signingPublicKey;
  QUuid m_introducedBy;
  QByteArray m_identityCard;
  TrustLevel m_trustLevel{ User::Unverified };
  bool m_e2eKeyChangePending{ false };
  bool m_e2eKeyChangeUnconfirmed{ false };
  QDateTime m_nativeProofAt;
  quint64 m_bluetoothHelloStamp{ 0 };
  QList<QByteArray> m_refusedE2eKeys;
  QDateTime m_keyToConfirmSince;
  QString m_keyToConfirmFrom;
  bool m_keyToConfirmOverBluetooth{ false };
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  bool m_isLegacy{ false };
#endif

  UserRole::Roles m_roles{ UserRole::None };

};

// Inline Functions
inline VNumber User::id() const noexcept { return m_id; }
inline void User::setId( VNumber id ) noexcept { m_id = id; }
inline const QUuid& User::privateUuid() const noexcept { return m_privateUuid; }
inline void User::setPrivateUuid( const QUuid& uuid ) noexcept { m_privateUuid = uuid; }
inline bool User::isValid() const noexcept { return m_id != ID_INVALID && !m_privateUuid.isNull(); }
inline bool User::isLocal() const noexcept { return m_id == ID_LOCAL_USER; }
// Profile & SystemInfo accessors
inline const UserProfile& User::profile() const noexcept { return m_profile; }
inline UserProfile& User::profile() noexcept { return m_profile; }
inline void User::setProfile( const UserProfile& profile ) { m_profile = profile; }
inline const UserSystemInfo& User::systemInfo() const noexcept { return m_systemInfo; }
inline UserSystemInfo& User::systemInfo() noexcept { return m_systemInfo; }
inline void User::setSystemInfo( const UserSystemInfo& sys_info ) { m_systemInfo = sys_info; }
inline const UserPreferences& User::preferences() const noexcept { return m_preferences; }
inline UserPreferences& User::preferences() noexcept { return m_preferences; }
inline void User::setPreferences( const UserPreferences& preferences ) { m_preferences = preferences; }
inline const UserAvatar& User::avatar() const noexcept { return m_avatar; }
inline UserAvatar& User::avatar() noexcept { return m_avatar; }
inline void User::setAvatar( const UserAvatar& avatar ) { m_avatar = avatar; }
// Status & Address
inline int User::status() const noexcept { return m_status; }
inline void User::setStatus( int status ) noexcept { m_status = status; }
inline const PeerPresence& User::peerPresence() const noexcept { return m_peerPresence; }
inline void User::setPeerPresence( const PeerPresence& presence ) noexcept { m_peerPresence = presence; }
inline const NetworkAddress& User::networkAddress() const noexcept { return m_networkAddress; }
inline void User::setNetworkAddress( const NetworkAddress& addr ) { m_networkAddress = addr; }
inline const QDateTime& User::lastConnection() const noexcept { return m_lastConnection; }
inline void User::setLastConnection( const QDateTime& dt ) { m_lastConnection = dt; }
inline int User::lastSeenActiveDay() const noexcept { return m_lastSeenActiveDay; }
inline void User::setLastSeenActiveDay( int active_day ) noexcept { m_lastSeenActiveDay = active_day; }
inline int User::hiddenSinceActiveDay() const noexcept { return m_hiddenSinceActiveDay; }
inline void User::setHiddenSinceActiveDay( int active_day ) noexcept { m_hiddenSinceActiveDay = qMax( 0, active_day ); }
inline bool User::isHidden() const noexcept { return m_hiddenSinceActiveDay > 0; }
inline bool User::appearsInHistory() const noexcept { return m_appearsInHistory; }
inline void User::setAppearsInHistory( bool value ) noexcept { m_appearsInHistory = value; }
inline const QUuid& User::cardMintedBy() const noexcept { return m_cardMintedBy; }
inline void User::setCardMintedBy( const QUuid& neighbour_uuid ) noexcept { m_cardMintedBy = neighbour_uuid; }
inline quint64 User::relayReplayHighest() const noexcept { return m_relayReplayHighest; }
inline void User::setRelayReplayHighest( quint64 counter ) noexcept { m_relayReplayHighest = counter; }
inline const QList<std::pair<QByteArray, quint64>>& User::relayReplayOfReplacedKeys() const noexcept { return m_relayReplayOfReplacedKeys; }
// Relationship
inline User::Relationship User::relationship() const noexcept { return m_relationship; }
inline void User::setRelationship( Relationship relationship ) noexcept { m_relationship = relationship; }
inline User::RelationshipOrigin User::relationshipOrigin() const noexcept { return m_relationshipOrigin; }
inline void User::setRelationshipOrigin( RelationshipOrigin origin ) noexcept { m_relationshipOrigin = origin; }
inline const QString& User::relationshipNetworkId() const noexcept { return m_relationshipNetworkId; }
inline bool User::isPromotedByNetwork( const QString& network_id ) const noexcept
{
  return !network_id.isEmpty() && m_relationship == Contact && m_relationshipOrigin == PrivateNetwork && m_relationshipNetworkId == network_id;
}
inline void User::setRelationshipNetworkId( const QString& network_id ) { m_relationshipNetworkId = network_id; }
inline bool User::isContactSuspendedByKeyChange() const noexcept { return m_contactSuspendedByKeyChange; }
inline void User::setContactSuspendedByKeyChange( bool suspended ) noexcept { m_contactSuspendedByKeyChange = suspended; }
inline bool User::isFavorite() const noexcept { return m_isFavorite; }
inline void User::setFavorite( bool value ) noexcept { m_isFavorite = value; }
inline const QList<QUuid>& User::keptApartFrom() const noexcept { return m_keptApartFrom; }
inline void User::addKeptApartFrom( const QUuid& contact_uuid )
{
  if( !contact_uuid.isNull() && !m_keptApartFrom.contains( contact_uuid ) )
    m_keptApartFrom.append( contact_uuid );
}
inline const QByteArray& User::e2ePublicKey() const noexcept { return m_e2ePublicKey; }
inline const QByteArray& User::signingPublicKey() const noexcept { return m_signingPublicKey; }
inline void User::setSigningPublicKey( const QByteArray& key ) { m_signingPublicKey = key; }
inline const QUuid& User::introducedBy() const noexcept { return m_introducedBy; }
inline void User::setIntroducedBy( const QUuid& introducer_uuid ) noexcept { m_introducedBy = introducer_uuid; }
inline const QByteArray& User::identityCard() const noexcept { return m_identityCard; }
inline void User::setIdentityCard( const QByteArray& card_bytes ) { m_identityCard = card_bytes; }
inline bool User::isE2eKeyChangePending() const noexcept { return m_e2eKeyChangePending; }
inline void User::setE2eKeyChangePending( bool pending ) noexcept { m_e2eKeyChangePending = pending; }
inline bool User::isE2eKeyChangeUnconfirmed() const noexcept { return m_e2eKeyChangeUnconfirmed; }
inline void User::setE2eKeyChangeUnconfirmed( bool unconfirmed ) noexcept { m_e2eKeyChangeUnconfirmed = unconfirmed; }
inline const QDateTime& User::nativeProofAt() const noexcept { return m_nativeProofAt; }
inline void User::setNativeProofAt( const QDateTime& proof_at ) noexcept { m_nativeProofAt = proof_at; }
inline quint64 User::bluetoothHelloStamp() const noexcept { return m_bluetoothHelloStamp; }
inline void User::raiseBluetoothHelloStamp( quint64 stamp ) noexcept { m_bluetoothHelloStamp = std::max( m_bluetoothHelloStamp, stamp ); }
inline const QList<QByteArray>& User::refusedE2eKeys() const noexcept { return m_refusedE2eKeys; }
inline const QDateTime& User::keyToConfirmSince() const noexcept { return m_keyToConfirmSince; }
inline void User::setKeyToConfirmSince( const QDateTime& since ) noexcept { m_keyToConfirmSince = since; }
inline const QString& User::keyToConfirmFrom() const noexcept { return m_keyToConfirmFrom; }
inline void User::setKeyToConfirmFrom( const QString& host ) noexcept { m_keyToConfirmFrom = host; }
inline bool User::isKeyToConfirmOverBluetooth() const noexcept { return m_keyToConfirmOverBluetooth; }
inline void User::setKeyToConfirmOverBluetooth( bool over_bluetooth ) noexcept { m_keyToConfirmOverBluetooth = over_bluetooth; }
inline void User::clearKeyToConfirm() noexcept
{
  m_keyToConfirmSince = QDateTime();
  m_keyToConfirmFrom.clear();
  m_keyToConfirmOverBluetooth = false;
}
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
inline bool User::isLegacy() const noexcept { return m_isLegacy; }
inline void User::setLegacy( bool legacy ) noexcept { m_isLegacy = legacy; }
#endif
inline User::TrustLevel User::trustLevel() const noexcept { return m_trustLevel; }
inline void User::setTrustLevel( TrustLevel level ) noexcept { m_trustLevel = level; }
// Roles & Capabilities
inline UserRole::Roles User::roles() const noexcept { return m_roles; }
inline void User::setRoles( UserRole::Roles roles ) noexcept { m_roles = roles; }
inline bool User::hasRole( UserRole::Role role ) const noexcept { return m_roles.testFlag( role ); }
inline void User::addRole( UserRole::Role role ) noexcept { m_roles.setFlag( role, true ); }
inline void User::removeRole( UserRole::Role role ) noexcept { m_roles.setFlag( role, false ); }
inline bool User::isHelper() const noexcept { return hasRole( UserRole::Helper ); }
inline bool User::isRelay() const noexcept { return hasRole( UserRole::Relay ); }
// Comparison Operators
inline bool User::operator==( const User& other ) const noexcept {
  if( !m_privateUuid.isNull() && !other.m_privateUuid.isNull() ) {
    return m_privateUuid == other.m_privateUuid;
  }
  return m_id == other.m_id;
}
inline bool User::operator!=( const User& other ) const noexcept { return !( *this == other ); }

Q_DECLARE_METATYPE( User )

#endif // MM_USER_H
