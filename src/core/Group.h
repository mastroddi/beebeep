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

#ifndef MM_GROUP_H
#define MM_GROUP_H

#include "GroupAspectSigning.h"
#include "GroupInvitationRecord.h"
#include "GroupRules.h"
#include "GroupTrailingAspect.h"
#include "UserMedia.h"
#include "VNumberSet.h"
#include <QString>
#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QMetaType>
#include <QUuid>

#include <optional>

/**
 * @class Group
 * @brief Represents a group or direct 1-to-1 conversation entity in the P2P network.
 *
 * Integrated with the Qt 6 Meta-Object System (Q_GADGET) for seamless signal/slot transport.
 */
class Group
{
  Q_GADGET

public:
  /**
   * @enum GroupType
   * @brief Defines the functional classification of a group entity.
   */
  enum GroupType {
    DefaultGroup = 0, /**< Broadcast channel containing all discovered network peers. */
    PrivateGroup,     /**< Direct 1-to-1 conversation between two users. */
    CustomGroup,      /**< User-defined or network-synchronized group chat. */
    NumGroupTypes     /**< Total count of defined group types. */
  };
  Q_ENUM( GroupType )

  /** @brief Constructs an uninitialized, invalid Group instance. */
  Group();

  /**
   * @brief Constructs a Group with a local identifier, global P2P UUID, and display name.
   * @param group_id The local session identifier assigned by the storage layer.
   * @param group_private_uuid The globally unique network UUID identifying this group across peers.
   * @param group_name The optional human-readable title of the group.
   */
  explicit Group( VNumber group_id, const QUuid& group_private_uuid, const QString& group_name = QString() );

  ~Group() = default;

  Group( const Group& ) = default;
  Group( Group&& ) noexcept = default;
  Group& operator=( const Group& ) = default;
  Group& operator=( Group&& ) noexcept = default;

  /**
   * @brief Compares two Group objects for equality based on their local identifier.
   * @param other The Group instance to compare against.
   * @return true if both groups share the same local ID.
   */
  [[nodiscard]] inline bool operator==( const Group& other ) const;

  /**
   * @brief Checks if the group is valid.
   * @return true if the group has a valid local ID and a non-empty private UUID.
   */
  [[nodiscard]] inline bool isValid() const noexcept;

  // Identity & Metadata

  /** @brief Returns the local session identifier assigned to this group. */
  [[nodiscard]] inline VNumber id() const noexcept;

  /** @brief Sets the local session identifier. */
  inline void setId( VNumber id ) noexcept;

  /** @brief Returns the globally unique network UUID for this group across peers. */
  [[nodiscard]] inline const QUuid& privateUuid() const noexcept;

  /** @brief Sets the globally unique network UUID. */
  inline void setPrivateUuid( const QUuid& uuid );

  /**
   * @brief Returns the display name of the group.
   *
   * **Never empty for a group with a uuid**: a name empty, or empty once
   * cleaned, reads as TextRules::groupFallbackName() ("Hive-NNNNNN") --
   * shown only; signedName() still carries the bytes as they travel.
   */
  [[nodiscard]] QString name() const;

  /** @brief The name as set, empty when none -- what a copy into another Group or GroupPayload carries; name() is what is shown. */
  [[nodiscard]] inline const QString& storedName() const noexcept;

  /** @brief Sets the display name of the group; signedName() follows it until setSignedName() says otherwise. */
  inline void setName( const QString& name );

  /** @brief The name as its admin signed it (GroupPayload::signedName()): what is signed, hashed and forwarded; name() is what is shown. */
  [[nodiscard]] inline const QString& signedName() const noexcept;
  /** @brief Sets signedName(); set after setName(). */
  inline void setSignedName( const QString& signed_name );

  /**
   * @brief Returns the group's own display color as a hex string (e.g. "#FF8040"), or empty for one never assigned (always the case for the Default group).
   *
   * Assigned once, at creation (GroupManager::createCustomGroup(), the same
   * ColorPalette::pickUnused() idiom LocalUserStore uses for a user's own
   * color) -- not its own independently-versioned aspect the way name/
   * members/admins/avatar are. Rides nameLastModified() for wire/conflict-
   * resolution purposes instead, the same "color travels bundled with
   * identity, not split out" precedent UserProfile already set for the
   * local user's own color and displayName sharing one lastModified().
   */
  [[nodiscard]] inline const QString& color() const noexcept;

