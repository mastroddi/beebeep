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

#include "GroupManager.h"
#include "ColorPalette.h"
#include "DefaultChatName.h"
#include "GroupPayload.h"

#include <QStringList>

#include <algorithm>

namespace
{

/**
 * Fixed forever, identical on every installation -- unlike a custom
 * group's uuid, this one is never gossiped or matched against anything,
 * but a hardcoded protocol-level constant is still the right choice for
 * consistency with the rest of the codebase (see LocalIdentity's own fixed
 * namespace uuid): the one conversation every BeeBEEP install has
 * shouldn't be the one thing whose identifier looks different on every
 * single peer for no functional reason. Generated once, must never change.
 */
const QUuid c_defaultGroupUuid( QStringLiteral( "{2f6a9a0e-2d0a-4b57-8b8e-6a6f0e6d6a2f}" ) );

/** How far an admins stamp must move for the set before it to be kept: the least GroupsConfig::aspectStampFutureYears can be, so no stamp past a ceiling escapes it. */
constexpr int c_adminsJumpYears = 1;

/**
 * A non-admin is trusted for exactly one thing about the members:
 * leaving the group itself -- "I am no longer a member" is
 * self-evidently true regardless of admin status. Detected narrowly, not
 * just "membership shrank by one": local's members minus the authority
 * must equal incoming's exactly. **The members aspect alone**: the other
 * aspects have authorities of their own, so a leave does not need
 * "nothing else may differ" -- a rename in the same snapshot is judged
 * by its own authority and, from a non-admin, ignored. A leaving admin's
 * removal from the admins is an admins aspect it signs as the admin it
 * still is (Core::leaveGroup()).
 */
bool isSelfRemoval( const Group& local, const Group& incoming, VNumber authority_id )
{
  if( !local.hasUser( authority_id ) || incoming.hasUser( authority_id ) )
    return false; // not a "removed themselves" shape at all

  VNumberSet expected_members = local.usersId();
  expected_members.remove( authority_id );
  return incoming.usersId() == expected_members;
}

/**
 * A non-admin is trusted for exactly one other thing, symmetric to the
 * leave above: claiming admin of a group that currently has *no* admin at
 * all -- the recovery path for a group whose sole admin left
 * (Core::leaveGroup() never checks whether it was leaving the last one).
 * The caller asks only while the admin set is genuinely empty; once
 * anyone's claim is accepted the ordinary gate blocks every later one.
 * The admins aspect alone, naming exactly its authority, a member.
 */
bool isSelfPromotion( const Group& local, const Group& incoming, VNumber authority_id )
{
  return local.hasUser( authority_id ) && incoming.adminsId() == VNumberSet{ authority_id };
}

/** Empties one aspect of a group being adopted, as if never set: no value, no timestamp, no signature. */
void clearAspect( Group& group, GroupAspectSigning::Aspect aspect )
{
  if( aspect == GroupAspectSigning::Aspect::Name )
  {
    group.setName( QString() );
    group.setColor( QString() );
    group.setNameLastModified( QDateTime() );
  }
  else if( aspect == GroupAspectSigning::Aspect::Avatar )
  {
    group.setAvatar( UserMedia() );
    group.setAvatarLastModified( QDateTime() );
  }
  group.setAspectSignature( aspect, GroupAspectSigning::Signature() );
}

/**
 * Keeps the admins of before in group when their stamp jumps years ahead (Group::adminsBeforeJump()), and forgets them
 * when it comes back. Told without a clock, as ours may be the wrong one; a year's jump of an honest group keeps a set
 * nobody reads, since it is read only under a stamp past the ceiling, and the jump into that one renews it.
 */
void noteAdminsJump( Group& group, const VNumberSet& admins_before, const QDateTime& stamp_before, const QDateTime& new_stamp )
{
  if( !stamp_before.isValid() || !new_stamp.isValid() )
    return;
  if( new_stamp > stamp_before.addYears( c_adminsJumpYears ) )
    group.setAdminsBeforeJump( admins_before );
  else if( new_stamp < stamp_before )
    group.setAdminsBeforeJump( std::nullopt );
}

/** Takes one aspect of incoming whole -- value, timestamp, signature, and for the members the keys it signs. */
void copyAspect( Group& local, const Group& incoming, GroupAspectSigning::Aspect aspect )
{
  switch( aspect )
  {
  case GroupAspectSigning::Aspect::Name:
    local.setName( incoming.storedName() );
    local.setSignedName( incoming.signedName() );
    local.setColor( incoming.color() ); // bundled with name -- see Group::color()'s own comment
    local.setNameLastModified( incoming.nameLastModified() );
    break;
  case GroupAspectSigning::Aspect::Members:
    // Raw assignment, never setUsers(): its ensureLocalUser() would
    // silently re-add ID_LOCAL_USER even when an admin-authorized snapshot
    // genuinely omits it, which is exactly what
    // Core::rejectStrayGroupMessage()'s corrective resend relies on -- the
    // local user really was removed, and an admin saying so must stick.
    local.usersId() = incoming.usersId();
    local.setMembersLastModified( incoming.membersLastModified() );
    local.setSignedMemberKeys( incoming.signedMemberKeys() );
    break;
  case GroupAspectSigning::Aspect::Admins:
    noteAdminsJump( local, local.adminsId(), local.adminsLastModified(), incoming.adminsLastModified() );
    local.adminsId() = incoming.adminsId();
    local.setAdminsLastModified( incoming.adminsLastModified() );
    break;
  case GroupAspectSigning::Aspect::Avatar:
    local.setAvatar( incoming.avatar() );
    local.setAvatarLastModified( incoming.avatarLastModified() );
    break;
  case GroupAspectSigning::Aspect::NumAspects:
    return;
  }
  local.setAspectSignature( aspect, incoming.aspectSignature( aspect ) );
}

/**
 * The one update a group the local user is no longer a member of accepts
 * (they left it, Core::leaveGroup(), or an admin removed them): a
 * snapshot that names the local user again with a strictly newer
 * membership timestamp. **Deliberately taken whole and from any sender**,
 * not through the admin gate: nobody sends a non-member the group's later
 * changes, so the local admin set is stale by construction -- whoever
 * re-adds us may have become an admin after we left. That is the same
 * trust a never-seen group gets on first contact. Everything else
 * addressed to a non-member group is ignored.
 */
bool applyReAddOfLocalUser( Group& local, const Group& incoming )
{
  // That it is newer than our leave, the caller has already asked.
  if( !incoming.hasUser( ID_LOCAL_USER ) )
    return false;

  local = incoming;
  return true;
}

} // anonymous namespace

