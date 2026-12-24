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

#ifndef MM_GROUPMANAGER_H
#define MM_GROUPMANAGER_H

#include "Group.h"

#include <QHash>
#include <QList>

#include <array>

/**
 * @class GroupManager
 * @brief State repository for group/private-chat metadata, and the serverless sync rules for it.
 *
 * There is no server to arbitrate who is right when two peers
 * disagree about a group's name or membership. The rules this class
 * enforces, carried over (and refined) from the legacy codebase's own
 * years-proven approach:
 *
 * - Each of a group's four independently mutable aspects -- name,
 *   member set, admin set, avatar -- is its own last-writer-wins register, timestamped
 *   separately (Group::nameLastModified()/membersLastModified()/adminsLastModified()/avatarLastModified()).
 *   Splitting them avoids one admin's legitimate rename silently discarding
 *   a different admin's legitimate, concurrent, unrelated membership change
 *   (the legacy codebase's single shared timestamp couldn't tell those apart).
 * - Only a group's current administrators may change its name, membership,
 *   or admin set. Enforced here, by checking whether whoever *sent* an
 *   incoming update (an already identity-resolved VNumber, never a claim
 *   inside the payload itself) is an admin *from this peer's own current
 *   point of view* -- a non-admin's forged claim to be one is rejected
 *   outright, since authorization is about who actually sent the network
 *   message, not what the message says.
 * - The very first time this peer ever hears about a given group, it is
 *   adopted only if we accepted an invitation to it (adoption by
 *   invitation replaces trust on first contact) -- or by the old path, a
 *   5.x admin through the bridge or an import, which keeps first-contact
 *   trust (JoinFacts).
 * - A peer whose own admin-set copy is stale can transiently reject a
 *   legitimate admin's change (they don't yet know that admin is one).
 *   This self-heals the same way missed updates always have in BeeBEEP:
 *   whoever next resends the group's current full state (e.g. after this
 *   peer reconnects) carries the caught-up admin set forward.
 * - Two narrow, symmetric exceptions let a non-admin sender act on
 *   themselves alone, nothing else: leaving (a member removing only
 *   themselves from the member set -- "I am no longer here" is
 *   self-evidently true regardless of admin status) and claiming
 *   admin of a group that currently has *no* admin at all (a group can
 *   end up with zero admins if its sole admin leaves -- see leaveGroup())
 *   -- both admin-gated changes would otherwise be permanently
 *   impossible for anyone to make again. Whoever's own self-promotion is
 *   accepted first (by admin timestamp) blocks every later one, since
 *   the group then has a real admin again and the ordinary admin gate
 *   applies. Neither exception permits bundling in any other change.
 *
 * Core hands it a snapshot already translated, with who speaks for each
 * aspect already stated; applyIncomingGroupUpdate() judges it, and is
 * deliberately pure decision logic, built and tested on its own.
 *
 * The default group (see defaultGroup()) is a special case exempt from
 * every rule above: its name and uuid are fixed constants, never gossiped
 * or changed, and setGroup()/applyIncomingGroupUpdate() both refuse to
 * touch it. Its membership is not gossiped either, but -- unlike the rest
 * of this class comment might suggest -- is not purely cosmetic: it reflects
 * who is currently reachable, directly or through a relay, *and willing to
 * participate*, per each peer's
 * own declared UserPreferences::participatesInDefaultChat() (defaulting to
 * "willing" for a peer whose own preferences announcement hasn't arrived
 * yet, matching the legacy codebase's unconditional-inclusion behavior until
 * then). `Core` owns this wiring (`Core::applyDefaultGroupMembership()`,
 * called from `onPeerConnected()`/`onMessageReceived()` and on the tick when
 * a relay's path changes; `onPeerDisconnected()` takes a peer out)
 * by calling `defaultGroup().addUser()`/`removeUser()` directly; no separate
 * API is added here for it since the mutable defaultGroup() accessor
 * already covers it.
 */
class GroupManager
{
public:
  GroupManager();

  // Disable copy and assignment
  GroupManager( const GroupManager& ) = delete;
  GroupManager& operator=( const GroupManager& ) = delete;
  GroupManager( GroupManager&& ) = delete;
  GroupManager& operator=( GroupManager&& ) = delete;

  /** @brief Returns the always-present broadcast group containing every discovered peer. */
  [[nodiscard]] inline const Group& defaultGroup() const noexcept;
  /** @brief Returns the always-present broadcast group (non-const, e.g. to update its membership as peers connect/disconnect). */
  [[nodiscard]] inline Group& defaultGroup() noexcept;