  /** @brief Sets the group's own display color. */
  inline void setColor( const QString& color );

  /**
   * @brief Returns when the group's name was last changed.
   *
   * Kept independent from membersLastModified()/adminsLastModified() on
   * purpose: with more than one admin now able to change different aspects
   * of a group concurrently (see GroupManager), a single shared timestamp
   * would let one admin's legitimate rename silently discard another
   * admin's legitimate, unrelated membership change (or vice versa) just
   * because one happened to be resolved "newer" as a whole. Each field is
   * its own independent last-writer-wins register instead.
   */
  [[nodiscard]] inline const QDateTime& nameLastModified() const noexcept;

  /** @brief Sets when the group's name was last changed. */
  inline void setNameLastModified( const QDateTime& timestamp );

  /** @brief Returns when the group's member set was last changed. See nameLastModified() for why this is independent. */
  [[nodiscard]] inline const QDateTime& membersLastModified() const noexcept;

  /** @brief Sets when the group's member set was last changed. */
  inline void setMembersLastModified( const QDateTime& timestamp );

  /** @brief Returns when the group's admin set was last changed. See nameLastModified() for why this is independent. */
  [[nodiscard]] inline const QDateTime& adminsLastModified() const noexcept;

  /** @brief Sets when the group's admin set was last changed. */
  inline void setAdminsLastModified( const QDateTime& timestamp );

  /** @brief Returns the group's own avatar picture. */
  [[nodiscard]] inline const UserMedia& avatar() const noexcept;

  /** @brief Sets the group's own avatar picture. */
  inline void setAvatar( const UserMedia& media );

  /**
   * @brief Returns when the group's avatar was last changed. See nameLastModified() for why this is independent.
   */
  [[nodiscard]] inline const QDateTime& avatarLastModified() const noexcept;

  /** @brief Sets when the group's avatar was last changed. */
  inline void setAvatarLastModified( const QDateTime& timestamp );

  /** @brief Returns the functional type classification of this group. */
  [[nodiscard]] inline GroupType groupType() const noexcept;

  /** @brief Sets the functional type classification of this group. */
  inline void setGroupType( GroupType type ) noexcept;

  // Members Management (VNumberSet Integration)

  /** @brief Returns a read-only reference to the set of member user identifiers. */
  [[nodiscard]] inline const VNumberSet& usersId() const noexcept;

  /** @brief Returns a mutable reference to the set of member user identifiers. */
  [[nodiscard]] inline VNumberSet& usersId() noexcept;

  /**
   * @brief Adds a single user to the group membership set.
   * @param user_id The unique user identifier to insert.
   * @return true if the user was newly added, false if already present.
   */
  inline bool addUser( VNumber user_id );

  /**
   * @brief Adds multiple users to the group membership set.
   * @param user_ids Set of user identifiers to merge.
   * @return The count of new members successfully inserted.
   */
  inline int addUsers( const VNumberSet& user_ids );

  /**
   * @brief Checks whether a specific user belongs to this group.
   * @param user_id The user identifier to verify.
   * @return true if the user is present in the membership set.
   */
  [[nodiscard]] inline bool hasUser( VNumber user_id ) const;

  /**
   * @brief Checks whether all specified users belong to this group.
   * @param user_ids Set of user identifiers to verify.
   * @return true if every user in the set is present in the group.
   */
  [[nodiscard]] inline bool hasUsers( const VNumberSet& user_ids ) const;

  /**
   * @brief Removes a single user from the group membership set.
   * @param user_id The user identifier to remove.
   * @return true if the user was removed, false if not found.
   */
  inline bool removeUser( VNumber user_id );

  /**
   * @brief Removes multiple users from the group membership set.
   * @param user_ids Set of user identifiers to remove.
   * @return The count of members successfully removed.
   */
  inline int removeUsers( const VNumberSet& user_ids );

  /**
   * @brief Overwrites the group membership set and automatically ensures ID_LOCAL_USER is included.
   * @param group_members The new set of member identifiers.
   */
  void setUsers( const VNumberSet& group_members );

  // Administrators (VNumberSet Integration)

  /**
   * @brief Returns a read-only reference to the set of administrator user identifiers.
   *
   * Only administrators are allowed to change a group's name, membership,
   * or admin set -- enforced by GroupManager when an update arrives from
   * the network, not by this class itself (Group is plain data; it has no
   * notion of "who sent this").
   */
  [[nodiscard]] inline const VNumberSet& adminsId() const noexcept;

