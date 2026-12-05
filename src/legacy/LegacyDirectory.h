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

#ifndef MM_LEGACYDIRECTORY_H
#define MM_LEGACYDIRECTORY_H

#include "GroupPayload.h"
#include "LegacyDatabase.h"
#include "LegacyGroupRecord.h"
#include "KnownAddressRetention.h"
#include "LegacyUserRecord.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QUuid>

#include <optional>

/**
 * @class LegacyDirectory
 * @brief What the legacy bridge knows about the old generation -- users, group ids and the addresses old peers are dialed at -- shared by every legacy connection.
 *
 * Holds the one uuid function (userUuid()), the group id rules
 * (groupUuidForPrivateId(), privateIdForGroup()) and the member record to
 * send (memberRecordFor()). Everything learned is kept in memory and written
 * through to a LegacyDatabase it owns, only when something actually changed;
 * the whole file is read once, by open().
 *
 * **Runs in memory only when the database cannot be opened** (or was never
 * asked to be): the bridge keeps working, losing only what it learned in
 * earlier runs. Tests use it that way.
 *
 * Owned by LegacyManager on the network thread; never shared across threads.
 */
class LegacyDirectory
{
public:
  LegacyDirectory() = default;

  LegacyDirectory( const LegacyDirectory& ) = delete;
  LegacyDirectory& operator=( const LegacyDirectory& ) = delete;
  LegacyDirectory( LegacyDirectory&& ) = delete;
  LegacyDirectory& operator=( LegacyDirectory&& ) = delete;

  /**
   * @brief Opens beelegacy.db and replaces everything in memory with its content.
   *
   * On failure the directory is left empty and in memory only, and says so in the log.
   * @param db_path Path to the file (":memory:" for tests).
   * @param password The password beebeep.db was opened with.
   * @return True if the database opened and every later change is persisted.
   */
  bool open( const QString& db_path, const QByteArray& password );

  /** @brief Closes the database; what is in memory stays, and later changes are no longer persisted. */
  void close();

  /** @return True while changes are written through to the database. */
  [[nodiscard]] bool isPersistent() const;

  /** @return The open database, for the file transfer engine's own rows; null while running in memory only. */
  [[nodiscard]] inline LegacyDatabase* database() noexcept { return m_database.isOpen() ? &m_database : nullptr; }

  // Users

  /**
   * @brief The uuid of an old user described by a HELLO or a member record.
   *
   * In this order: (1) a hash that is a QUuid is that uuid, a
   * new-generation user described by a bridge; (2) the account and domain,
   * through LocalIdentity::deriveFromAccountAndDomain(), which the user's own
   * future native client uses too; (3) the old per-installation hash,
   * prefixed so it can never collide with an account-derived uuid.
   * **(1) comes first on purpose**: an old peer echoes a bridge's record
   * with the nickname as account (its `createTemporaryUser()`), which (2)
   * would turn into a different user.
   * @return A null QUuid when the record carries neither an account nor a hash.
   */
  [[nodiscard]] static QUuid userUuid( const QString& account_name, const QString& domain_name, const QString& user_hash );

  /**
   * @return The uuid inside a hash written as `QUuid::toString( QUuid::WithoutBraces )`; a null QUuid for anything else, old 64-hex-digit hashes included.
   *
   * **Also accepts the braced form** purely out of caution -- see the
   * function's own comment; nothing that exists today writes it any more.
   */
  [[nodiscard]] static QUuid uuidFromHash( const QString& user_hash );

  /**
   * @brief The nickname a new-generation user goes by on the old side until an old peer lists them with a real one: `BeeBEEP ` and the first 8 hex digits of the uuid.
   */
  [[nodiscard]] static QString placeholderNickname( const QUuid& user_uuid );

  /**
   * @brief Learns a user from a HELLO or a member record, merging into what is already known.
   *
   * record.uuid is ignored and computed with userUuid(). A non-empty field
   * replaces the known one; being new-generation is never forgotten (a
   * uuid-shaped hash sets it); lastSeenAt only moves forward.
   *
   * **Except for a new-generation user** (already, or by this record's
   * uuid-shaped hash): an old peer's record of such a user is an echo, and
   * may describe the placeholder the old side made for it -- the
   * placeholder nickname, and that nickname lower-cased as account (the old
   * `createTemporaryUser()`). So an echo replaces the account only when
   * none or that made-up one is held, and the domain only when none is --
   * what the user announced natively (noteNativeAccount()), or a real
   * account an old peer listed, is never overwritten by it; and the
   * placeholder nickname never replaces a known nickname.
   * @return The user's uuid; a null QUuid, and nothing learned, when userUuid() finds none.
   */
  QUuid noteUser( const LegacyUserRecord& record );