  /**
   * @brief Creates a brand new custom group with the given creator as its sole member and sole admin.
   * @param group_id Local VNumber for the new group; caller-provided (see VNumberManager::newGroupId()).
   * @param group_private_uuid Globally unique network identifier for the new group.
   * @param group_name Initial display name.
   * @param creator_id The local user creating this group -- becomes its first (and, at this point, only) admin.
   * @param color Optional explicit hex color (e.g. "#C08040"); when empty (the default), one is auto-assigned via ColorPalette::pickUnused() exactly as before. Not validated against ColorPalette::all() -- same permissive "caller's own responsibility" treatment updateGroupIdentity()'s color already gets, so a console caller and this one behave identically.
   * @return The newly created, already-stored Group.
   */
  Group createCustomGroup( VNumber group_id, const QUuid& group_private_uuid, const QString& group_name, VNumber creator_id, const QString& color = QString() );

  /**
   * @brief Returns the private 1-to-1 conversation with a given peer, creating it if this is the first time.
   *
   * A private chat's Group id is always the peer's own userId -- it never
   * has an id of its own (a private chat's identity is entirely defined
   * by which two users it is between). Never gossiped over the network:
   * there is nothing to negotiate about a conversation that is always
   * exactly {ID_LOCAL_USER, user_id}, so it carries no admin set and is
   * not touched by applyIncomingGroupUpdate().
   * @param user_id The remote peer this private chat is with.
   */
  Group privateGroupForUser( VNumber user_id );

  /**
   * @brief Adds or overwrites a group's stored metadata directly, bypassing the LWW/admin rules (e.g. loading from storage).
   *
   * A no-op for the default group: its name and uuid are fixed constants
   * that can never be overwritten this way (or any other) -- use
   * defaultGroup().addUser()/removeUser() directly to change who is
   * currently a member.
   */
  void setGroup( const Group& group );

  /** @brief Searches for a group (default or custom/private) by its local id. Returns an invalid Group if not found. */
  [[nodiscard]] Group findGroup( VNumber group_id ) const;

  /** @brief Every group but the default one, custom and private, by local id: what a published copy of the state takes whole (implicitly shared, so the copy costs nothing until the next change here). */
  [[nodiscard]] inline const QHash<VNumber, Group>& groups() const noexcept;

  /**
   * @brief Searches for a group (default or custom/private) by its network uuid. Returns an invalid Group if not found.
   *
   * **Checks the default group's own fixed uuid first**, mirroring
   * UserManager::findUserByUuid()'s own "check local first" precedent --
   * without this, a group snapshot whose uuid happened to spoof the
   * default group's fixed constant would miss here, get minted a brand
   * new custom-group id by whoever resolves it, and sail straight through
   * applyIncomingGroupUpdate() uncaught (which only guards against
   * incoming.id() == ID_DEFAULT_CHAT, never against the uuid that led to
   * it).
   */
  [[nodiscard]] Group findGroupByUuid( const QUuid& group_uuid ) const;

  /** @brief Removes a custom/private group. The default group can never be removed. */
  bool removeGroup( VNumber group_id );

  /**
   * @brief Returns every currently known CustomGroup -- never the default group, never a PrivateGroup.
   *
   * The natural set to walk when deciding which groups to proactively
   * gossip to a newly (re)connected peer (see Core::onPeerConnected()):
   * the default group is never gossiped (its membership is live/derived,
   * not sync'd), and a PrivateGroup is never gossiped either (always
   * exactly {ID_LOCAL_USER, its one other member} by construction,
   * nothing to negotiate).
   */
  [[nodiscard]] QList<Group> customGroups() const;

  /**
   * @brief Applies an incoming group snapshot from an already identity-resolved peer, honoring the LWW timestamps and the admin gate.
   *
   * Never touches the default group (its membership is derived from who is
   * currently connected, not gossiped -- see the class comment). A group
   * this peer has never seen before is adopted outright (trust-on-first-contact);
   * otherwise each of name/members/admins is only overwritten if
   * incoming's own timestamp for that field is strictly newer than the
   * locally stored one AND sender_user_id is currently a recognized admin
   * of the locally stored group -- except for a non-admin sender's own
   * pure self-removal or, when the locally stored group currently has no
   * admin at all, pure self-promotion (see the class comment). A group the
   * local user is no longer a member of (left, or removed by an admin)
   * accepts nothing but a strictly newer snapshot that re-adds the local
   * user, from any sender, taken whole.
   * @param incoming The peer's own view of the group, already uuid-to-VNumber
   * translated by the caller (see class comment on Group::adminsId()/usersId()
   * being local VNumbers, never wire-transmitted directly as such).
   * @param sender_user_id The already-resolved local VNumber of whoever sent this update.
   * @return True if anything about the locally stored group actually changed.
   *
   * **The old path** (JoinFacts::byOldPath): every aspect by its sender,
   * unsigned, a group never seen adopted on first contact -- what the
   * import of an old installation (Core::importLegacyGroups()) still is.
   */
  bool applyIncomingGroupUpdate( const Group& incoming, VNumber sender_user_id );