  /** @brief Returns a mutable reference to the set of administrator user identifiers. */
  [[nodiscard]] inline VNumberSet& adminsId() noexcept;

  /**
   * @brief Adds a single user to the administrator set.
   * @param user_id The unique user identifier to insert.
   * @return true if the user was newly added, false if already present.
   */
  inline bool addAdmin( VNumber user_id );

  /**
   * @brief Adds multiple users to the administrator set.
   * @param user_ids Set of user identifiers to merge.
   * @return The count of new administrators successfully inserted.
   */
  inline int addAdmins( const VNumberSet& user_ids );

  /**
   * @brief Checks whether a specific user is an administrator of this group.
   * @param user_id The user identifier to verify.
   */
  [[nodiscard]] inline bool isAdmin( VNumber user_id ) const;

  /**
   * @brief Whether the local user administers this group: an administrator of it **and** a member.
   *
   * **The one question every change asks**, here and on the group's page:
   * out of the members, the local user may still be in our copy's
   * administrator set. **Deliberately not taken out of the set**: the
   * notice that took us out may be shown false later
   * (GroupManager::isNoticeShownBogus()), and the role is then still ours.
   */
  [[nodiscard]] inline bool isAdministeredHere() const;

  /** @brief Whether the local user may take user_id out of this group: a custom one, administered here, with them among its members. */
  [[nodiscard]] inline bool isAdministeredHereWith( VNumber user_id ) const;

  /**
   * @brief Removes a single user from the administrator set.
   * @param user_id The user identifier to remove.
   * @return true if the user was removed, false if not found.
   */
  inline bool removeAdmin( VNumber user_id );

  /**
   * @brief Removes multiple users from the administrator set.
   * @param user_ids Set of user identifiers to remove.
   * @return The count of administrators successfully removed.
   */
  inline int removeAdmins( const VNumberSet& user_ids );

  /**
   * @brief The administrators this group had before its admins' stamp jumped more than a year ahead; nothing when it never did.
   *
   * **Local, never on the wire**: an admins aspect written under a clock
   * years ahead is refused by everybody else, and may have dropped the
   * very admin who signed the one they hold. Once our clock is right
   * again that admin's word must still count here, so the set is kept
   * (GroupManager::asItCounts() reads it, and nothing else does).
   */
  [[nodiscard]] inline const std::optional<VNumberSet>& adminsBeforeJump() const noexcept;
  /** @brief Sets adminsBeforeJump(). */
  inline void setAdminsBeforeJump( const std::optional<VNumberSet>& admins_id );

  // Signatures

  /** @brief Who signed aspect as this group holds it, and the signature -- forwarded unchanged with the aspect; unsigned when a 5.x admin set it or nobody could sign. */
  [[nodiscard]] const GroupAspectSigning::Signature& aspectSignature( GroupAspectSigning::Aspect aspect ) const;
  /** @brief Sets aspectSignature() -- always together with the aspect's own value and timestamp. */
  void setAspectSignature( GroupAspectSigning::Aspect aspect, const GroupAspectSigning::Signature& signature );

  /**
   * @brief The members' keys the members aspect's signer signed, by uuid -- forwarded with the members, never rebuilt from our own pins.
   *
   * **Deliberately stored, not recomputed**: the signature covers the keys
   * its signer held, which may differ from ours (a member it met and we
   * did not), and a forwarder must send exactly what was signed.
   */
  [[nodiscard]] inline const QList<GroupAspectSigning::MemberKeys>& signedMemberKeys() const noexcept;
  /** @brief Sets signedMemberKeys() -- always together with the members and their signature. */
  inline void setSignedMemberKeys( const QList<GroupAspectSigning::MemberKeys>& member_keys );

  // Invitations

  /**
   * @brief The invitations this installation sent for this group, as the inviter keeps them -- local, never on the wire.
   *
   * **Held on the group, persisted in its row**: small, per group, living
   * and dying with it, no query needing them. The merge never touches them
   * (GroupManager copies aspects, not these); a re-add of a group we had
   * left replaces the row whole and drops them -- right, as we were no
   * admin of it any more.
   */
  [[nodiscard]] inline const QList<GroupInvitationRecord>& pendingInvitations() const noexcept;
  /** @brief Sets pendingInvitations(). */
  inline void setPendingInvitations( const QList<GroupInvitationRecord>& records );