  /**
   * @brief noteUser() for a peer's whole member list: what changed is written in one transaction.
   *
   * A user first learned here is **listed only** (LegacyUserRecord::isListedOnly):
   * known from someone else's list, never heard from itself. **Deliberately
   * bounded**: at most c_maxListedOnlyUsers of them are kept, the oldest
   * going first, so a peer that lists made-up members request after request
   * cannot grow beelegacy.db for good. A user heard first-hand (noteHello(),
   * a native peer) is never listed only again and never goes.
   */
  void noteUsers( const QList<LegacyUserRecord>& records );

  /** @brief The most listed-only users kept: four groups of GroupPayload::c_maxMembers. */
  static constexpr int c_maxListedOnlyUsers = 4 * GroupPayload::c_maxMembers;

  /** @brief Testing only: lowers c_maxListedOnlyUsers. */
  void setMaxListedOnlyUsersForTesting( int max_users ) noexcept { m_maxListedOnlyUsers = max_users; }

  /**
   * @brief noteUser() for the HELLO of a peer the bridge accepted: the user's own word, never an echo.
   *
   * **The newest fact wins**: a HELLO whose hash is an old one (not
   * uuid-shaped) comes from a 5.x client running now, so a user marked
   * new-generation by an earlier native contact goes back to old
   * generation -- someone who tried 6.x and returned to 5.x, or one OS
   * account running 5.x on this LAN and 6.x somewhere else. Its fields
   * are then taken as any old user's, never under the echo rules. A
   * uuid-shaped hash is a new client speaking the old protocol and
   * changes nothing of noteUser()'s rules.
   * @return The user's uuid; a null QUuid, and nothing learned, when userUuid() finds none.
   */
  QUuid noteHello( const LegacyUserRecord& record );

  /**
   * @brief Learns that user_uuid is a new-generation user, from a native identity proven now: a direct or Bluetooth handshake, or an end-to-end sealed relay envelope.
   *
   * The newer of this and noteHello() is what the record says.
   */
  void noteNativePeer( const QUuid& user_uuid );

  /**
   * @brief Learns the OS account a native peer announced as the source of its uuid (UserPreferencesPayload format 6), marking it new-generation.
   *
   * **Always replaces** what is held, an old peer's echo included: the peer
   * said it itself, and only when its uuid is derived from it
   * (LocalIdentity::accountToAnnounce()). memberRecordFor() then describes
   * the user to an old client by that account, which finds the contact it
   * knew from 5.x instead of making a placeholder. An empty account is
   * ignored.
   */
  void noteNativeAccount( const QUuid& user_uuid, const QString& account_name, const QString& domain_name );

  /** @return What is known about user_uuid, if anything. */
  [[nodiscard]] std::optional<LegacyUserRecord> user( const QUuid& user_uuid ) const;

  /**
   * @brief The users last met as old-generation peers: an accepted HELLO (lastSeenAt) or a saved address, and no native identity since.
   *
   * What makes an offline contact a 5.x peer, whichever side dialed; the
   * one judge of it, Core asks nothing else. A saved address counts for a
   * contact imported from a 5.x installation, which no HELLO has reached
   * yet; none is kept for a peer found through discovery, whose HELLO
   * counts instead. **A user proven native since is left out**
   * (noteNativePeer()), so a contact that upgraded is not taken for a 5.x
   * peer after a restart -- **until a newer HELLO** of the old protocol
   * (noteHello()) puts it back. A user only listed in some old peer's
   * group, never met, is left out too.
   */
  [[nodiscard]] QList<QUuid> oldGenerationPeerUuids() const;

  /**
   * @brief Checks whether this installation ever met a BeeBEEP 5.x peer: an accepted HELLO with an old, non-uuid hash, or a saved legacy address.
   *
   * **Deliberately "ever"**: unlike oldGenerationPeerUuids(), a user proven
   * native since still counts -- an office where one 5.x peer was met may
   * well hold others. Judged in memory on each call, so a HELLO of this run
   * counts at once. A saved address counts whoever it names: an imported
   * 5.x installation's peers are known only by theirs until a HELLO.
   */
  [[nodiscard]] bool hasMetOldGeneration() const;

  /**
   * @brief The member record to put in an old `Request` for user_uuid.
   *
   * An old user, or a new-generation one whose account is known (announced
   * natively, or listed by some old peer): the known nickname, account,
   * hash and domain -- the uuid as hash when none is known. Any other
   * new-generation user: the uuid as hash. A new-generation user with no
   * known nickname goes by the placeholder.
   * **A user not known at all gets no record**: the caller must then not
   * send the `Request`, since an old peer would turn an undescribable
   * member into a temporary user and drop the real one from the group.
   * @return The record (uuid, nickname, accountName, userHash, domainName); std::nullopt for an unknown user.
   */
  [[nodiscard]] std::optional<LegacyUserRecord> memberRecordFor( const QUuid& user_uuid ) const;