GroupManager::GroupManager()
{
  m_defaultGroup = Group( ID_DEFAULT_CHAT, c_defaultGroupUuid, DefaultChatName::title() );
  m_defaultGroup.setGroupType( Group::DefaultGroup );
  m_defaultGroup.usersId().ensureLocalUser();
}

Group GroupManager::createCustomGroup( VNumber group_id, const QUuid& group_private_uuid, const QString& group_name, VNumber creator_id, const QString& color )
{
  Group group( group_id, group_private_uuid, group_name );
  group.setGroupType( Group::CustomGroup );
  group.addUser( creator_id );
  group.usersId().ensureLocalUser();
  group.addAdmin( creator_id );

  if( !color.isEmpty() )
  {
    group.setColor( color );
  }
  else
  {
    // Generate-once-at-creation, same idiom LocalUserStore uses for the
    // local user's own color -- see Group::color()'s own doc comment on why
    // this isn't a fifth independently-versioned aspect. Distinct from
    // every other CustomGroup this instance already knows about, not from
    // any user's own color -- groups and users are never compared
    // side by side in a way that needs cross-pool distinctness.
    QStringList used_colors;
    for( const Group& existing_group : std::as_const( m_groups ) )
      used_colors.append( existing_group.color() );
    group.setColor( ColorPalette::pickUnused( used_colors ) );
  }

  m_groups.insert( group_id, group );
  return group;
}