  /**
   * @brief When the local user joined this group by accepting an invitation (our clock); invalid for a group we created, or joined otherwise.
   *
   * **Local, never on the wire**: the conversation shows "You joined.
   * Earlier messages are not available." at this point, derived by the UI,
   * no stored message -- membership starts at acceptance.
   */
  [[nodiscard]] inline const QDateTime& joinedByInvitationAt() const noexcept;
  /** @brief Sets joinedByInvitationAt(). */
  inline void setJoinedByInvitationAt( const QDateTime& joined_at );

  /**
   * @brief The stamp of the last GroupNotMember notice taken for this group; invalid for none.
   *
   * **Kept apart from membersLastModified()**: a notice's stamp is an
   * admin's, and set as our members' stamp a clock far ahead would make every
   * later re-add look older. A notice is taken only newer than both, so the
   * one taken is never taken again.
   */
  [[nodiscard]] inline const QDateTime& notMemberNoticeAt() const noexcept;
  /** @brief Sets notMemberNoticeAt(). */
  inline void setNotMemberNoticeAt( const QDateTime& stamp );

  /**
   * @brief Who signed the notice of notMemberNoticeAt(), as a user id here; ID_INVALID for none.
   *
   * Held so a later snapshot can show the notice bogus -- its signer not
   * an admin when it signed (GroupManager::isNoticeShownBogus()).
   */
  [[nodiscard]] inline VNumber notMemberNoticeSigner() const noexcept;
  /** @brief Sets notMemberNoticeSigner(). */
  inline void setNotMemberNoticeSigner( VNumber signer_id ) noexcept;

  /**
   * @brief True while the local user is out of this group by a GroupNotMember notice, not by a leave of its own.
   *
   * **Out as by a leave, unless the notice is shown bogus**: a re-add
   * needs a new invitation, as for a group we left. Snapshots are still
   * looked at, since one may show the notice's signer was no admin when it
   * signed -- an admin our copy still listed after its demotion -- and then
   * its members naming us bring us back (GroupManager::isNoticeShownBogus()).
   * Cleared when we are back, when an admin's newer members leave us out
   * for good, and by our own leave.
   */
  [[nodiscard]] inline bool isRemovedByNotice() const noexcept;
  /** @brief Sets isRemovedByNotice(). */
  inline void setRemovedByNotice( bool removed );

  // Trailing aspects

  /**
   * @brief The trailing aspects this group holds, by id, each as its signer set it -- the group fields added after the four (GroupTrailingAspect).
   *
   * **Held verbatim, known or not**: forwarded with the group, original
   * signature included, persisted in the row; one of an id this build
   * does not read is never applied, and nobody here re-signs it.
   */
  [[nodiscard]] inline const QMap<quint8, GroupTrailingAspect>& trailingAspects() const noexcept;
  /** @brief The trailing aspect of that id as held; one never set -- that id, no timestamp, no value -- when none. */
  [[nodiscard]] GroupTrailingAspect trailingAspect( quint8 aspect ) const;
  /** @brief Sets one trailing aspect whole, under its own id: always as its signer set it, value, timestamp and signature together; one never set (no timestamp) removes that id. */
  void setTrailingAspect( const GroupTrailingAspect& trailing_aspect );
  /** @brief Sets every trailing aspect at once, each under its own id; one never set is left out. */
  void setTrailingAspects( const QMap<quint8, GroupTrailingAspect>& trailing_aspects );
  /** @brief How many trailing aspects of ids this build does not read are held: GroupTrailingAspect::c_maxUnknownAspects at most, kept by whoever merges. */
  [[nodiscard]] int unknownTrailingAspectCount() const;

  /**
   * @brief The group's own rules -- invite contacts by itself, remove members not seen for a while: its Rules trailing aspect, read; off when never set or unreadable.
   *
   * Applied by an installation that administers the group (Core).
   */
  [[nodiscard]] inline const GroupRules& rules() const noexcept;
  /**
   * @brief Sets the rules as a change of this installation's, stamped last_modified: the Rules aspect's value written over the one held, unsigned until the caller signs it.
   *
   * **Over the value held** (GroupRules::toByteArray()): a newer build's
   * version byte and later fields are kept.
   */
  void setRules( const GroupRules& rules, const QDateTime& last_modified );

  // Persistence (local database, not the network wire format)