  /**
   * @brief Who speaks for one aspect of an incoming snapshot -- stated by Core, judged here.
   *
   * The signer whose signature verified (bySignature), or the sender of
   * an unsigned aspect when that sender has no signing key pinned (a 5.x
   * peer through the bridge: today's rule by sender), or nobody
   * (ID_INVALID): an unsigned aspect from a sender that could sign, or a
   * signature that did not verify. Nobody never changes anything.
   */
  struct AspectAuthority
  {
    VNumber userId = ID_INVALID; /**< The local id of whoever speaks for the aspect; ID_INVALID for nobody. */
    bool bySignature = false;    /**< True when userId is a verified signer, false for an unsigned aspect's sender. */
  };

  /**
   * @brief Who speaks for each aspect of an incoming snapshot: the four by GroupAspectSigning::Aspect, each trailing aspect by its id.
   *
   * **One authority per trailing aspect, known or not**: a trailing aspect
   * this build cannot read is judged as any other -- its signature covers
   * the bytes as carried -- and only its application needs to read it.
   */
  struct AspectAuthorities
  {
    std::array<AspectAuthority, static_cast<std::size_t>( GroupAspectSigning::Aspect::NumAspects )> aspects; /**< The four signed in the middle of the snapshot. */
    QHash<quint8, AspectAuthority> trailingAspects; /**< Each trailing aspect of the snapshot, by id; one missing speaks for nobody. */

    /** @brief The authority of one of the four. */
    AspectAuthority& operator[]( GroupAspectSigning::Aspect aspect ) { return aspects[ static_cast<std::size_t>( aspect ) ]; }
    /** @brief The authority of one of the four. */
    [[nodiscard]] const AspectAuthority& operator[]( GroupAspectSigning::Aspect aspect ) const { return aspects[ static_cast<std::size_t>( aspect ) ]; }
    /** @brief The authority of the trailing aspect of that id; nobody when none was stated. */
    [[nodiscard]] AspectAuthority trailing( quint8 aspect ) const { return trailingAspects.value( aspect ); }
  };

  /**
   * @brief What lets a group we do not hold -- or one we left -- in: stated by Core, judged here.
   *
   * **Adoption by invitation replaces trust on first contact**: an
   * acceptance of ours for that group uuid (acceptedAt), or the old path
   * -- a 5.x admin through the bridge, the import of an old installation --
   * which keeps today's first-contact trust.
   *
   * **Only what the inviter herself sends**: a snapshot taken on an
   * acceptance -- the adoption of a group we never held, the re-add to
   * one we left -- must come from inviterId over a proven channel
   * (senderId), whatever its signatures say. Her channel is the
   * invitee's only root of trust, and her copy is her current state: a
   * signature of hers carried by another member proves her word, not
   * her latest word. Within that gate the aspects are judged as any
   * snapshot's. **What it gives up**: a member's copy never brings us
   * in -- only the inviter's completion or her resync does, else a new
   * invitation. An unknown inviter is ID_INVALID, and the acceptance
   * then admits nobody.
   */
  struct JoinFacts
  {
    QDateTime acceptedAt;           /**< When we accepted an invitation to this group (GroupAcceptance::answeredAt); invalid when we hold none. */
    VNumber inviterId = ID_INVALID; /**< Who invited us (GroupAcceptance::inviterUuid, resolved, never minted); ID_INVALID when unknown or with no acceptance. */
    VNumber senderId = ID_INVALID;  /**< Who sent the snapshot, proven -- a direct link, or an E2E envelope from its origin; ID_INVALID when its origin is only a plaintext envelope's claim. */
    bool byOldPath = false;         /**< The snapshot comes the old way: a 5.x peer through the bridge, or an import. */
  };