Group GroupManager::privateGroupForUser( VNumber user_id )
{
  auto it = m_groups.find( user_id );
  if( it != m_groups.end() && it.value().groupType() == Group::PrivateGroup )
    return it.value();

  Group group( user_id, QUuid::createUuid(), QString() );
  group.setGroupType( Group::PrivateGroup );
  group.addUser( user_id );
  group.usersId().ensureLocalUser();
  // A private chat is never gossiped or admin-gated -- it is always
  // exactly {ID_LOCAL_USER, user_id} by construction, nothing to
  // negotiate -- so its admin set is deliberately left empty.

  m_groups.insert( user_id, group );
  return group;
}

void GroupManager::setGroup( const Group& group )
{
  if( !group.isValid() || group.id() == ID_DEFAULT_CHAT )
    return;

  Group kept = group;
  if( const auto it = m_groups.constFind( group.id() ); it != m_groups.constEnd() )
    noteAdminsJump( kept, it.value().adminsId(), it.value().adminsLastModified(), group.adminsLastModified() );
  m_groups.insert( group.id(), kept );
}

Group GroupManager::findGroup( VNumber group_id ) const
{
  if( group_id == ID_DEFAULT_CHAT )
    return m_defaultGroup;

  return m_groups.value( group_id );
}

Group GroupManager::findGroupByUuid( const QUuid& group_uuid ) const
{
  if( group_uuid.isNull() )
    return Group();

  if( m_defaultGroup.privateUuid() == group_uuid )
    return m_defaultGroup;

  for( const Group& group : m_groups )
  {
    if( group.privateUuid() == group_uuid )
      return group;
  }

  return Group();
}

bool GroupManager::removeGroup( VNumber group_id )
{
  if( group_id == ID_DEFAULT_CHAT )
    return false;

  return m_groups.remove( group_id );
}

QList<Group> GroupManager::customGroups() const
{
  QList<Group> result;
  for( const Group& group : m_groups )
  {
    if( group.groupType() == Group::CustomGroup )
      result.append( group );
  }
  return result;
}

bool GroupManager::applyIncomingGroupUpdate( const Group& incoming, VNumber sender_user_id )
{
  AspectAuthorities authorities;
  authorities.aspects.fill( AspectAuthority{ sender_user_id, false } );
  for( const GroupTrailingAspect& trailing_aspect : incoming.trailingAspects() )
    authorities.trailingAspects.insert( trailing_aspect.aspect, AspectAuthority{ sender_user_id, false } );
  JoinFacts old_path;
  old_path.byOldPath = true;
  return applyIncomingGroupUpdate( incoming, authorities, old_path ).changed;
}

bool GroupManager::mayLookAtSnapshotToJoin( const JoinFacts& join_facts, bool names_us ) noexcept
{
  // A snapshot not naming us is nobody's invitation (a member's, before
  // the inviter's); with no acceptance inviterId is ID_INVALID.
  return join_facts.byOldPath || ( names_us && join_facts.acceptedAt.isValid() && isFromTheInviter( join_facts ) );
}

bool GroupManager::isFromTheInviter( const JoinFacts& join_facts ) noexcept
{
  // The inviter herself and no one else: any member holds the group's
  // uuid, the adopted admin set is the root of every later judgement, and
  // the acceptance is spent on the first snapshot let in. An unknown
  // inviter, or a sender only claimed, is ID_INVALID and admits nobody.
  return join_facts.byOldPath || ( join_facts.senderId != ID_INVALID && join_facts.senderId == join_facts.inviterId );
}

int GroupManager::withoutStampsPast( const QDateTime& ceiling, Group& group )
{
  if( !ceiling.isValid() )
    return 0;
  int past = 0;
  const auto past_ceiling = [ &ceiling, &past ]( const QDateTime& stamp )
  {
    const bool is_past = stamp.isValid() && stamp > ceiling;
    past += is_past ? 1 : 0;
    return is_past;
  };
  if( past_ceiling( group.nameLastModified() ) )
    group.setNameLastModified( QDateTime() );
  if( past_ceiling( group.membersLastModified() ) )
    group.setMembersLastModified( QDateTime() );
  if( past_ceiling( group.adminsLastModified() ) )
    group.setAdminsLastModified( QDateTime() );
  if( past_ceiling( group.avatarLastModified() ) )
    group.setAvatarLastModified( QDateTime() );
  QMap<quint8, GroupTrailingAspect> trailing_aspects = group.trailingAspects();
  const qsizetype before = trailing_aspects.size();
  trailing_aspects.removeIf( [ &past_ceiling ]( const QMap<quint8, GroupTrailingAspect>::iterator it ) { return past_ceiling( it.value().lastModified ); } );
  if( trailing_aspects.size() != before )
    group.setTrailingAspects( trailing_aspects );
  return past;
}