  /**
   * @brief Serializes the persisted subset of this Group (id, uuid, name, members, admins, each with its own timestamp) for local database storage.
   *
   * **Deliberately narrower than the full object**, mirroring User's own
   * toJsonObject(): avatar()/avatarLastModified()
   * are never included -- base64-into-JSON repeats the same real cost
   * that already keeps Message binary instead of JSON elsewhere in this
   * codebase, and needs its own BLOB-shaped design later. A restart
   * losing the avatar self-heals: a null avatarLastModified() after
   * reload makes the very next incoming GroupPayload (which still carries
   * the real avatar) look strictly newer and get re-adopted automatically.
   * groupType() is also never included -- every persisted row is a
   * CustomGroup by construction, hardcoded back on fromJsonObject(),
   * same "no GroupType on the wire" precedent GroupPayload already
   * established for the identical reason.
   *
   * **usersId()/adminsId() are written as raw local VNumbers, not
   * translated to network uuids** -- unlike GroupPayload (crossing to a
   * different installation, where a VNumber is meaningless), this is the
   * same installation's own local database: a member's VNumber persisted
   * today refers to the exact same users table row tomorrow, precisely
   * because remote-User persistence already keeps that VNumber stable
   * across restarts too. No UserManager lookup needed here.
   */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /**
   * @brief Restores the persisted subset of this Group from a QJsonObject previously produced by toJsonObject().
   */
  void fromJsonObject( const QJsonObject& json );

private:
  VNumber m_id = ID_INVALID;
  QUuid m_privateUuid; // Unique P2P UUID identifier required across the network
  QString m_name;
  QString m_signedName; /**< Empty: name() is the signed name. */
  QString m_color;
  VNumberSet m_usersId;
  VNumberSet m_adminsId;
  std::optional<VNumberSet> m_adminsBeforeJump;
  QDateTime m_nameLastModified;
  QDateTime m_membersLastModified;
  QDateTime m_adminsLastModified;
  UserMedia m_avatar;
  QDateTime m_avatarLastModified;
  GroupAspectSigning::Signature m_aspectSignatures[ static_cast<int>( GroupAspectSigning::Aspect::NumAspects ) ];
  QList<GroupAspectSigning::MemberKeys> m_signedMemberKeys;
  QList<GroupInvitationRecord> m_pendingInvitations;
  QDateTime m_joinedByInvitationAt;
  QDateTime m_notMemberNoticeAt;
  VNumber m_notMemberNoticeSigner = ID_INVALID;
  bool m_removedByNotice{ false };
  QMap<quint8, GroupTrailingAspect> m_trailingAspects;
  GroupRules m_rules; // the Rules trailing aspect, read: kept in step with it
  GroupType m_groupType = DefaultGroup;

};