  /**
   * @brief True when a snapshot that would bring us in -- of a group we never held, or left -- may be looked at at all: it comes the old path, or it names us and is from the inviter herself.
   *
   * Asked by Core before translating it, so anyone else's mints no
   * group and no placeholder member; the same facts are judged again
   * in applyIncomingGroupUpdate().
   */
  [[nodiscard]] static bool mayLookAtSnapshotToJoin( const JoinFacts& join_facts, bool names_us ) noexcept;

  /**
   * @brief True when the snapshot may be taken on our acceptance: its proven sender is the inviter herself -- or it comes the old path.
   *
   * The whole gate for adoption by invitation, asked in both branches that
   * take an acceptance and, through mayLookAtSnapshotToJoin(), by Core
   * before translating.
   */
  [[nodiscard]] static bool isFromTheInviter( const JoinFacts& join_facts ) noexcept;

  /**
   * @brief True when our copy takes snapshots as a member's: it names us, or we are out of it by a GroupNotMember notice.
   *
   * **A notice keeps the copy looked at, not open**: its snapshots are
   * judged by applyIncomingGroupUpdate(), where one naming us brings us
   * back only by a new invitation -- or when it shows the notice bogus
   * (isNoticeShownBogus()). Asked by Core before it looks at a snapshot
   * and before it asks a peer for one.
   */
  [[nodiscard]] static bool takesSnapshotsAsAMember( const Group& local ) noexcept;

  /**
   * @brief True when the incoming snapshot shows that the GroupNotMember notice that took us out of local was not an admin's: its signer was no admin when it signed.
   *
   * The admins as they will stand once the snapshot is applied -- its own
   * when newer and spoken for by an admin of ours, else ours -- leave the
   * signer out, and are stamped before the notice: the demoted admin our
   * copy still listed. **Unknown errs to consent**: a signer still an
   * admin, one dropped by admins stamped after the notice, or no signer
   * held, is a real removal, and a re-add then needs a new invitation.
   * The one place that decides it; false for a copy not out by a notice.
   */
  [[nodiscard]] static bool isNoticeShownBogus( const Group& local, const Group& incoming, const AspectAuthorities& authorities );

  /** @brief What an incoming snapshot did: whether anything changed, how many newer aspects nobody spoke for (a signature missing or not verifying), and what it did about joining. */
  struct UpdateOutcome
  {
    bool changed = false;
    int refusedAspects = 0;
    bool joinedByInvitation = false; /**< A group adopted, or re-added to, on the strength of our acceptance. */
    bool adoptionRefused = false;    /**< A group we do not hold, or left, named us and was not let in: no acceptance, one older than our leave, or a snapshot the inviter herself did not send. */
    int farFutureStamps = 0;         /**< Aspects whose stamp was past stampCeiling(): taken as not newer, never applied. */
  };

  /**
   * @brief Applies an incoming snapshot aspect by aspect, each judged against who speaks for it -- the gate by signer.
   *
   * **Last-writer-wins first, authority second**: an aspect that is not
   * newer than ours is ignored before its authority is looked at, so a
   * stale or unsigned copy in a resync is never a refusal. A newer aspect
   * then applies when its authority is in this node's **own current**
   * admin set (as it stood before this snapshot), or for the two shapes a
   * non-admin may speak for: the members aspect removing exactly its
   * authority (a leave), the admins aspect naming only its authority
   * while the group has no admin (the recovery claim). An aspect applies
   * with its signature and, for the members, the keys it signs. **Each
   * aspect alone**: a leave bundled with a rename applies the leave,
   * never the rename -- the rename has an authority of its own to answer
   * to. A never-seen group is adopted when its members aspect has an
   * authority, and a signed one must be in the snapshot's own admin
   * set -- and only by invitation or the old path (below); a group we are
   * not a member of takes only a newer re-add of us, whole, from any
   * authority, with the same condition.
   *
   * **The trailing aspects are judged the same way, known or not**: newer
   * first, then an authority among the admins as they stood before the
   * snapshot -- no leave, no claim for them -- and taken whole, verbatim.
   * Our copy holds at most GroupTrailingAspect::c_maxUnknownAspects of
   * ids this build does not read; a new one past that is dropped.
   * @param incoming The snapshot, already uuid-to-VNumber translated, its signatures and member keys set.
   *
   * **Adoption by invitation**: a never-seen group is adopted only when
   * it names us and we accepted an invitation to it -- or by the old path
   * (JoinFacts::byOldPath), with today's first-contact trust. A group we
   * left takes a re-add only with an acceptance of ours newer than our
   * leave (its membersLastModified), or by the old path: a replayed old
   * acceptance never brings us back. Either way the snapshot must come
   * from the inviter herself (isFromTheInviter()): anyone else's is
   * refused (adoptionRefused), whatever it signs, and the acceptance is
   * kept for hers -- a member's copy never brings us in.
   * @param authorities Who speaks for each aspect -- see AspectAuthority.
   * @param join_facts What lets a group we do not hold, or left, in -- see JoinFacts.
   * @return Whether anything changed, how many newer aspects had no authority, and what it did about joining.
   */
  UpdateOutcome applyIncomingGroupUpdate( const Group& incoming, const AspectAuthorities& authorities, const JoinFacts& join_facts );