Group GroupManager::asItCounts( const Group& local ) const
{
  Group counted = local;
  const bool admins_past = m_heldStampCeiling.isValid() && local.adminsLastModified().isValid() && local.adminsLastModified() > m_heldStampCeiling;
  static_cast<void>( withoutStampsPast( m_heldStampCeiling, counted ) );
  if( admins_past && local.adminsBeforeJump() )
    counted.adminsId() = *local.adminsBeforeJump();
  if( m_heldStampCeiling.isValid() && local.notMemberNoticeAt().isValid() && local.notMemberNoticeAt() > m_heldStampCeiling )
    counted.setNotMemberNoticeAt( QDateTime() );
  return counted;
}

Group GroupManager::asItCounts( const Group& local, const JoinFacts& join_facts ) const
{
  return join_facts.byOldPath && !local.hasUser( ID_LOCAL_USER ) ? local : asItCounts( local );
}

bool GroupManager::holdsAStampPastTheCeiling( const Group& local ) const
{
  Group counted = local;
  return withoutStampsPast( m_heldStampCeiling, counted ) > 0;
}

bool GroupManager::isNewer( const Group& local, const Group& incoming, GroupAspectSigning::Aspect aspect )
{
  const auto newer = []( const QDateTime& local_stamp, const QDateTime& incoming_stamp )
  {
    return incoming_stamp.isValid() && ( !local_stamp.isValid() || incoming_stamp > local_stamp );
  };

  switch( aspect )
  {
  case GroupAspectSigning::Aspect::Name:    return newer( local.nameLastModified(), incoming.nameLastModified() );
  case GroupAspectSigning::Aspect::Members: return newer( local.membersLastModified(), incoming.membersLastModified() );
  case GroupAspectSigning::Aspect::Admins:  return newer( local.adminsLastModified(), incoming.adminsLastModified() );
  case GroupAspectSigning::Aspect::Avatar:  return newer( local.avatarLastModified(), incoming.avatarLastModified() );
  case GroupAspectSigning::Aspect::NumAspects: break;
  }
  return false;
}

bool GroupManager::isNewer( const Group& local, const GroupTrailingAspect& incoming )
{
  const QDateTime local_stamp = local.trailingAspect( incoming.aspect ).lastModified;
  return incoming.lastModified.isValid() && ( !local_stamp.isValid() || incoming.lastModified > local_stamp );
}

bool GroupManager::takesSnapshotsAsAMember( const Group& local ) noexcept
{
  return local.hasUser( ID_LOCAL_USER ) || local.isRemovedByNotice();
}

bool GroupManager::isNoticeShownBogus( const Group& local, const Group& incoming, const AspectAuthorities& authorities )
{
  using Aspect = GroupAspectSigning::Aspect;
  const VNumber signer_id = local.notMemberNoticeSigner();
  if( !local.isRemovedByNotice() || local.hasUser( ID_LOCAL_USER ) || signer_id == ID_INVALID || !local.notMemberNoticeAt().isValid() )
    return false;
  const AspectAuthority admins = authorities[ Aspect::Admins ];
  const bool admins_applied = isNewer( local, incoming, Aspect::Admins ) && admins.userId != ID_INVALID && local.adminsId().contains( admins.userId );
  const Group& admins_from = admins_applied ? incoming : local;
  return !admins_from.adminsId().contains( signer_id )
         && admins_from.adminsLastModified().isValid() && admins_from.adminsLastModified() < local.notMemberNoticeAt();
}

