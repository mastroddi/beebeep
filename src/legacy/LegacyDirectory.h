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
#include "LegacyHello.h"
#include "KnownAddressRetention.h"
#include "LegacyUserRecord.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMultiHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUuid>

#include <functional>
#include <optional>

/**
 * @class LegacyDirectory
 * @brief What the legacy bridge knows about the old generation -- users, group ids and the addresses old peers are dialed at -- shared by every legacy connection.
 *
 * Holds the one rule of which uuid a 5.x user has (userUuid()), the group id rules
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
   * @brief Says who we are, so that our own 5.x is told from a colleague of the same account.
   * @param local_uuid Our own uuid.
   * @param nickname Our name, for another peer's list that names us while own_user_hash is unknown.
   * @param own_user_hash The hash of this person's own 5.x installation; empty when it is not known.
   */
  void setLocalUser( const QUuid& local_uuid, const QString& nickname, const QString& own_user_hash );

  /** @brief The name the application shows for each user it has saved. **Set before open()**, which compares them (leftToNobody()). */
  void setSavedUserNames( const QHash<QUuid, QString>& names );

  /** @brief The application shows name for user_uuid from now on: a renamed user, or a native one just met. In memory only, as setSavedUserNames(). */
  void noteUserName( const QUuid& user_uuid, const QString& name );

  /** @brief Told the uuids of the accounts more than one installation uses, all of them, at open() and whenever one is added. Set before open(). */
  void setSharedAccountsListener( const std::function<void( const QList<QUuid>& )>& listener );

  /** @brief How to know that a user has a link now: a row in use is never given to a reinstalled 5.x. Never set, everybody is offline. */
  void setOnlineProbe( const std::function<bool( const QUuid& )>& is_online );

  /**
   * @brief The uuid of the 5.x user whose HELLO says hello, without learning anything.
   *
   * **A row stands for one installation of BeeBEEP 5.x, never for an
   * account**: 5.x makes its user hash once per installation, while an
   * office can have one account name on every computer. In this order:
   * 1. a hash that is a QUuid is that uuid, a new-generation user (an old
   *    peer echoes a bridge's record with the nickname as account, so the
   *    account must not come first);
   * 2. ourselves, when it is our own 5.x (setLocalUser());
   * 3. the row bound to this hash, whatever account or name it presents;
   * 4. the account's row while no installation has it, when the nickname is
   *    the one it shows;
   * 5. a reinstalled 5.x: the account's row, when the account is not shared,
   *    the nickname and the computer name are the row's and it is offline --
   *    and back to the installation it had, should that one say hello again;
   * 6. the account's uuid (LocalIdentity::deriveFromAccountAndDomain(), what
   *    the user's own native client derives), when no row has it and the
   *    account is not known to be shared: every colleague of an office with
   *    different accounts keeps the uuid it always had;
   * 7. else the uuid of the installation (installationUuid()).
   * @return A null QUuid when hello has neither an account nor a hash, or no hash while the account's row has one.
   */
  [[nodiscard]] QUuid userUuid( const LegacyUserRecord& hello ) const;

  /** @return What a HELLO says of the user who sent it, for userUuid() and noteHello(); lastSeenAt left invalid. */
  [[nodiscard]] static LegacyUserRecord recordOf( const LegacyHello& hello );

  /** @brief userUuid() for the three fields that identify a user. */
  [[nodiscard]] QUuid userUuid( const QString& account_name, const QString& domain_name, const QString& user_hash ) const;

  /**
   * @brief userUuid() for a HELLO just accepted, kept for its hash until noteHello() or releaseClaim().
   *
   * Two new peers of one account can say hello before either is known here:
   * the claim is what keeps the second from the first's uuid.
   */
  QUuid claimUserUuid( const LegacyUserRecord& hello );

  /** @brief Drops what claimUserUuid() kept for user_uuid: its link ended before noteHello(). */
  void releaseClaim( const QUuid& user_uuid );

  /** @return The uuid of an installation known by its hash alone; prefixed, so it never is an account's; null for an empty hash. */
  [[nodiscard]] static QUuid installationUuid( const QString& user_hash );

  /** @return The accounts, by the uuid each derives, that records give to two or more installations. */
  [[nodiscard]] static QSet<QUuid> accountsOfSeveralInstallations( const QList<LegacyUserRecord>& records );

  /**
   * @brief The users open() found under a hash that is not of the person their name shows: rows of an earlier version, which knew people by the account.
   *
   * What waits for them was written to the name shown, and nobody can say
   * which installation that is: bound to none until that name says hello.
   */
  [[nodiscard]] inline const QList<QUuid>& leftToNobody() const noexcept { return m_leftToNobody; }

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
   * **Hearsay**: it finds the row of its hash; else the account's row, when
   * the account is not shared and the nickname is the row's (the listed hash
   * may be an old one); else the installation's own uuid. It never binds a
   * row, nor changes one bound to another hash. A non-empty field replaces
   * the known one; being new-generation is never forgotten (a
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
   * @param records One whose uuid is set keeps it (listedUserUuids()).
   * @return For each of records, its uuid.
   */
  QList<QUuid> noteUsers( const QList<LegacyUserRecord>& records );

  /** @return For each of records, one peer's member list, the uuid noteUsers() would give it. */
  [[nodiscard]] QList<QUuid> listedUserUuids( const QList<LegacyUserRecord>& records ) const;

  /**
   * @brief Learns the contacts and members an old installation's file saved, each bound to its hash: they were that 5.x's own peers.
   *
   * An account the file gives to two hashes is shared from the start, so each
   * of its people is known by the installation. **Asks what is known here
   * first**: the same file twice gives the same uuids.
   * @return For each of records, its uuid; null for one with neither an account nor a hash.
   */
  QList<QUuid> importUsers( const QList<LegacyUserRecord>& records );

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
   *
   * **The only live feed that binds a row**: to the hash of this HELLO.
   * @return The user's uuid; a null QUuid, and nothing learned, when userUuid() finds none.
   */
  QUuid noteHello( const LegacyUserRecord& record );

  /**
   * @brief Learns that user_uuid is a new-generation user, from a native identity proven now: a direct or Bluetooth handshake, or an end-to-end sealed relay envelope.
   *
   * The newer of this and noteHello() is what the record says. **Nothing for
   * a row bound to a 5.x installation**: whoever links under a uuid may not be
   * its owner, so such a row waits for partInstallation().
   */
  void noteNativePeer( const QUuid& user_uuid );

  /**
   * @brief user_uuid belongs to a native peer alone from now on: a row that stood for a 5.x installation stands for none.
   *
   * Whoever presents that installation's hash next is another user, under
   * the hash's own uuid. **Not at a mere native link** (noteNativePeer()),
   * whose key the person may still disown: only where the native identity is
   * proven, or the two are seen to be two people.
   */
  void partInstallation( const QUuid& user_uuid );

  /**
   * @brief Whether hello, about to take user_uuid's row, may not be who the row was: what was written to the one is not the other's.
   *
   * A row bound to another hash (a 5.x that looks reinstalled: nothing
   * tells it from a second computer made from the same image), or one known
   * only from others' lists under another hash and another name. And in a
   * run whose file did not open, any user saved in earlier ones, at their
   * first HELLO.
   */
  [[nodiscard]] bool isAnotherInstallation( const LegacyUserRecord& hello, const QUuid& user_uuid ) const;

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

  /**
   * @return The row under another uuid bound to the installation native_uuid is derived from: the same person, met on 5.x under the account; null when there is none.
   *
   * A 5.x that upgrades in an office of shared accounts takes the uuid of
   * its own installation (installationUuid()).
   */
  [[nodiscard]] QUuid otherRowOfInstallation( const QUuid& native_uuid ) const;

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
   * @brief Learns the groups and addresses an old installation's import brought, merging like the live feeds do; its users are importUsers()'s.
   *
   * Groups through groupUuidForPrivateId() and,
   * for a refused one, setGroupLeft(), addresses through noteAddress().
   */
  void importRecords( const QList<LegacyGroupRecord>& groups, const QList<KnownAddress>& addresses );

private:
  /** Where a record comes from, which decides what it may say. */
  enum class Source
  {
    Hello,      /**< The user's own HELLO. */
    MemberList, /**< Another peer's group list: hearsay. */
    Import      /**< The file of an old installation. */
  };

  /** @brief The one rule behind userUuid(), noteUser() and importUsers(). @param split_accounts Accounts the list or file the record is from gives to several hashes. */
  [[nodiscard]] QUuid resolvedUuid( const LegacyUserRecord& record, Source source, const QSet<QUuid>& split_accounts ) const;
  /** @brief Whether hello, with another hash, looks like account_row's own 5.x installed again: the same nickname and computer name, and the row offline. **Never asked of a shared account.** */
  [[nodiscard]] bool isReinstalled( const LegacyUserRecord& hello, const LegacyUserRecord& account_row ) const;
  /** @brief Whether nickname is the row's: the one it was last given here, or the one the application shows. */
  [[nodiscard]] bool isNameOfRow( const LegacyUserRecord& row, const QString& nickname ) const;
  [[nodiscard]] bool isClaimedByAnother( const QUuid& user_uuid, const QString& hash ) const;
  QList<QUuid> learnUsers( const QList<LegacyUserRecord>& records, Source source );
  void noteSharedAccounts( const QSet<QUuid>& accounts );
  /** @brief Whether account_uuid may name several people: known to, or the list of those that do is full. */
  [[nodiscard]] bool isAccountShared( const QUuid& account_uuid ) const;
  /** @brief Adds to the shared accounts, neither told nor written; nothing past the most that are kept. */
  void addSharedAccount( const QUuid& account_uuid );
  /** @brief Tells the listener the shared accounts, a null uuid among them once every account is taken for shared. */
  void tellSharedAccounts() const;
  /** @brief Remembers record's account as shared when user_uuid is the installation's and not the account's. */
  void noteSharedIfSplit( const LegacyUserRecord& record, const QUuid& user_uuid );
  /**
   * @brief Binds each of earlier_rows, last written by a version that bound none, to the hash it holds.
   *
   * That hash is of the last HELLO, or of a later member list: the sign of
   * the second is a nickname that is not the name the application shows.
   * Then the row is bound to nobody (leftToNobody()).
   */
  void bindEarlierRows( const QSet<QUuid>& earlier_rows );

  /** @brief record merged into the row of user_uuid, not stored. A HELLO may bring a new-generation record back to old generation. @return The merged record when it changed. */
  [[nodiscard]] std::optional<LegacyUserRecord> mergedUser( const LegacyUserRecord& record, Source source, const QUuid& user_uuid ) const;
  /** @brief Puts record in memory and keeps the listed-only order. @return The listed-only users past the bound, already forgotten in memory. */
  QList<QUuid> remember( const LegacyUserRecord& record );
  void storeUser( const LegacyUserRecord& record );
  void storeGroup( const LegacyGroupRecord& record );

  /** @brief Judges m_addresses by the retention, when one is set: the losers are forgotten in memory and in the file, the merged ones written back. */
  void applyAddressRetention();

  LegacyDatabase m_database;
  QHash<QUuid, LegacyUserRecord> m_users;
  QMultiHash<QString, QUuid> m_usersByHash; ///< The rows of each old hash: bound to it, or listed with it.
  QHash<QString, QUuid> m_claims;           ///< See claimUserUuid(): hash to uuid.
  QSet<QUuid> m_sharedAccounts;             ///< The accounts more than one installation uses, by the uuid each derives: no new row ever takes it.
  bool m_isSharedListRead = false;          ///< False when the file's list could not be read: it is not written over.
  bool m_isLeftToNobodyRead = true;         ///< False when the list of the rows left to nobody could not be read: never written over then.
  bool m_isFileLost = false;                ///< True when open() failed: who a saved user was on 5.x is not known in this run.
  QList<QUuid> m_leftToNobody;              ///< See leftToNobody().
  QHash<QUuid, QString> m_savedUserNames;
  QUuid m_localUuid;
  QString m_localNickname;
  QString m_ownUserHash;
  std::function<bool( const QUuid& )> m_isOnline;
  std::function<void( const QList<QUuid>& )> m_sharedAccountsListener; ///< See setSharedAccountsListener().
  QList<QUuid> m_listedOnlyOrder; ///< The listed-only users, oldest first.
  int m_maxListedOnlyUsers = c_maxListedOnlyUsers;
  QHash<QUuid, LegacyGroupRecord> m_groups;
  QList<KnownAddress> m_addresses;
  std::optional<KnownAddressRetention> m_addressRetention;
  QDateTime m_addressRetentionNow;
};

#endif // MM_LEGACYDIRECTORY_H