  /**
   * @brief The latest aspect stamp applyIncomingGroupUpdate() takes: one past it is not newer, whoever signed it.
   *
   * **Why**: a stamp at the top of the date range has no millisecond
   * after it, so an admin who signed one would own that aspect for ever,
   * no later admin's change ever newer. Core sets it before each update
   * from its own clock, years ahead (`GroupsConfig::aspectStampFutureYears`),
   * and leaves it invalid -- no ceiling -- while that clock looks wrong:
   * an ordinary wrong clock never refuses an honest stamp.
   * @param ceiling The latest stamp taken; invalid for none.
   */
  inline void setStampCeiling( const QDateTime& ceiling ) { m_stampCeiling = ceiling; }
  /** @brief See setStampCeiling(). */
  [[nodiscard]] inline const QDateTime& stampCeiling() const noexcept { return m_stampCeiling; }

  /**
   * @brief The latest stamp that counts in our own copy of a group: one past it is no stamp, as it already is for everybody else.
   *
   * **Why**: a copy written while our clock was years ahead is refused by
   * the others, and would refuse theirs for as long. Core sets it with
   * setStampCeiling(), under a stricter condition: only with a clock that
   * cannot be far behind, or good stamps would look years ahead.
   * @param ceiling The latest stamp that counts; invalid for none.
   */
  inline void setHeldStampCeiling( const QDateTime& ceiling ) { m_heldStampCeiling = ceiling; }
  /** @brief See setHeldStampCeiling(). */
  [[nodiscard]] inline const QDateTime& heldStampCeiling() const noexcept { return m_heldStampCeiling; }

  /**
   * @brief Our copy of a group as it counts against an incoming one: every stamp past heldStampCeiling() taken for none, the rest untouched.
   *
   * Only for judging, never to store or show: the values stay as held
   * until something replaces them. With the admins' stamp past the
   * ceiling, the admins are those of before it (Group::adminsBeforeJump())
   * when known.
   */
  [[nodiscard]] Group asItCounts( const Group& local ) const;

  /**
   * @brief asItCounts(), but a group we are out of stays as held for a join by the old path.
   *
   * **A leave is a consent withdrawn**: a 5.x peer sends its group again
   * at any time and asks nobody, so a leave stamped far ahead must still
   * stand against it. An invitation we accept is our own word, and counts.
   */
  [[nodiscard]] Group asItCounts( const Group& local, const JoinFacts& join_facts ) const;

  /** @brief True when some stamp of our copy is past heldStampCeiling(): the others refused that value, and hold another. */
  [[nodiscard]] bool holdsAStampPastTheCeiling( const Group& local ) const;

  /** @brief True when incoming's aspect carries a timestamp strictly newer than local's (or local holds none) -- the last-writer-wins test, asked before anything else. */
  [[nodiscard]] static bool isNewer( const Group& local, const Group& incoming, GroupAspectSigning::Aspect aspect );
  /** @brief The same test for a trailing aspect: incoming's timestamp strictly newer than local's aspect of that id, or local holds none. */
  [[nodiscard]] static bool isNewer( const Group& local, const GroupTrailingAspect& incoming );

private:
  /** Takes every stamp of group past ceiling for no stamp, a trailing aspect past it out; returns how many. */
  static int withoutStampsPast( const QDateTime& ceiling, Group& group );

  Group m_defaultGroup;
  QHash<VNumber, Group> m_groups;

  QDateTime m_stampCeiling; /**< See setStampCeiling(); invalid: none. */
  QDateTime m_heldStampCeiling; /**< See setHeldStampCeiling(); invalid: none. */
};

// Inline Functions
inline const Group& GroupManager::defaultGroup() const noexcept { return m_defaultGroup; }
inline Group& GroupManager::defaultGroup() noexcept { return m_defaultGroup; }
inline const QHash<VNumber, Group>& GroupManager::groups() const noexcept { return m_groups; }

#endif // MM_GROUPMANAGER_H