GroupManager::UpdateOutcome GroupManager::applyIncomingGroupUpdate( const Group& received, const AspectAuthorities& authorities, const JoinFacts& join_facts )
{
  using Aspect = GroupAspectSigning::Aspect;
  const auto authority_of = [ &authorities ]( Aspect aspect ) { return authorities[ aspect ]; };

  UpdateOutcome outcome;
  if( !received.isValid() || received.id() == ID_DEFAULT_CHAT )
    return outcome;
  // A stamp past the ceiling is taken as no stamp: never newer, never applied.
  Group incoming = received;
  outcome.farFutureStamps = withoutStampsPast( m_stampCeiling, incoming );
  // **Refused whole, as a reader would**: a members list past the bound is
  // one no node can send on. Unreachable from the wire (the decode refuses
  // it first); kept as the model's own guard.
  if( incoming.usersId().size() > GroupPayload::c_maxMembers )
  {
    outcome.refusedAspects = 1;
    return outcome;
  }

  auto it = m_groups.find( incoming.id() );
  if( it == m_groups.end() )
  {
    // Never seen this group before: adopted by invitation -- it names us
    // and we accepted an invitation to it -- or by the old path, whose
    // first-contact trust stays. Its members speak by an admin's
    // signature or by the sender rule (trust on the sender over a proven
    // link): the acceptance is the consent, not the proof. Through its
    // members aspect either way: someone must speak for it, and a signer
    // must be one of the admins the snapshot itself names.
    const AspectAuthority members = authority_of( Aspect::Members );
    const AspectAuthority admins = authority_of( Aspect::Admins );
    const bool by_invitation = !join_facts.byOldPath && join_facts.acceptedAt.isValid() && incoming.hasUser( ID_LOCAL_USER );
    if( !by_invitation && !join_facts.byOldPath )
    {
      outcome.adoptionRefused = incoming.hasUser( ID_LOCAL_USER ); // a snapshot not naming us is nobody's invitation: ignored, not counted
      return outcome;
    }
    // From the inviter herself, whatever it signs: the admin set
    // adopted here judges every later aspect.
    if( !isFromTheInviter( join_facts ) )
    {
      outcome.adoptionRefused = true;
      return outcome;
    }
    if( members.userId == ID_INVALID )
    {
      outcome.refusedAspects = 1;
      return outcome;
    }
    // A signer must be one of the admins the snapshot names -- and that list
    // must itself be an admin's word, or anyone could name themselves.
    if( members.bySignature && ( !incoming.isAdmin( members.userId ) || admins.userId == ID_INVALID || !incoming.isAdmin( admins.userId ) ) )
    {
      outcome.refusedAspects = admins.userId == ID_INVALID ? 1 : 0;
      return outcome;
    }

    // Each aspect alone here too: one nobody speaks for is left out, not
    // taken on the members' word -- the next resync brings it signed.
    Group adopted = incoming;
    for( const Aspect aspect : { Aspect::Name, Aspect::Avatar } )
    {
      if( authority_of( aspect ).userId != ID_INVALID || !isNewer( Group(), incoming, aspect ) )
        continue;
      ++outcome.refusedAspects;
      clearAspect( adopted, aspect );
    }
    QMap<quint8, GroupTrailingAspect> adopted_trailing_aspects;
    for( const GroupTrailingAspect& trailing_aspect : incoming.trailingAspects() )
    {
      if( !isNewer( Group(), trailing_aspect ) )
        continue; // never set: nothing to adopt
      if( authorities.trailing( trailing_aspect.aspect ).userId == ID_INVALID )
      {
        ++outcome.refusedAspects;
        continue;
      }
      adopted_trailing_aspects.insert( trailing_aspect.aspect, trailing_aspect );
    }
    adopted.setTrailingAspects( adopted_trailing_aspects );

    m_groups.insert( incoming.id(), adopted );
    outcome.changed = true;
    outcome.joinedByInvitation = by_invitation;
    return outcome;
  }

  Group& local = it.value();
  // What our copy is worth against this snapshot: a stamp of ours past the
  // ceiling is no stamp either, or the two copies would refuse each other
  // for ever.
  const Group held = asItCounts( local, join_facts );
  // Out by a notice is out as by a leave -- unless this snapshot shows the
  // notice bogus, and then it is judged as a member's copy would be.
  if( !local.hasUser( ID_LOCAL_USER ) && !isNoticeShownBogus( local, incoming, authorities ) )
  {
    if( !isNewer( held, incoming, Aspect::Members ) )
      return outcome;
    if( !incoming.hasUser( ID_LOCAL_USER ) )
    {
      // Not a re-add: nothing for a group we left. Out by a notice, an
      // admin's newer members without us make it out for good.
      const AspectAuthority members = authority_of( Aspect::Members );
      if( local.isRemovedByNotice() && members.userId != ID_INVALID && held.adminsId().contains( members.userId ) )
      {
        local.setRemovedByNotice( false );
        outcome.changed = true;
      }
      return outcome;
    }
    // A re-add needs a new invitation: an acceptance of ours newer than
    // our leave -- the membership stamp our leave, or the admin's removal
    // of us, left on our copy. A dishonest admin replaying an old
    // acceptance gains nothing here: our leave is newer.
    const bool by_invitation = !join_facts.byOldPath && join_facts.acceptedAt.isValid()
                               && ( !held.membersLastModified().isValid() || join_facts.acceptedAt > held.membersLastModified() );
    if( !by_invitation && !join_facts.byOldPath )
    {
      outcome.adoptionRefused = true;
      return outcome;
    }
    // From the inviter herself, as for a never-seen group.
    if( !isFromTheInviter( join_facts ) )
    {
      outcome.adoptionRefused = true;
      return outcome;
    }
    if( authority_of( Aspect::Members ).userId == ID_INVALID )
    {
      outcome.refusedAspects = 1;
      return outcome;
    }
    // The notice taken stays known: its replay must never take us out again.
    const QDateTime notice_at = local.notMemberNoticeAt();
    const VNumber notice_signer = local.notMemberNoticeSigner();
    outcome.changed = applyReAddOfLocalUser( local, incoming );
    if( outcome.changed )
    {
      local.setNotMemberNoticeAt( notice_at );
      local.setNotMemberNoticeSigner( notice_signer );
    }
    outcome.joinedByInvitation = outcome.changed && by_invitation;
    return outcome;
  }

  // Judged against the admin set as it stood before this snapshot: an
  // admins aspect in the same snapshot must not vouch for its siblings.
  const VNumberSet admins_before = held.adminsId();

  for( int index = 0; index < static_cast<int>( Aspect::NumAspects ); ++index )
  {
    const Aspect aspect = static_cast<Aspect>( index );
    if( !isNewer( held, incoming, aspect ) )
      continue; // last-writer-wins first: a stale copy is never judged, never refused

    const AspectAuthority authority = authority_of( aspect );
    if( authority.userId == ID_INVALID )
    {
      ++outcome.refusedAspects;
      continue;
    }

    const bool is_admin = admins_before.contains( authority.userId );
    const bool is_leave = aspect == Aspect::Members && isSelfRemoval( local, incoming, authority.userId );
    const bool is_claim = aspect == Aspect::Admins && admins_before.isEmpty() && isSelfPromotion( local, incoming, authority.userId );
    if( !is_admin && !is_leave && !is_claim )
      continue; // a member speaking for what only an admin may: ignored, as always

    copyAspect( local, incoming, aspect );
    if( aspect == Aspect::Members )
      local.setRemovedByNotice( false ); // an admin's members decide now: back in, or out for good
    outcome.changed = true;
  }

  // The trailing aspects, each alone and alike, known or not: only an
  // admin's word -- no leave, no claim -- taken verbatim, so it travels on
  // with its own signature. One never applied here is still kept.
  for( const GroupTrailingAspect& trailing_aspect : incoming.trailingAspects() )
  {
    if( !isNewer( held, trailing_aspect ) )
      continue; // last-writer-wins first, as for the four

    const AspectAuthority authority = authorities.trailing( trailing_aspect.aspect );
    if( authority.userId == ID_INVALID )
    {
      ++outcome.refusedAspects;
      continue;
    }
    if( !admins_before.contains( authority.userId ) )
      continue; // a member speaking for what only an admin may: ignored, as always

    const bool held = local.trailingAspects().contains( trailing_aspect.aspect );
    if( !held && !trailing_aspect.isKnown() && local.unknownTrailingAspectCount() >= GroupTrailingAspect::c_maxUnknownAspects )
      continue; // our copy holds no more of what this build cannot read
    local.setTrailingAspect( trailing_aspect );
    outcome.changed = true;
  }

  return outcome;
}