  // Groups

  /**
   * @brief The native uuid of an old group id, learning the pair when it cannot be derived back.
   *
   * A uuid-shaped id is that uuid (a group born on the new side); any other
   * id gives `LocalIdentity::deriveFromString( "legacy-group:" + id )`, the
   * same uuid on every new client. The pair is stored unless
   * privateIdForGroup() would already give private_id back.
   * @return A null QUuid for an empty id.
   */
  QUuid groupUuidForPrivateId( const QString& private_id );

  /**
   * @brief groupUuidForPrivateId() without learning: the uuid only when the directory can already map private_id back.
   * @return A null QUuid for an id this directory would have to learn first.
   */
  [[nodiscard]] QUuid knownGroupUuidForPrivateId( const QString& private_id ) const;

  /**
   * @brief The old group id to send for a native group.
   * @return The learned id; else the uuid itself for a random (version 4) uuid, a group born on the new side; std::nullopt for any other uuid never learned.
   */
  [[nodiscard]] std::optional<QString> privateIdForGroup( const QUuid& group_uuid ) const;

  /**
   * @brief Marks or clears "the local user left this group", the old refused list.
   * @return False, with nothing changed, when the group has no old id (privateIdForGroup() gives none).
   */
  bool setGroupLeft( const QUuid& group_uuid, bool has_left );

  /** @return True if setGroupLeft() last marked group_uuid as left. */
  [[nodiscard]] bool isGroupLeft( const QUuid& group_uuid ) const;

  // Addresses

  /**
   * @brief Remembers the dialable address an old peer was reached at, replacing an earlier row for the same user and address.
   */
  void noteAddress( const KnownAddress& address );

  /** @brief Forgets network_address for every user, e.g. once it answered as a new-generation client. */
  void forgetAddress( const NetworkAddress& network_address );

  /**
   * @brief Sets the rules the remembered addresses are judged by, from now on at open() and at the end of importRecords().
   *
   * **Deliberately judged in memory**: the whole list is loaded at start, so
   * the verdict needs no query of its own. Nothing is judged while no
   * retention is set, which is how the tests and a bridge without Core's
   * numbers keep everything. No address is ever exempt from the age or the
   * count (nothing is typed by hand for an old peer).
   * @param retention The networks per peer and the age, the same numbers the native saved addresses follow.
   * @param now The present time the ages are counted to.
   */
  void setAddressRetention( const KnownAddressRetention& retention, const QDateTime& now );

  /** @return Every remembered address of an old peer. */
  [[nodiscard]] inline const QList<KnownAddress>& addresses() const noexcept { return m_addresses; }

  [[nodiscard]] inline int userCount() const noexcept { return static_cast<int>( m_users.size() ); }
  [[nodiscard]] inline int groupCount() const noexcept { return static_cast<int>( m_groups.size() ); }

  /** @return The uuid private_id maps to by the rules of groupUuidForPrivateId(), whether learned or not; null for an empty id. */
  [[nodiscard]] static QUuid groupUuidCandidate( const QString& private_id );

  // Import

  /**
   * @brief Learns what an old installation's import brought, merging like the live feeds do.
   *
   * users through noteUser(), groups through groupUuidForPrivateId() and,
   * for a refused one, setGroupLeft(), addresses through noteAddress().
   */
  void importRecords( const QList<LegacyUserRecord>& users, const QList<LegacyGroupRecord>& groups, const QList<KnownAddress>& addresses );

private:
  /** @brief noteUser() and noteHello() without storing: first_hand is the user's own HELLO, which may bring a new-generation record back to old generation. @return The merged record when it changed. */
  [[nodiscard]] std::optional<LegacyUserRecord> mergedUser( const LegacyUserRecord& record, bool first_hand, QUuid* user_uuid ) const;
  /** @brief Puts record in memory and keeps the listed-only order. @return The listed-only users past the bound, already forgotten in memory. */
  QList<QUuid> remember( const LegacyUserRecord& record );
  void storeUser( const LegacyUserRecord& record );
  void storeGroup( const LegacyGroupRecord& record );

  /** @brief Judges m_addresses by the retention, when one is set: the losers are forgotten in memory and in the file, the merged ones written back. */
  void applyAddressRetention();

  LegacyDatabase m_database;
  QHash<QUuid, LegacyUserRecord> m_users;
  QList<QUuid> m_listedOnlyOrder; ///< The listed-only users, oldest first.
  int m_maxListedOnlyUsers = c_maxListedOnlyUsers;
  QHash<QUuid, LegacyGroupRecord> m_groups;
  QList<KnownAddress> m_addresses;
  std::optional<KnownAddressRetention> m_addressRetention;
  QDateTime m_addressRetentionNow;
};

#endif // MM_LEGACYDIRECTORY_H