// Inline Functions
inline bool Group::operator==( const Group& c ) const { return m_id == c.m_id; }
inline const QList<GroupAspectSigning::MemberKeys>& Group::signedMemberKeys() const noexcept { return m_signedMemberKeys; }
inline void Group::setSignedMemberKeys( const QList<GroupAspectSigning::MemberKeys>& member_keys ) { m_signedMemberKeys = member_keys; }
inline const QList<GroupInvitationRecord>& Group::pendingInvitations() const noexcept { return m_pendingInvitations; }
inline void Group::setPendingInvitations( const QList<GroupInvitationRecord>& records ) { m_pendingInvitations = records; }
inline const QDateTime& Group::joinedByInvitationAt() const noexcept { return m_joinedByInvitationAt; }
inline void Group::setJoinedByInvitationAt( const QDateTime& joined_at ) { m_joinedByInvitationAt = joined_at; }
inline const QDateTime& Group::notMemberNoticeAt() const noexcept { return m_notMemberNoticeAt; }
inline void Group::setNotMemberNoticeAt( const QDateTime& stamp ) { m_notMemberNoticeAt = stamp; }
inline VNumber Group::notMemberNoticeSigner() const noexcept { return m_notMemberNoticeSigner; }
inline void Group::setNotMemberNoticeSigner( VNumber signer_id ) noexcept { m_notMemberNoticeSigner = signer_id; }
inline bool Group::isRemovedByNotice() const noexcept { return m_removedByNotice; }
inline void Group::setRemovedByNotice( bool removed ) { m_removedByNotice = removed; }
inline const QMap<quint8, GroupTrailingAspect>& Group::trailingAspects() const noexcept { return m_trailingAspects; }
inline const GroupRules& Group::rules() const noexcept { return m_rules; }
inline bool Group::isValid() const noexcept { return m_id != ID_INVALID && !m_privateUuid.isNull(); }
inline VNumber Group::id() const noexcept { return m_id; }
inline void Group::setId( VNumber new_value ) noexcept { m_id = new_value; }
inline const QUuid& Group::privateUuid() const noexcept { return m_privateUuid; }
inline void Group::setPrivateUuid( const QUuid& new_value ) { m_privateUuid = new_value; }
inline void Group::setName( const QString& new_value ) { m_name = new_value; m_signedName.clear(); }
inline const QString& Group::storedName() const noexcept { return m_name; }
inline const QString& Group::signedName() const noexcept { return m_signedName.isEmpty() ? m_name : m_signedName; }
inline void Group::setSignedName( const QString& signed_name ) { m_signedName = signed_name; }
inline const QString& Group::color() const noexcept { return m_color; }
inline void Group::setColor( const QString& new_value ) { m_color = new_value; }
inline const QDateTime& Group::nameLastModified() const noexcept { return m_nameLastModified; }
inline void Group::setNameLastModified( const QDateTime& new_value ) { m_nameLastModified = new_value; }
inline const QDateTime& Group::membersLastModified() const noexcept { return m_membersLastModified; }
inline void Group::setMembersLastModified( const QDateTime& new_value ) { m_membersLastModified = new_value; }
inline const QDateTime& Group::adminsLastModified() const noexcept { return m_adminsLastModified; }
inline void Group::setAdminsLastModified( const QDateTime& new_value ) { m_adminsLastModified = new_value; }
inline const UserMedia& Group::avatar() const noexcept { return m_avatar; }
inline void Group::setAvatar( const UserMedia& media ) { m_avatar = media; }
inline const QDateTime& Group::avatarLastModified() const noexcept { return m_avatarLastModified; }
inline void Group::setAvatarLastModified( const QDateTime& new_value ) { m_avatarLastModified = new_value; }
inline Group::GroupType Group::groupType() const noexcept { return m_groupType; }
inline void Group::setGroupType( Group::GroupType new_value ) noexcept { m_groupType = new_value; }
inline const VNumberSet& Group::usersId() const noexcept { return m_usersId; }
inline VNumberSet& Group::usersId() noexcept { return m_usersId; }
inline bool Group::addUser( VNumber user_id ) { return m_usersId.add( user_id ); }
inline int Group::addUsers( const VNumberSet& user_ids ) { return m_usersId.add( user_ids ); }
inline bool Group::hasUser( VNumber user_id ) const { return m_usersId.contains( user_id ); }
inline bool Group::hasUsers( const VNumberSet& user_ids ) const { return m_usersId.containsAll( user_ids ); }
inline bool Group::removeUser( VNumber user_id ) { return m_usersId.remove( user_id ); }
inline int Group::removeUsers( const VNumberSet& user_ids ) { return m_usersId.remove( user_ids ); }
inline const VNumberSet& Group::adminsId() const noexcept { return m_adminsId; }
inline VNumberSet& Group::adminsId() noexcept { return m_adminsId; }
inline const std::optional<VNumberSet>& Group::adminsBeforeJump() const noexcept { return m_adminsBeforeJump; }
inline void Group::setAdminsBeforeJump( const std::optional<VNumberSet>& admins_id ) { m_adminsBeforeJump = admins_id; }
inline bool Group::addAdmin( VNumber user_id ) { return m_adminsId.add( user_id ); }
inline int Group::addAdmins( const VNumberSet& user_ids ) { return m_adminsId.add( user_ids ); }
inline bool Group::isAdmin( VNumber user_id ) const { return m_adminsId.contains( user_id ); }
inline bool Group::isAdministeredHere() const { return isAdmin( ID_LOCAL_USER ) && hasUser( ID_LOCAL_USER ); }
inline bool Group::isAdministeredHereWith( VNumber user_id ) const
{
  return m_groupType == CustomGroup && user_id != ID_LOCAL_USER && isAdministeredHere() && hasUser( user_id );
}
inline bool Group::removeAdmin( VNumber user_id ) { return m_adminsId.remove( user_id ); }
inline int Group::removeAdmins( const VNumberSet& user_ids ) { return m_adminsId.remove( user_ids ); }

Q_DECLARE_METATYPE( Group )

#endif // MM_GROUP_H
