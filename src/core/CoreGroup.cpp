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

/**
 * @file CoreGroup.cpp
 * @brief Core member implementations for CustomGroup creation, admin-gated
 * editing/membership, and incoming Group snapshot handling.
 *
 * Split out of Core.cpp, which had grown too large, purely by topic --
 * same single Core class, same Core.h, no behavior change. See
 * CoreUser.cpp/CoreConnection.cpp/CoreChat.cpp for the other three slices.
 */

#include "Core.h"
#include "GroupNotMemberPayload.h"
#include "Ed25519Utils.h"
#include "ChatMessagePayload.h"
#include "GroupDigest.h"
#include "GroupDigestPayload.h"
#include "GroupMemberNames.h"
#include "GroupPayload.h"
#include "GroupRequestPayload.h"
#include "IdentityCardsPayload.h"
#include "LastWriterStamp.h"
#include "Log.h"
#include "LogText.h"
#include "PngImage.h"
#include "TextRules.h"

#include <QCryptographicHash>
#include <algorithm>
#include <optional>
#include <QDateTime>
#include <QDebug>
#include <QHash>
#include <QSet>

namespace
{

/** The least time between two snapshots of one group answering one peer's GroupRequests, and between two of ours asking one peer for one group: neither side can make the other loop. CPU and bytes, not network tuning. */
constexpr qint64 c_minMsecsBetweenGroupAnswers = 60 * 1000;

/** How many members online are asked for a group whose stamps of ours nobody takes: one may hold a stale copy, all of them would answer with the same. */
constexpr int c_peersAskedForAFarStampGroup = 3;

/** How long past c_minMsecsBetweenGroupAnswers the second request waits: the peer's minute began after ours. */
constexpr qint64 c_farStampAskSlackMsecs = 5 * 1000;

/** The trailing aspect that tells the names of who has no card. */
constexpr quint8 c_memberNamesAspect = static_cast<quint8>( GroupAspectSigning::TrailingAspect::MemberNames );

/** @brief Hands reason to a group command's caller, when it asked (Core.h, GroupRefusal); None on the way in, the first failed check on a refusal. */
void setRefusal( GroupRefusal* refusal, GroupRefusal reason ) noexcept
{
  if( refusal )
    *refusal = reason;
}

} // namespace

void Core::loadSavedGroups( const QList<Group>& groups )
{
  for( const Group& group : groups )
  {
    m_groupManager.setGroup( group );
    for( const GroupInvitationRecord& record : group.pendingInvitations() )
    {
      if( record.isPending() && record.expiresAt.isValid() && ( !m_nextInvitationExpiry.isValid() || record.expiresAt < m_nextInvitationExpiry ) )
        m_nextInvitationExpiry = record.expiresAt;
    }
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << groups.size() << "saved group(s) from the database";
}

Group Core::createCustomGroup( const QString& name, const QString& color, const QList<VNumber>& invitee_ids, const QString& text )
{
  const Group created = createCustomGroup( name, color );
  if( !created.isValid() )
    return created;

  // One invitation per Contact: the creator is the only member until someone
  // accepts. A 5.x peer cannot accept: added directly.
  for( VNumber invitee_id : invitee_ids )
    inviteOrAddToGroup( created.id(), invitee_id, text );
  return m_groupManager.findGroup( created.id() );
}

bool Core::inviteOrAddToGroup( VNumber group_id, VNumber user_id, const QString& text, GroupRefusal* refusal )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( user_id ) )
    return addUserToGroup( group_id, user_id, refusal ); // a 5.x peer cannot accept anything: added, the old way
#endif
  return inviteToGroup( group_id, user_id, text, refusal ).isInvitation();
}

Group Core::createCustomGroup( const QString& name, const QString& color )
{
  if( TextRules::validateName( name ) != TextRules::NameProblem::None )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to create a group -- its name breaks TextRules::validateName()";
    return Group();
  }

  const VNumber group_id = m_vnumberManager.newGroupId();
  Group group = m_groupManager.createCustomGroup( group_id, QUuid::createUuid(), TextRules::cleanName( name ), ID_LOCAL_USER, color );

  // Group's own constructor has no clock but the system one, and this
  // group's three timestamps travel to every member: re-stamped here from
  // the one clock Core trusts, so a machine whose clock is below its
  // floors does not hand out a group dated 2019.
  const QDateTime created_at = m_clockGuard.nowUtc();
  group.setNameLastModified( created_at );
  group.setMembersLastModified( created_at );
  group.setAdminsLastModified( created_at );
  // The Settings default, copied: from now on the group keeps its own. An
  // all-off default sets nothing.
  GroupRules rules;
  rules.removeAfterDays = m_groupMemberDays;
  if( rules.isActive() )
  {
    group.setRules( rules, created_at );
    signTrailingAspect( group, static_cast<quint8>( GroupAspectSigning::TrailingAspect::Rules ) );
  }
  signGroupAspect( group, GroupAspectSigning::Aspect::Name );
  signGroupAspect( group, GroupAspectSigning::Aspect::Members );
  signGroupAspect( group, GroupAspectSigning::Aspect::Admins );
  m_groupManager.setGroup( group );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "created custom group" << qPrintable( LogText::quoted( name ) ) << "with id" << group_id;

  emit groupUpdated( group_id );

  return group;
}

bool Core::isGroupFull( const Group& group )
{
  return group.usersId().size() >= GroupPayload::c_maxMembers;
}

bool Core::addUserToGroup( VNumber group_id, VNumber user_id, GroupRefusal* refusal )
{
  setRefusal( refusal, GroupRefusal::None );
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
  {
    setRefusal( refusal, GroupRefusal::GroupNotFound );
    return false;
  }

  if( !group.isAdministeredHere() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to add user id" << user_id << "to group id" << group_id << "-- local user is not an admin";
    setRefusal( refusal, GroupRefusal::NotAnAdmin );
    return false;
  }

  if( const User user = m_userManager.findUser( user_id ); user.isValid() && isUserBlocked( user.privateUuid() ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to add user id" << user_id << "to group id" << group_id << "-- blocked";
    setRefusal( refusal, GroupRefusal::Blocked );
    return false;
  }

  if( !isAddableToGroup( user_id ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to add user id" << user_id << "to group id" << group_id << "-- not one of our Contacts";
    // Only which reason: a 5.x peer is addable without a record of its own.
    setRefusal( refusal, m_userManager.findUser( user_id ).isValid() ? GroupRefusal::NotAContact : GroupRefusal::UserNotFound );
    return false;
  }

  if( group.hasUser( user_id ) )
  {
    setRefusal( refusal, GroupRefusal::AlreadyAMember ); // nothing changed, nothing to push
    return false;
  }

  if( isGroupFull( group ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to add user id" << user_id << "to group id" << group_id << "-- it has" << group.usersId().size() << "members, the most a group can have";
    setRefusal( refusal, GroupRefusal::GroupFull );
    return false;
  }

  if( const std::optional<VNumber> blocker = groupSightBlockerOf( group_id, user_id ); blocker.has_value() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to add user id" << user_id << "to group id" << group_id << "-- shares none of our circles with user id" << *blocker;
    setRefusal( refusal, GroupRefusal::NoCircleWithAMember );
    return false;
  }

  group.addUser( user_id );

  group.setMembersLastModified( nextMembersLastModified( group ) );
  signGroupAspect( group, GroupAspectSigning::Aspect::Members );
  m_groupManager.setGroup( group );
  noteAddedToGroup( user_id );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "added user id" << user_id << "to group id" << group_id;

  emit groupUpdated( group_id );

  // Every member -- the new one AND everyone already in -- through
  // broadcastGroupUpdateToMembers(), exactly like removeUserFromGroup():
  // the existing members' own copies must learn the new member too, or
  // they keep rejecting that member's messages and reactions as a
  // non-member's. Unconditional post(, SmartOutbox::Kind::Fresh )
  // inside, never gated on User::Online -- that status is only ever set
  // by a *direct* connection (Core::handleTransportUp()), never by
  // learning about a peer through gossip alone
  // (Core::onGossipMessageReceived() only ever populates
  // m_relayRoutingTable for such a peer, not User::Online). Gating on it
  // would silently drop the new member's own Group snapshot whenever
  // they're only relay-reachable, not directly connected yet -- the
  // outbox's own tick drain (Core::onTickEvent()) already knows how to
  // send directly, relay through a known next hop, or leave it queued
  // for later if neither is possible, exactly like
  // Core::sendChatMessage() already trusts it to for an ordinary chat
  // message; a still-fully-unreachable member simply stays queued until
  // they're seen at all, direct or relayed, same as any other message
  // already does.
  broadcastGroupUpdateToMembers( group );

  return true;
}

ChatMessage Core::inviteToGroup( VNumber group_id, VNumber user_id, const QString& text, GroupRefusal* refusal )
{
  // The first check that fails is the one reason given (GroupRefusal).
  Group group = m_groupManager.findGroup( group_id );
  const User invitee = m_userManager.findUser( user_id );
  GroupRefusal reason = GroupRefusal::None;
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
    reason = GroupRefusal::GroupNotFound;
  else if( !group.isAdministeredHere() )
    reason = GroupRefusal::NotAnAdmin;
  else if( user_id == ID_LOCAL_USER )
    reason = GroupRefusal::LocalUser;
  else if( !invitee.isValid() )
    reason = GroupRefusal::UserNotFound;
  else if( group.hasUser( user_id ) )
    reason = GroupRefusal::AlreadyAMember;
  else if( isGroupFull( group ) )
    reason = GroupRefusal::GroupFull;
  else if( isUserBlocked( invitee.privateUuid() ) )
    reason = GroupRefusal::Blocked;
  else if( !isAddableToGroup( user_id ) )
    reason = GroupRefusal::NotAContact;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  else if( isLegacyPeer( user_id ) )
    reason = GroupRefusal::LegacyPeer; // a 5.x peer cannot accept anything: addUserToGroup() adds it directly
#endif
  else if( groupSightBlockerOf( group_id, user_id ).has_value() )
    reason = GroupRefusal::NoCircleWithAMember;
  else if( !TextRules::isChatTextWithinLimit( text ) )
    reason = GroupRefusal::TextTooLong;

  QUuid private_uuid;
  VNumberSet recipients;
  if( reason == GroupRefusal::None && !resolveChatParticipants( user_id, &private_uuid, &recipients ) )
    reason = GroupRefusal::UserNotFound; // not a known peer -- unreachable after the checks above, kept as Core's own guard
  setRefusal( refusal, reason );
  if( reason != GroupRefusal::None )
    return ChatMessage();

  GroupInvitation invitation;
  invitation.groupUuid = group.privateUuid();
  invitation.groupName = group.name();
  invitation.groupColor = group.color();
  if( group.avatar().isValid() && group.avatar().isPhoto() )
    invitation.avatarPng = group.avatar().thumbnailPng();
  invitation.memberCount = static_cast<quint32>( group.usersId().size() );
  invitation.invitationId = QUuid::createUuid();
  const QDateTime now = m_clockGuard.now();
  invitation.expiresAt = now.addSecs( m_groupsConfig.invitationExpirySecs );

  // The pending list first, so a delivery racing ahead finds it: one live
  // invitation per invitee, a new one withdraws the earlier.
  QList<GroupInvitationRecord> records = group.pendingInvitations();
  for( GroupInvitationRecord& record : records )
  {
    if( record.inviteeUuid == invitee.privateUuid() && record.isPending() )
      record.state = GroupInvitationRecord::State::Withdrawn;
  }
  GroupInvitationRecord record;
  record.inviteeUuid = invitee.privateUuid();
  record.invitationId = invitation.invitationId;
  record.sentAt = now;
  record.expiresAt = invitation.expiresAt;
  records.append( record );
  group.setPendingInvitations( records );
  m_groupManager.setGroup( group );
  if( !m_nextInvitationExpiry.isValid() || record.expiresAt < m_nextInvitationExpiry )
    m_nextInvitationExpiry = record.expiresAt;

  // A ChatMessage in the private chat, on the pipeline every message rides:
  // the persisted outbox while she is offline, a relay, Bluetooth, a
  // notification, the history.
  ChatMessage message;
  message.setMessageUuid( QUuid::createUuid() );
  message.setGroupId( user_id );
  message.setSenderId( ID_LOCAL_USER );
  message.setText( text );
  message.setTimestamp( m_chatMessagePlacement.placeWritten( user_id, now ) );
  message.addRecipients( recipients );
  message.setInvitation( invitation );

  const ChatMessagePayload payload = outgoingChatMessagePayload( message ); // the builder a resend from the database uses too

  qCDebug( lcCore ) << qPrintable( objectName() ) << "invites user id" << user_id << "to group id" << group_id << "-- invitation"
                     << qPrintable( invitation.invitationId.toString( QUuid::WithoutBraces ) );
  emit groupUpdated( group_id );
  return finishOutgoingChatMessage( message, payload, recipients );
}

bool Core::withdrawGroupInvitation( VNumber group_id, const QUuid& invitation_id )
{
  // Our own record, whatever we are in the group now: an admin that left
  // or was demoted can still close what it sent.
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() )
    return false;

  // Local only: no message; her bubble stays, and a late acceptance is
  // answered "no longer valid".
  QList<GroupInvitationRecord> records = group.pendingInvitations();
  const auto it = std::ranges::find_if( records, [ &invitation_id ]( const GroupInvitationRecord& record ) { return record.invitationId == invitation_id; } );
  if( it == records.end() || !it->isPending() )
    return false;

  it->state = GroupInvitationRecord::State::Withdrawn;
  group.setPendingInvitations( records );
  m_groupManager.setGroup( group );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "withdrew invitation" << qPrintable( invitation_id.toString( QUuid::WithoutBraces ) ) << "of group id" << group_id;
  emit groupUpdated( group_id );
  return true;
}

ChatMessage Core::answerGroupInvitation( VNumber inviter_id, const GroupInvitation& invitation, bool accept, bool automatic )
{
  const User inviter = m_userManager.findUser( inviter_id );
  if( !invitation.isValid() || !inviter.isValid() || inviter_id == ID_LOCAL_USER )
    return ChatMessage();

  const QDateTime now = m_clockGuard.now();
  if( invitation.expiresAt.isValid() && invitation.expiresAt <= now )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to answer invitation" << qPrintable( invitation.invitationId.toString( QUuid::WithoutBraces ) )
                       << "-- expired";
    return ChatMessage();
  }

  const Group group = m_groupManager.findGroupByUuid( invitation.groupUuid );
  const bool held = group.isValid() && group.groupType() == Group::CustomGroup;
  if( accept && held && group.hasUser( ID_LOCAL_USER ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to accept invitation" << qPrintable( invitation.invitationId.toString( QUuid::WithoutBraces ) )
                       << "-- already a member of group id" << group.id();
    return ChatMessage();
  }

  GroupInvitationAnswer answer;
  answer.groupUuid = invitation.groupUuid;
  answer.invitationId = invitation.invitationId;
  answer.answer = accept ? GroupInvitationAnswer::Answer::Accept : GroupInvitationAnswer::Answer::Decline;
  // Strictly after our leave of a group we still hold (read-only): the
  // re-add compares the two, and the admin's clock stamped our removal --
  // a skew must not make a fresh acceptance look older than it.
  answer.answeredAt = held ? nextGroupStamp( group.membersLastModified() ) : now;
  if( accept )
  {
    const IdentityCardPayload& card = localIdentityCard();
    if( !mp_signingIdentity || !card.isWellFormed() || !answer.sign( *mp_signingIdentity ) )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot accept invitation" << qPrintable( invitation.invitationId.toString( QUuid::WithoutBraces ) )
                           << "-- no signing identity to sign it";
      return ChatMessage();
    }
    answer.identityCard = card.toByteArray();
  }

  const ChatMessage message = sendGroupInvitationAnswer( inviter_id, answer, automatic );
  if( !message.isValid() || !accept )
    return message;

  // The "joining..." state, and what lets the group's snapshot in: one per
  // group, a newer acceptance replacing an older one.
  GroupAcceptance acceptance;
  acceptance.groupUuid = invitation.groupUuid;
  acceptance.invitationId = invitation.invitationId;
  acceptance.inviterUuid = inviter.privateUuid();
  acceptance.answeredAt = answer.answeredAt;
  acceptance.expiresAt = invitation.expiresAt;
  m_groupAcceptances.insert( acceptance.groupUuid, acceptance );
  if( acceptance.expiresAt.isValid() && ( !m_nextAcceptanceExpiry.isValid() || acceptance.expiresAt < m_nextAcceptanceExpiry ) )
    m_nextAcceptanceExpiry = acceptance.expiresAt;
  qCDebug( lcCore ) << qPrintable( objectName() ) << ( automatic ? "accepted by itself invitation" : "accepted invitation" ) << qPrintable( invitation.invitationId.toString( QUuid::WithoutBraces ) )
                     << "of" << "user id" << inviter_id << "to group" << qPrintable( invitation.groupUuid.toString( QUuid::WithoutBraces ) );
  emit groupAcceptancePersistRequested( acceptance );
  return message;
}

ChatMessage Core::sendGroupInvitationAnswer( VNumber to_user_id, const GroupInvitationAnswer& answer, bool automatic )
{
  QUuid private_uuid;
  VNumberSet recipients;
  if( !resolveChatParticipants( to_user_id, &private_uuid, &recipients ) )
    return ChatMessage();

  // A ChatMessage in the private chat, on the pipeline every message
  // rides: "joining..." waits in the persisted outbox until the inviter is
  // reachable. No text: the UI renders the line.
  ChatMessage message;
  message.setMessageUuid( QUuid::createUuid() );
  message.setGroupId( to_user_id );
  message.setSenderId( ID_LOCAL_USER );
  message.setTimestamp( m_chatMessagePlacement.placeWritten( to_user_id, m_clockGuard.now() ) );
  message.addRecipients( recipients );
  message.setInvitationAnswer( answer );
  message.setAutoResponse( automatic );

  const ChatMessagePayload payload = outgoingChatMessagePayload( message );
  return finishOutgoingChatMessage( message, payload, recipients );
}

void Core::processGroupInvitationAnswer( const ChatMessage& message )
{
  const GroupInvitationAnswer& answer = message.invitationAnswer();
  const VNumber sender_id = message.senderId();

  if( answer.answer == GroupInvitationAnswer::Answer::NoLongerValid )
  {
    // The invitee's side: the inviter cannot complete what we accepted.
    // Only the acceptance of that very invitation goes -- a newer one we
    // sent for the same group (another admin's invitation) stays.
    const auto it = m_groupAcceptances.constFind( answer.groupUuid );
    if( it == m_groupAcceptances.constEnd() || it->invitationId != answer.invitationId
        || it->inviterUuid != m_userManager.findUser( sender_id ).privateUuid() )
      return; // not ours, or not from whoever completes it
    qCDebug( lcCore ) << qPrintable( objectName() ) << "invitation" << qPrintable( answer.invitationId.toString( QUuid::WithoutBraces ) )
                       << "is no longer valid, says user id" << sender_id;
    dropGroupAcceptance( answer.groupUuid );
    emit groupInvitationAnswered( message, InvitationAnswerOutcome::NoLongerValid );
    return;
  }

  const InvitationAnswerOutcome outcome = completeGroupInvitation( sender_id, answer );
  emit groupInvitationAnswered( message, outcome );
}

Core::InvitationAnswerOutcome Core::completeGroupInvitation( VNumber invitee_id, const GroupInvitationAnswer& answer )
{
  const User invitee = m_userManager.findUser( invitee_id );
  Group group = m_groupManager.findGroupByUuid( answer.groupUuid );
  QList<GroupInvitationRecord> records = group.pendingInvitations();
  const auto record = std::ranges::find_if( records, [ &answer ]( const GroupInvitationRecord& r ) { return r.invitationId == answer.invitationId; } );

  const auto answer_no_longer_valid = [ this, invitee_id, &answer ]( const char* why )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "answering \"no longer valid\" to user id" << invitee_id << "for invitation"
                       << qPrintable( answer.invitationId.toString( QUuid::WithoutBraces ) ) << "--" << why;
    GroupInvitationAnswer reply;
    reply.groupUuid = answer.groupUuid;
    reply.invitationId = answer.invitationId;
    reply.answer = GroupInvitationAnswer::Answer::NoLongerValid;
    reply.answeredAt = m_clockGuard.now();
    sendGroupInvitationAnswer( invitee_id, reply );
    return InvitationAnswerOutcome::NoLongerValid;
  };

  // In this order: first, is it ours to complete at all -- only the
  // inviter completes his invitation. **Not ours, no answer**: an answer
  // naming a group we do not hold, or an id we never gave this invitee,
  // is anyone's to write, and each "no longer valid" was a message row and
  // an owed copy here. Answered only where our record of that invitation
  // for that invitee exists. The honest case lost: an invitee who
  // accepted an invitation to a group since deleted keeps "joining..."
  // until its acceptance expires -- at most invitationExpirySecs.
  const auto not_ours = [ this, invitee_id, &answer ]( const char* why )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not answering user id" << invitee_id << "for invitation"
                       << qPrintable( answer.invitationId.toString( QUuid::WithoutBraces ) ) << "--" << why;
    return InvitationAnswerOutcome::NoLongerValid;
  };
  if( !invitee.isValid() || !group.isValid() || group.groupType() != Group::CustomGroup )
    return not_ours( "no group of ours" );
  if( record == records.end() || record->inviteeUuid != invitee.privateUuid() )
    return not_ours( "not an invitation of ours to this user" );
  const bool is_member = group.hasUser( invitee_id );
  if( record->state == GroupInvitationRecord::State::Accepted && is_member
      && answer.answer == GroupInvitationAnswer::Answer::Accept )
  {
    // The same acceptance again: she is in, tell her once more -- at most
    // once a minute, the cards only when she has not had these.
    if( takeGroupAnswerTurn( invitee_id, group.id() ) )
      post( invitee_id, Message( Message::Type::Group, groupPayloadForResync( invitee_id, group ).toByteArray() ), SmartOutbox::Kind::Fresh );
    return InvitationAnswerOutcome::AlreadyMember;
  }
  // Read by our clock too: the tick may not have closed it yet.
  if( record->isPending() && record->expiresAt.isValid() && record->expiresAt <= m_clockGuard.now() )
  {
    record->state = GroupInvitationRecord::State::Expired;
    group.setPendingInvitations( records );
    m_groupManager.setGroup( group );
    emit groupUpdated( group.id() );
  }
  if( !record->isPending() )
    return answer_no_longer_valid( "withdrawn, expired or answered already" );
  if( !group.isAdministeredHere() )
    return answer_no_longer_valid( "we are no admin of the group any more" );
  // Still one of our Contacts, not suspended by a key change: the rule an
  // addition answers to holds at the addition, not only at the
  // invitation. The record is left as it is.
  if( answer.answer == GroupInvitationAnswer::Answer::Accept && !is_member && !isAddableToGroup( invitee_id ) )
    return answer_no_longer_valid( "no longer one of our Contacts" );
  // Circles changed since the invitation left: the members it would join must still share one of ours with it.
  if( answer.answer == GroupInvitationAnswer::Answer::Accept && !is_member && groupSightBlocker( group.id(), invitee_id, false ).has_value() )
    return answer_no_longer_valid( "shares none of our circles with a member any more" );
  // Filled since the invitation left: one more would be a list every reader refuses.
  if( answer.answer == GroupInvitationAnswer::Answer::Accept && !is_member && isGroupFull( group ) )
    return answer_no_longer_valid( "the group has the most members a group can have" );

  if( answer.answer == GroupInvitationAnswer::Answer::Decline )
  {
    record->state = GroupInvitationRecord::State::Declined;
    group.setPendingInvitations( records );
    m_groupManager.setGroup( group );
    m_networkStats.noteGroupInvitationDeclined();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << invitee_id << "declined invitation"
                       << qPrintable( answer.invitationId.toString( QUuid::WithoutBraces ) ) << "to group id" << group.id();
    emit groupUpdated( group.id() );
    return InvitationAnswerOutcome::Declined;
  }

  // An acceptance must be hers: signed under her pinned signing key, with
  // her card, self-signed, carrying her pinned keys. **A Contact whose
  // signing key we do not hold** (met only through a relay: a card is
  // handed over by a direct link, never relayed, so its signing key is
  // unpinned) signs under her card's own key, the card carrying her
  // pinned E2E key -- the answer came from a proven sender
  // (onChatMessageReceived()), the holder of that key: the sender-rule
  // fallback, trust on the sender, and nothing is pinned from it. A
  // broken one is not a decline: the invitation stays pending, and she
  // may try again.
  bool card_ok = false;
  const IdentityCardPayload card = IdentityCardPayload::fromByteArray( answer.identityCard, &card_ok );
  const QByteArray signing_key = invitee.signingPublicKey().isEmpty() ? card.signingPublicKey() : invitee.signingPublicKey();
  if( answer.identityCard.size() > IdentityCardsPayload::maxCardBytes() || !answer.verify( signing_key ) || !card_ok || !card.isWellFormed()
      || !card.verifySelf() || invitee.e2ePublicKey().isEmpty()
      || card.uuid() != invitee.privateUuid() || card.e2ePublicKey() != invitee.e2ePublicKey() || card.signingPublicKey() != signing_key
      || !Ed25519Utils::isIdentityPair( card.e2ePublicKey(), card.signingPublicKey() ) )
  {
    m_networkStats.noteGroupAcceptanceRefused();
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing an acceptance of invitation" << qPrintable( answer.invitationId.toString( QUuid::WithoutBraces ) )
                         << "from" << "user id" << invitee_id << "-- its signature or card does not verify under the pinned keys";
    return InvitationAnswerOutcome::Refused;
  }

  record->state = GroupInvitationRecord::State::Accepted;
  group.setPendingInvitations( records );
  m_networkStats.noteGroupInvitationAccepted();

  // Her card, kept to be forwarded: what the snapshot we sign next carries
  // -- only when its keys are our pins (the members aspect signs those).
  if( invitee.signingPublicKey() == card.signingPublicKey() && invitee.identityCard() != answer.identityCard )
  {
    User updated = invitee;
    updated.setIdentityCard( answer.identityCard );
    m_userManager.setUser( updated );
    emit userUpdated( invitee_id );
  }

  if( is_member )
  {
    // Another admin's invitation completed first: close ours, and make
    // sure she has the group.
    m_groupManager.setGroup( group );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << invitee_id << "accepted invitation"
                       << qPrintable( answer.invitationId.toString( QUuid::WithoutBraces ) ) << "and is a member of group id" << group.id() << "already";
    emit groupUpdated( group.id() );
    post( invitee_id, Message( Message::Type::Group, buildGroupPayload( group, true ).toByteArray() ), SmartOutbox::Kind::Fresh );
    return InvitationAnswerOutcome::AlreadyMember;
  }

  // Membership starts now: she is added, the members aspect signed with her
  // keys, and the snapshot -- with the cards she lacks -- goes to every
  // member, her included.
  group.addUser( invitee_id );
  group.setMembersLastModified( nextMembersLastModified( group ) );
  signGroupAspect( group, GroupAspectSigning::Aspect::Members );
  m_groupManager.setGroup( group );
  noteAddedToGroup( invitee_id );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << invitee_id << "accepted invitation"
                     << qPrintable( answer.invitationId.toString( QUuid::WithoutBraces ) ) << "-- added to group id" << group.id();
  emit groupUpdated( group.id() );
  broadcastGroupUpdateToMembers( group );
  return InvitationAnswerOutcome::Joined;
}

void Core::loadSavedGroupAcceptances( const QList<GroupAcceptance>& acceptances )
{
  const QDateTime now = m_clockGuard.now();
  for( const GroupAcceptance& acceptance : acceptances )
  {
    if( !acceptance.isValid() )
      continue;
    if( acceptance.expiresAt.isValid() && acceptance.expiresAt <= now )
    {
      emit groupAcceptanceRemovalRequested( acceptance.groupUuid );
      continue;
    }
    m_groupAcceptances.insert( acceptance.groupUuid, acceptance );
    if( acceptance.expiresAt.isValid() && ( !m_nextAcceptanceExpiry.isValid() || acceptance.expiresAt < m_nextAcceptanceExpiry ) )
      m_nextAcceptanceExpiry = acceptance.expiresAt;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << m_groupAcceptances.size() << "pending group acceptance(s) from the database";
}

GroupAcceptance Core::groupAcceptance( const QUuid& group_uuid ) const
{
  return m_groupAcceptances.value( group_uuid );
}

QList<GroupAcceptance> Core::groupAcceptances() const
{
  return m_groupAcceptances.values();
}

void Core::dropGroupAcceptance( const QUuid& group_uuid )
{
  if( !m_groupAcceptances.remove( group_uuid ) )
    return;
  emit groupAcceptanceRemovalRequested( group_uuid );
}

void Core::expireGroupAcceptances()
{
  const QDateTime now = m_clockGuard.now();
  if( !m_nextAcceptanceExpiry.isValid() || now < m_nextAcceptanceExpiry )
    return; // nothing due: one comparison a tick

  QList<QUuid> expired;
  QDateTime next_expiry;
  for( const GroupAcceptance& acceptance : std::as_const( m_groupAcceptances ) )
  {
    if( !acceptance.expiresAt.isValid() )
      continue;
    if( acceptance.expiresAt <= now )
      expired.append( acceptance.groupUuid );
    else if( !next_expiry.isValid() || acceptance.expiresAt < next_expiry )
      next_expiry = acceptance.expiresAt;
  }
  m_nextAcceptanceExpiry = next_expiry;

  for( const QUuid& group_uuid : expired )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "our acceptance of group" << qPrintable( group_uuid.toString( QUuid::WithoutBraces ) ) << "expired unanswered";
    dropGroupAcceptance( group_uuid );
  }
}

void Core::expireGroupInvitations()
{
  const QDateTime now = m_clockGuard.now();
  if( !m_nextInvitationExpiry.isValid() || now < m_nextInvitationExpiry )
    return; // nothing we sent is due: one comparison a tick

  // Due: expire what is past, drop closed records long past their expiry
  // (a late answer to one is "no longer valid" whether or not we still
  // hold it), and find the next due one.
  QDateTime next_expiry;
  QList<VNumber> changed_groups;
  for( Group group : m_groupManager.customGroups() )
  {
    QList<GroupInvitationRecord> records = group.pendingInvitations();
    const qsizetype before = records.size();
    bool changed = false;
    for( GroupInvitationRecord& record : records )
    {
      if( record.isPending() && record.expiresAt.isValid() && record.expiresAt <= now )
      {
        record.state = GroupInvitationRecord::State::Expired;
        changed = true;
      }
    }
    // A closed record stays listed one more expiry period after its own
    // expiry, then goes: bounded by how often anyone invites.
    const QDateTime forget_before = now.addSecs( -m_groupsConfig.invitationExpirySecs );
    records.removeIf( [ &forget_before ]( const GroupInvitationRecord& record ) { return !record.isPending() && record.expiresAt.isValid() && record.expiresAt <= forget_before; } );
    for( const GroupInvitationRecord& record : std::as_const( records ) )
    {
      if( record.isPending() && record.expiresAt.isValid() && ( !next_expiry.isValid() || record.expiresAt < next_expiry ) )
        next_expiry = record.expiresAt;
    }
    if( !changed && records.size() == before )
      continue;
    group.setPendingInvitations( records );
    m_groupManager.setGroup( group );
    if( changed )
      changed_groups.append( group.id() );
  }

  m_nextInvitationExpiry = next_expiry;
  for( VNumber group_id : changed_groups )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "an invitation of group id" << group_id << "expired";
    emit groupUpdated( group_id );
  }
}

bool Core::isAddableToGroup( VNumber user_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A 5.x peer cannot accept anything: the bridge's own direct
  // addition, unchanged -- never for one blocked, which is known as a 5.x
  // peer while offline all the same.
  if( isLegacyPeer( user_id ) )
  {
    const User legacy_user = m_userManager.findUser( user_id );
    return legacy_user.isValid() && !isUserBlocked( legacy_user.privateUuid() );
  }
#endif

  // One's own Contacts, as stored, on any network: whoever adds someone
  // really holds that person's key, so the introduction the snapshot makes
  // of her is worth something. A Contact suspended by a key change is not:
  // its key is in question.
  // Never one blocked: blockUser() ends the contact, and this second guard
  // holds should it be made one again while still blocked.
  const User user = m_userManager.findUser( user_id );
  return user.isValid() && user.relationship() == User::Contact && !user.isContactSuspendedByKeyChange()
         && !isUserBlocked( user.privateUuid() );
}

bool Core::isInvitableAsNewContact( VNumber user_id ) const
{
  if( isAddableToGroup( user_id ) )
    return false; // already one to invite as is
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( user_id ) )
    return false;
#endif

  // Met directly: both keys pinned by a link that proved them, not only
  // introduced by an admin's snapshot -- the key the invitation vouches
  // for is ours to hold.
  const User user = m_userManager.findUser( user_id );
  return user.isValid() && !user.isLocal() && !user.isHidden() && !user.isContactSuspendedByKeyChange()
         && !user.e2ePublicKey().isEmpty() && !user.signingPublicKey().isEmpty() && user.introducedBy().isNull()
         && !isUserBlocked( user.privateUuid() );
}

QDateTime Core::groupStampCeiling() const
{
  return m_clockGuard.looksWrong() ? QDateTime() : m_clockGuard.nowUtc().addYears( m_groupsConfig.aspectStampFutureYears );
}

QDateTime Core::heldGroupStampCeiling() const
{
  // With no certain floor a clock years behind can go unnoticed, and every
  // good stamp we hold would look years ahead of it.
  return m_clockGuard.buildFloor().isValid() ? groupStampCeiling() : QDateTime();
}

void Core::refreshGroupStampCeilings()
{
  m_groupManager.setStampCeiling( groupStampCeiling() );
  m_groupManager.setHeldStampCeiling( heldGroupStampCeiling() );
}

QDateTime Core::nextGroupStamp( const QDateTime& known ) const
{
  return LastWriterStamp::next( m_clockGuard.now(), known, heldGroupStampCeiling() );
}

void Core::askForGroupsStampedPastTheCeiling()
{
  m_farStampGroupsAskAgainAt.reset();
  refreshGroupStampCeilings();
  bool asked = false;
  for( const Group& group : m_groupManager.customGroups() )
  {
    if( !group.hasUser( ID_LOCAL_USER ) || !m_groupManager.holdsAStampPastTheCeiling( group ) )
      continue;

    // Whoever administered it before too: our copy may have dropped the one
    // member left to ask. Admins first.
    const VNumberSet admins = m_groupManager.asItCounts( group ).adminsId();
    VNumberSet others = group.usersId();
    QList<VNumber> candidates;
    for( VNumber admin_id : admins )
    {
      others.remove( admin_id );
      candidates.append( admin_id );
    }
    for( VNumber member_id : others )
      candidates.append( member_id );

    int left = c_peersAskedForAFarStampGroup;
    for( VNumber peer_id : std::as_const( candidates ) )
    {
      const User peer = m_userManager.findUser( peer_id );
      if( peer_id == ID_LOCAL_USER || peer.status() != User::Online || peer.signingPublicKey().isEmpty() || peer.isE2eKeyChangeUnconfirmed()
          || isUserBlocked( peer.privateUuid() ) )
        continue; // not there, on 5.x, or nobody whose word we would take
      qCDebug( lcCore ) << qPrintable( objectName() ) << "group id" << group.id() << "holds a stamp nobody else takes -- asking user id" << peer_id << "for its copy";
      post( peer_id, Message( Message::Type::GroupRequest, GroupRequestPayload( { group.privateUuid() } ).toByteArray() ), SmartOutbox::Kind::Backlog );
      m_networkStats.noteGroupRequestSent();
      asked = true;
      if( --left == 0 )
        break;
    }
  }
  if( asked )
    m_farStampGroupsAskAgainAt = m_monotonicClock.elapsed() + c_minMsecsBetweenGroupAnswers + c_farStampAskSlackMsecs;
}

void Core::askAgainForGroupsStampedPastTheCeiling()
{
  if( !m_farStampGroupsAskAgainAt || m_monotonicClock.elapsed() < *m_farStampGroupsAskAgainAt )
    return; // nothing due: one comparison a tick
  askForGroupsStampedPastTheCeiling();
  m_farStampGroupsAskAgainAt.reset(); // once: from here on the next link's digest
}

QDateTime Core::nextMembersLastModified( const Group& group ) const
{
  // Strictly later than the stored value:
  // GroupManager::applyIncomingGroupUpdate()'s last-write-wins is a strict
  // "newer than" on millisecond timestamps, so two membership edits inside one
  // millisecond (a script adding members back to back) would otherwise share a
  // timestamp and the second snapshot would be ignored by whoever already
  // applied the first. The rule generalized to every last-writer-wins field is
  // nextGroupStamp()'s own; this method stays as the one place that knows
  // *which* field is meant.
  return nextGroupStamp( group.membersLastModified() );
}

bool Core::updateGroupIdentity( VNumber group_id, const QString& new_name, const QString& new_color_hex )
{
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
    return false;

  if( !group.isAdministeredHere() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to rename/recolor group id" << group_id << "-- local user is not an admin";
    return false;
  }

  const QString cleaned_name = TextRules::cleanName( new_name );
  if( group.name() == cleaned_name && group.color() == new_color_hex )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "group identity update requested but nothing actually changed";
    return false;
  }

  // Same "only a name being changed" scope as updateLocalProfile().
  if( cleaned_name != group.name() && TextRules::validateName( new_name ) != TextRules::NameProblem::None )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to rename group id" << group_id << "-- the new name breaks TextRules::validateName()";
    return false;
  }

  group.setName( cleaned_name );
  group.setColor( new_color_hex );
  // nextGroupStamp(), never the bare clock: a rename made from a machine
  // whose clock is behind must still beat the stamp every peer holds for
  // this same field, and one made under a date in the future must not
  // freeze it.
  group.setNameLastModified( nextGroupStamp( group.nameLastModified() ) );
  signGroupAspect( group, GroupAspectSigning::Aspect::Name );
  m_groupManager.setGroup( group );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "group id" << group_id << "renamed/recolored and re-announced to every online member";
  emit groupUpdated( group_id );
  broadcastGroupUpdateToMembers( group );

  return true;
}

bool Core::updateGroupAvatar( VNumber group_id, const QByteArray& png_bytes )
{
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
    return false;

  if( !group.isAdministeredHere() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to change the avatar of group id" << group_id << "-- local user is not an admin";
    return false;
  }

  if( !PngImage::isAcceptableAvatar( png_bytes ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing an avatar for group id" << group_id << "that is not a PNG of at most"
                        << PngImage::c_maxAvatarDimension << "x" << PngImage::c_maxAvatarDimension << "pixels and" << PngImage::c_maxAvatarBytes << "bytes";
    return false;
  }

  const UserMedia new_avatar( PhotoPayload{ png_bytes } );
  if( new_avatar == group.avatar() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "group avatar update requested but the image is identical to the current avatar";
    return false;
  }

  group.setAvatar( new_avatar );
  group.setAvatarLastModified( nextGroupStamp( group.avatarLastModified() ) ); // see updateGroupIdentity()'s own comment
  signGroupAspect( group, GroupAspectSigning::Aspect::Avatar );
  m_groupManager.setGroup( group );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "group id" << group_id << "avatar updated and re-announced to every online member";
  emit groupUpdated( group_id );
  broadcastGroupUpdateToMembers( group );

  return true;
}

void Core::leaveGroup( VNumber group_id )
{
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup || !group.hasUser( ID_LOCAL_USER ) )
    return;

  // Raw removal, never Group::setUsers() -- that one calls
  // VNumberSet::ensureLocalUser() internally (see its own doc comment),
  // which would silently re-add ID_LOCAL_USER right back into the
  // snapshot this method is about to broadcast as "I'm gone".
  group.removeUser( ID_LOCAL_USER );
  const bool was_admin = group.removeAdmin( ID_LOCAL_USER );
  // What we invited to is no longer ours to open: withdrawn, so a late
  // acceptance is answered "no longer valid".
  QList<GroupInvitationRecord> records = group.pendingInvitations();
  for( GroupInvitationRecord& record : records )
  {
    if( record.isPending() )
      record.state = GroupInvitationRecord::State::Withdrawn;
  }
  group.setPendingInvitations( records );
  group.setMembersLastModified( nextMembersLastModified( group ) );
  signGroupAspect( group, GroupAspectSigning::Aspect::Members );
  // Only bumped when it actually changed: adminsLastModified is its own
  // independent LWW register (see GroupManager's own class comment), and
  // touching it unconditionally would make a non-admin's own departure
  // look like a real admin-set edit to every peer's own stale-timestamp
  // comparison. When it WAS the sole admin leaving, this is the only
  // signal a remaining member's applyIncomingGroupUpdate() has that
  // adminsId() itself changed too -- without it, the
  // strictly-newer-timestamp gate silently discards the now-empty admin
  // set even though it already arrived correctly in this same snapshot.
  if( was_admin )
  {
    group.setAdminsLastModified( nextGroupStamp( group.adminsLastModified() ) ); // see updateGroupIdentity()'s own comment
    signGroupAspect( group, GroupAspectSigning::Aspect::Admins ); // as the admin it still was: the members check its authority as one
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "left group id" << group_id;

  // **Deliberately kept, not removed**: the group stays here without
  // the local user, exactly as when an admin removes us -- the chat
  // stays readable, the saved row no longer names us (removing it
  // only from memory let the old row, still naming us, come back at
  // the next start), and a member's stale snapshot still naming us
  // loses to this newer membership timestamp instead of being
  // adopted as a never-seen group. From now on only a re-add is
  // accepted, see GroupManager::applyIncomingGroupUpdate().
  m_groupManager.setGroup( group );
  // An acceptance from before this leave is spent: only a later one brings
  // us back, whatever the leave's stamp says.
  dropGroupAcceptance( group.privateUuid() );
  emit groupUpdated( group_id );

  broadcastGroupUpdateToMembers( group );
}

bool Core::removeUserFromGroup( VNumber group_id, VNumber user_id, GroupRefusal* refusal )
{
  if( !takeOutOfGroup( group_id, user_id, refusal ) )
    return false;

  tellRemoved( group_id, user_id, SmartOutbox::Kind::Fresh );
  return true;
}

void Core::tellRemoved( VNumber group_id, VNumber user_id, SmartOutbox::Kind kind )
{
  // Now, not when it next connects or writes: until then its copy has it a
  // member and, if it was one, an administrator, whose changes would be newer
  // than this removal. **Deliberately not noted in m_groupRemovalsTold**: this
  // notice may be lost, and the answer to its digest must still tell it; a
  // second one is refused by its stamp.
  if( !isUserKnownOutOfSight( user_id ) )
    static_cast<void>( tellNotMember( user_id, m_groupManager.findGroup( group_id ), kind ) );
}

bool Core::takeOutOfGroup( VNumber group_id, VNumber user_id, GroupRefusal* refusal )
{
  setRefusal( refusal, GroupRefusal::None );
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
  {
    setRefusal( refusal, GroupRefusal::GroupNotFound );
    return false;
  }

  if( !group.isAdministeredHere() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to remove user id" << user_id << "from group id" << group_id << "-- local user is not an admin";
    setRefusal( refusal, GroupRefusal::NotAnAdmin );
    return false;
  }

  if( user_id == ID_LOCAL_USER )
  {
    setRefusal( refusal, GroupRefusal::LocalUser ); // that's leaveGroup()'s job, kept as a separate, never-admin-gated action -- see its own doc comment
    return false;
  }

  if( !group.removeUser( user_id ) )
  {
    setRefusal( refusal, GroupRefusal::NotAMember ); // nothing changed
    return false;
  }

  const bool was_admin = group.removeAdmin( user_id ); // a removed member can't stay listed as an admin either
  group.setMembersLastModified( nextMembersLastModified( group ) );
  signGroupAspect( group, GroupAspectSigning::Aspect::Members );
  if( was_admin )
  {
    group.setAdminsLastModified( nextGroupStamp( group.adminsLastModified() ) ); // same reasoning as leaveGroup()'s own equivalent bump -- see its comment
    signGroupAspect( group, GroupAspectSigning::Aspect::Admins );
  }
  m_groupManager.setGroup( group );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "removed user id" << user_id << "from group id" << group_id;
  emit groupUpdated( group_id );
  broadcastGroupUpdateToMembers( group );

  return true;
}

bool Core::setGroupRules( VNumber group_id, const GroupRules& rules, GroupRefusal* refusal )
{
  setRefusal( refusal, GroupRefusal::None );
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
  {
    setRefusal( refusal, GroupRefusal::GroupNotFound );
    return false;
  }

  if( !group.isAdministeredHere() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to set the rules of group id" << group_id << "-- local user is not an admin";
    setRefusal( refusal, GroupRefusal::NotAnAdmin );
    return false;
  }

  GroupRules kept = rules;
  kept.removeAfterDays = std::clamp( rules.removeAfterDays, 0, c_maxInactiveUserDays );

  // The same rules as held: nothing to say when they are ours already, or
  // nobody's and off. Someone else's, saved by us, become ours -- the add
  // rule then invites our Contacts.
  const GroupTrailingAspect held = group.trailingAspect( static_cast<quint8>( GroupAspectSigning::TrailingAspect::Rules ) );
  if( kept == group.rules() && ( held.lastModified.isValid() ? rulesSignedHere( group ) : !kept.isActive() ) )
    return true;

  group.setRules( kept, nextGroupStamp( held.lastModified ) );
  signTrailingAspect( group, static_cast<quint8>( GroupAspectSigning::TrailingAspect::Rules ) );
  m_groupManager.setGroup( group );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "group id" << group_id << "rules: add" << qPrintable( GroupRules::addModeName( kept.addMode ) )
                     << "-- remove after" << kept.removeAfterDays << "active days";
  emit groupUpdated( group_id );
  broadcastGroupUpdateToMembers( group );
  applyGroupRulesTo( group_id, ID_INVALID, false ); // whoever the add rule names now is invited now, not in an hour
  return true;
}

void Core::applyGroupRules()
{
  QList<VNumber> group_ids;
  for( const Group& group : m_groupManager.customGroups() )
  {
    if( group.rules().isActive() && group.isAdministeredHere() )
      group_ids.append( group.id() );
  }
  for( VNumber group_id : group_ids )
    applyGroupRulesTo( group_id, ID_INVALID, true );
}

bool Core::isRemovableByRule( const Group& group, const User& user ) const
{
  const int days = group.rules().removeAfterDays;
  if( days <= 0 || !user.isValid() || user.id() == ID_LOCAL_USER || user.status() == User::Online || group.isAdmin( user.id() ) )
    return false;
  if( user.lastSeenActiveDay() < 1 )
    return false; // never seen here, or a row older than active days: nothing to count from
  return m_activeDayCalendar.activeDaysSince( user.lastSeenActiveDay() ) >= days;
}

bool Core::rulesSignedHere( const Group& group ) const
{
  const GroupAspectSigning::Signature& signature = group.trailingAspect( static_cast<quint8>( GroupAspectSigning::TrailingAspect::Rules ) ).signature;
  return signature.isSigned() && signature.signerUuid == m_userManager.localUser().privateUuid();
}

void Core::noteAddedToGroup( VNumber user_id )
{
  // Only someone seen here before: one never seen stays never seen, and
  // no rule of ours removes her -- we know nothing of her activity.
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user_id == ID_LOCAL_USER || user.lastSeenActiveDay() < 1 || user.lastSeenActiveDay() == m_activeDayCalendar.today() )
    return;

  user.setLastSeenActiveDay( m_activeDayCalendar.today() );
  m_userManager.setUser( user );
  emit userUpdated( user_id ); // persists it, as a direct sight does
}

void Core::applyGroupRulesTo( VNumber group_id, VNumber only_user_id, bool with_removal )
{
  const Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup || !group.isAdministeredHere() || !group.rules().isActive() )
    return;

  // The remove rule first: a member it takes out is never invited back
  // below on the same pass.
  QList<VNumber> removed_ids;
  if( with_removal && group.rules().removeAfterDays > 0 )
  {
    for( VNumber member_id : group.usersId() )
    {
      if( isRemovableByRule( group, m_userManager.findUser( member_id ) ) && takeOutOfGroup( group_id, member_id ) )
      {
        // They are away, that is why: it waits for them, and dials nobody.
        tellRemoved( group_id, member_id, SmartOutbox::Kind::Backlog );
        removed_ids.append( member_id );
      }
    }
  }

  // The add rule only where the rules were signed: "your contacts" are
  // the signer's, and so are the records of who declined.
  QList<VNumber> invited_ids;
  const GroupRules::AddMode mode = group.rules().addMode;
  if( mode != GroupRules::AddMode::Off && rulesSignedHere( group ) )
  {
    const Group current = m_groupManager.findGroup( group_id );
    // One live invitation per person, and a "no" is respected: the last
    // record for each invitee, the list being in sending order.
    QHash<QUuid, GroupInvitationRecord::State> last_state;
    for( const GroupInvitationRecord& record : current.pendingInvitations() )
      last_state.insert( record.inviteeUuid, record.state );
    int seats_taken = static_cast<int>( current.usersId().size() )
                      + static_cast<int>( std::ranges::count_if( current.pendingInvitations(), &GroupInvitationRecord::isPending ) );
    // In the profiles' order, not the users' hash order: who is invited
    // first, and who still finds a seat, is the same on every run.
    const QList<User> candidates = m_userManager.remoteUsers().toList( true );
    for( const User& user : candidates )
    {
      if( only_user_id != ID_INVALID && user.id() != only_user_id )
        continue;
      if( seats_taken >= m_groupsConfig.groupAutoAddMaxMembers )
      {
        qCDebug( lcCore ) << qPrintable( objectName() ) << "group id" << group_id << "invites nobody more by its rule -- full at"
                           << m_groupsConfig.groupAutoAddMaxMembers << "members and invitations";
        break;
      }
      if( current.hasUser( user.id() ) || user.isHidden() || !isAddableToGroup( user.id() ) )
        continue;
      if( mode == GroupRules::AddMode::ContactsOnline && user.status() != User::Online )
        continue;
      if( isRemovableByRule( current, user ) )
        continue; // the remove rule would take them out again: not invited back while away
      const auto state = last_state.constFind( user.privateUuid() );
      if( state != last_state.constEnd() && ( state.value() == GroupInvitationRecord::State::Pending || state.value() == GroupInvitationRecord::State::Declined ) )
        continue;
      if( const std::optional<VNumber> blocker = groupSightBlockerOf( group_id, user.id() ); blocker.has_value() )
      {
        qCDebug( lcCore ) << qPrintable( objectName() ) << "group id" << group_id << "does not invite user id" << user.id()
                           << "by its rule -- shares none of our circles with user id" << *blocker;
        continue;
      }
      if( inviteOrAddToGroup( group_id, user.id(), QString() ) )
      {
        invited_ids.append( user.id() );
        ++seats_taken;
      }
    }
  }

  if( removed_ids.isEmpty() && invited_ids.isEmpty() )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "group id" << group_id << "rules:" << invited_ids.size() << "invited," << removed_ids.size() << "removed";
  emit groupRulesApplied( group_id, invited_ids, removed_ids );
}

void Core::onUserConnectedForGroupRules( VNumber user_id )
{
  for( const Group& group : m_groupManager.customGroups() )
  {
    if( group.rules().addMode != GroupRules::AddMode::Off && group.isAdministeredHere() && rulesSignedHere( group ) && !group.hasUser( user_id ) )
      applyGroupRulesTo( group.id(), user_id, false );
  }
}

bool Core::setGroupAdmin( VNumber group_id, VNumber user_id, bool is_admin, GroupRefusal* refusal )
{
  setRefusal( refusal, GroupRefusal::None );
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
  {
    setRefusal( refusal, GroupRefusal::GroupNotFound );
    return false;
  }

  if( !group.isAdministeredHere() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to change admin status of user id" << user_id << "in group id" << group_id << "-- local user is not an admin";
    setRefusal( refusal, GroupRefusal::NotAnAdmin );
    return false;
  }

  if( !group.hasUser( user_id ) )
  {
    setRefusal( refusal, GroupRefusal::NotAMember ); // can't be an admin of a group they're not even a member of
    return false;
  }

  const bool changed = is_admin ? group.addAdmin( user_id ) : group.removeAdmin( user_id );
  if( !changed )
  {
    setRefusal( refusal, GroupRefusal::AlreadyInThatState );
    return false;
  }

  group.setAdminsLastModified( nextGroupStamp( group.adminsLastModified() ) ); // see updateGroupIdentity()'s own comment
  signGroupAspect( group, GroupAspectSigning::Aspect::Admins );
  m_groupManager.setGroup( group );

  qCDebug( lcCore ) << qPrintable( objectName() ) << ( is_admin ? "promoted" : "demoted" ) << "user id" << user_id << "in group id" << group_id;
  emit groupUpdated( group_id );
  broadcastGroupUpdateToMembers( group );

  return true;
}

bool Core::claimGroupAdmin( VNumber group_id, GroupRefusal* refusal )
{
  setRefusal( refusal, GroupRefusal::None );
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
  {
    setRefusal( refusal, GroupRefusal::GroupNotFound );
    return false;
  }

  if( !group.adminsId().isEmpty() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to claim admin of group id" << group_id << "-- it already has an admin";
    setRefusal( refusal, GroupRefusal::HasAnAdmin );
    return false;
  }

  if( !group.hasUser( ID_LOCAL_USER ) )
  {
    setRefusal( refusal, GroupRefusal::NotAMember ); // not even a member -- nothing to claim
    return false;
  }

  group.addAdmin( ID_LOCAL_USER );
  group.setAdminsLastModified( nextGroupStamp( group.adminsLastModified() ) ); // see updateGroupIdentity()'s own comment
  signGroupAspect( group, GroupAspectSigning::Aspect::Admins );
  m_groupManager.setGroup( group );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "claimed admin of group id" << group_id << "(it had no admin)";
  emit groupUpdated( group_id );
  broadcastGroupUpdateToMembers( group );

  return true;
}

void Core::onGroupMessageReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const GroupPayload payload = GroupPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  // The ceilings from our clock, years ahead -- none while that clock looks wrong.
  refreshGroupStampCeilings();
  const Group local = m_groupManager.findGroupByUuid( payload.uuid() );

  // What lets a group we do not hold, or left, in: an acceptance of ours,
  // or the old path -- a 5.x admin through the bridge.
  GroupManager::JoinFacts join_facts;
  const auto acceptance = m_groupAcceptances.constFind( payload.uuid() );
  if( acceptance != m_groupAcceptances.constEnd() )
  {
    join_facts.acceptedAt = acceptance->answeredAt;
    // Resolved, never minted: an inviter we never met is ID_INVALID,
    // and the acceptance then admits no snapshot at all.
    join_facts.inviterId = m_userManager.findUserByUuid( acceptance->inviterUuid ).id();
  }
  // The sender as proven: a plaintext relay envelope's origin is only
  // its own claim, so it is nobody's channel.
  join_facts.senderId = m_deliveringPlaintextRelay ? ID_INVALID : sender_user_id;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A 5.x peer never originates a relay envelope: one naming it as origin
  // is somebody else's claim, never the old path.
  join_facts.byOldPath = !m_deliveringRelayedMessage && isLegacyPeer( sender_user_id );
#endif
  const bool names_us = payload.memberUuids().contains( m_userManager.localUser().privateUuid() );
  // Out by a notice is still looked at: GroupManager judges whether it brings us back.
  const bool would_bring_us_in = !local.isValid() || !GroupManager::takesSnapshotsAsAMember( local );
  if( would_bring_us_in && !GroupManager::mayLookAtSnapshotToJoin( join_facts, names_us ) )
  {
    // A group we never held, or left: nobody's invitation of ours, one
    // that does not name us (a member's snapshot before the inviter's),
    // or one the inviter herself did not send (the sender decides,
    // nothing about its signatures is needed to decide to look). Ignored
    // before it is translated, so it mints no group and no placeholder
    // member. Counted when it names us -- for a group we left, only when
    // newer than our leave: a member's resync that missed the leave is
    // no refusal.
    const QDateTime& incoming_stamp = payload.membersLastModified();
    const bool newer = !local.isValid()
                       || ( incoming_stamp.isValid() && ( !local.membersLastModified().isValid() || incoming_stamp > local.membersLastModified() ) );
    if( names_us && newer )
      m_networkStats.noteGroupAdoptionRefused();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a snapshot of group" << qPrintable( payload.uuid().toString( QUuid::WithoutBraces ) )
                       << "we do not hold or left, from user id" << sender_user_id << "-- no invitation of ours accepted for it, or not sent by the inviter (inviter id"
                       << join_facts.inviterId << ")";
    return;
  }

  // **Judged before any row is made**: the uuids are resolved only, the
  // aspects judged on that, and a list is translated again with rows made
  // for it only when an admin's aspect will put it in place. Any peer that
  // knows the group's uuid could otherwise make and save a row for every
  // uuid it lists, in every snapshot, whatever is refused after.
  bool any_verified = false;
  // Our copy as the manager will judge it, so who speaks is asked for just the aspects it may take.
  const Group held = m_groupManager.asItCounts( local, join_facts );
  const GroupManager::AspectAuthorities authorities = groupAspectAuthorities( payload, held, translateIncomingGroupPayload( payload, false, false ), sender_user_id, any_verified );
  // Joining (a group never held, or left) the snapshot's own admins judge, as the inviter's copy is the one that counts.
  const Group judged_by = would_bring_us_in ? Group() : held;
  const Group incoming = translateIncomingGroupPayload( payload, mintsGroupRows( authorities[ GroupAspectSigning::Aspect::Members ], judged_by, payload, join_facts.inviterId ),
                                                        mintsGroupRows( authorities[ GroupAspectSigning::Aspect::Admins ], judged_by, payload, join_facts.inviterId ) );
  const GroupManager::UpdateOutcome outcome = m_groupManager.applyIncomingGroupUpdate( incoming, authorities, join_facts );
  if( outcome.farFutureStamps > 0 && !m_farFutureStampGroups.contains( incoming.privateUuid() ) )
  {
    m_farFutureStampGroups.insert( incoming.privateUuid() );
    qCWarning( lcCore ) << qPrintable( objectName() ) << "group" << qPrintable( incoming.privateUuid().toString( QUuid::WithoutBraces ) ) << "from user id" << sender_user_id
                         << "carries" << outcome.farFutureStamps << "aspect stamp(s) more than" << m_groupsConfig.aspectStampFutureYears
                         << "years past our clock -- not applied (said once per group in this run)";
  }
  if( outcome.adoptionRefused )
  {
    m_networkStats.noteGroupAdoptionRefused();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not letting group" << qPrintable( payload.uuid().toString( QUuid::WithoutBraces ) )
                       << "in from user id" << sender_user_id << "-- no acceptance of ours that admits it: none, one older than our leave, or not sent by the inviter (inviter id"
                       << join_facts.inviterId << ")";
  }
  if( outcome.joinedByInvitation )
  {
    // Membership starts at acceptance: the conversation says so from here
    // (derived by the UI), and the acceptance is spent.
    Group joined = m_groupManager.findGroup( incoming.id() );
    joined.setJoinedByInvitationAt( m_clockGuard.now() );
    m_groupManager.setGroup( joined );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "joined group id" << incoming.id() << "by invitation";
  }

  if( any_verified )
    m_networkStats.noteGroupSnapshotSigned();
  if( outcome.refusedAspects > 0 )
  {
    m_networkStats.noteGroupSnapshotRefused();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refused" << outcome.refusedAspects << "newer aspect(s) of group"
                       << qPrintable( payload.uuid().toString( QUuid::WithoutBraces ) ) << "from user id" << sender_user_id
                       << "-- unsigned from a peer that signs, or a signature that does not verify";
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "received a group snapshot from user id" << sender_user_id
                     << "for group id" << incoming.id() << "-- changed:" << outcome.changed;

  if( outcome.changed )
  {
    adoptMembersSignature( incoming.id() );
    // Whoever a members aspect we took names anew counts as seen today. A
    // copy held for the loop: findGroup() returns by value.
    const Group applied = m_groupManager.findGroup( incoming.id() );
    for( VNumber member_id : applied.usersId() )
    {
      if( !local.isValid() || !local.hasUser( member_id ) )
        noteAddedToGroup( member_id );
    }
  }

  applyGroupMemberCards( incoming.id(), payload.memberCards() );
  applyGroupMemberNames( incoming.id(), outcome.changed );
  if( outcome.changed )
    m_memberCardsLookedForAt.reset(); // a group that appears, a member more: the cards it did not bring are asked for at the next tick

  if( outcome.changed )
    emit groupUpdated( incoming.id() );
  if( outcome.joinedByInvitation )
  {
    // Spent only after groupUpdated() queued the group's save: the database
    // thread writes the group before it deletes the acceptance, so a crash
    // between the two never leaves neither.
    dropGroupAcceptance( payload.uuid() );
    emit groupJoined( incoming.id() );
  }
}

GroupManager::AspectAuthorities Core::groupAspectAuthorities( const GroupPayload& payload, const Group& local, const Group& incoming,
                                                               VNumber sender_user_id, bool& any_verified )
{
  using Aspect = GroupAspectSigning::Aspect;
  GroupManager::AspectAuthorities authorities;
  any_verified = false;

  const bool sender_speaks = senderRuleHoldsFor( sender_user_id );
  const QUuid local_uuid = m_userManager.localUser().privateUuid();

  // The members first: once they verify, the keys they sign may verify
  // the other aspects' signers we hold no key for (a second admin never
  // met, the adoption of a group we never saw).
  QList<GroupAspectSigning::MemberKeys> vouched_keys;
  bool unconfirmed_signer = false;
  const auto authority_for = [ & ]( const GroupAspectSigning::Signature& signature, const QByteArray& signed_bytes, bool is_members )
  {
    if( !signature.isSigned() )
    {
      if( !sender_speaks && m_userManager.findUser( sender_user_id ).isE2eKeyChangeUnconfirmed() )
        unconfirmed_signer = true;
      return sender_speaks ? GroupManager::AspectAuthority{ sender_user_id, false } : GroupManager::AspectAuthority();
    }

    // A signer whose key change nobody confirmed has no authority, whatever it signed.
    if( signature.signerUuid != local_uuid && m_userManager.findUserByUuid( signature.signerUuid ).isE2eKeyChangeUnconfirmed() )
    {
      unconfirmed_signer = true;
      return GroupManager::AspectAuthority();
    }

    QByteArray signing_key;
    if( signature.signerUuid == local_uuid )
      signing_key = mp_signingIdentity ? mp_signingIdentity->publicKey() : QByteArray();
    else
      signing_key = m_userManager.findUserByUuid( signature.signerUuid ).signingPublicKey();
    if( signing_key.isEmpty() && !is_members )
    {
      // Only a pair the arithmetic binds: a members aspect could otherwise vouch a stranger's signing key under someone's E2E key.
      const GroupAspectSigning::MemberKeys vouched = GroupAspectSigning::keysOf( vouched_keys, signature.signerUuid );
      if( Ed25519Utils::isIdentityPair( vouched.e2ePublicKey, vouched.signingPublicKey ) )
        signing_key = vouched.signingPublicKey;
    }

    // **A signer we cannot judge, who is the sender, is the sender**: a
    // member reached only through a relay never handed us its signing
    // key, so its signature cannot be checked -- and a sender with no
    // signing key pinned is exactly the one whose unsigned aspects count
    // by today's rule. Its relayed message's origin is proven by the E2E
    // envelope.
    if( signing_key.isEmpty() && sender_speaks && signature.signerUuid == m_userManager.findUser( sender_user_id ).privateUuid() )
      return GroupManager::AspectAuthority{ sender_user_id, false };

    if( !GroupAspectSigning::verify( signing_key, signed_bytes, signature ) )
      return GroupManager::AspectAuthority();

    any_verified = true;
    return GroupManager::AspectAuthority{ resolveOrMintUserId( signature.signerUuid ), true };
  };

  for( const Aspect aspect : { Aspect::Members, Aspect::Name, Aspect::Admins, Aspect::Avatar } )
  {
    // Last-writer-wins first: an aspect that is not newer is never
    // verified, never refused.
    if( !GroupManager::isNewer( local, incoming, aspect ) )
      continue;

    const GroupManager::AspectAuthority authority = authority_for( payload.aspectSignature( aspect ), payload.aspectBytes( aspect ), aspect == Aspect::Members );
    authorities[ aspect ] = authority;
    // Only an admin's members vouch for keys: a member signing its own
    // list could otherwise map a real admin's uuid to a key of its own
    // and sign as that admin. An admin here, or -- for a group we never
    // saw -- one of the admins the snapshot itself names.
    // By uuid for a group we do not hold: the signer's row may have been made just now, after the translation.
    const bool signer_is_admin = local.isValid() ? local.isAdmin( authority.userId )
                                                 : authority.userId != ID_INVALID && payload.adminUuids().contains( m_userManager.findUser( authority.userId ).privateUuid() );
    if( aspect == Aspect::Members && authority.bySignature && signer_is_admin )
      vouched_keys = payload.memberKeys();
  }

  // The trailing aspects, after the members, each judged as the four are,
  // known or not: their signature covers their bytes as carried.
  for( const GroupTrailingAspect& trailing_aspect : payload.trailingAspects() )
  {
    if( !GroupManager::isNewer( local, trailing_aspect ) )
      continue;
    authorities.trailingAspects.insert( trailing_aspect.aspect,
                                        authority_for( trailing_aspect.signature, payload.trailingAspectBytes( trailing_aspect.aspect ), false ) );
  }

  if( unconfirmed_signer )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "group" << qPrintable( payload.uuid().toString( QUuid::WithoutBraces ) ) << "from user id" << sender_user_id
                         << "-- an aspect sent or signed under a key change nobody confirmed carries no authority";
  return authorities;
}

bool Core::senderRuleHoldsFor( VNumber sender_user_id ) const
{
  const User sender = m_userManager.findUser( sender_user_id );
  // A key change nobody confirmed speaks for no one: its holder may have guessed the uuid.
  if( sender.isE2eKeyChangeUnconfirmed() )
    return false;
  const bool sender_can_sign = !sender.signingPublicKey().isEmpty();
  return !sender_can_sign && !m_deliveringPlaintextRelay;
}

void Core::adoptMembersSignature( VNumber group_id )
{
  // A members aspect a member signed -- its own leave -- is judged
  // elsewhere as a leave against each holder's copy, and a holder that
  // missed an earlier removal would never take it (two members missing,
  // one signer). An admin that applied it signs it as its own, same value,
  // same timestamp: from then on the resync it sends is an admin's word,
  // which any holder takes.
  Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || !mp_signingIdentity || !group.isAdministeredHere() )
    return;

  const GroupAspectSigning::Signature& members_signature = group.aspectSignature( GroupAspectSigning::Aspect::Members );
  if( !members_signature.isSigned() || members_signature.signerUuid == m_userManager.localUser().privateUuid() )
    return;
  const User signer = m_userManager.findUserByUuid( members_signature.signerUuid );
  if( signer.isValid() && group.isAdmin( signer.id() ) )
    return; // an admin's already

  signGroupAspect( group, GroupAspectSigning::Aspect::Members );
  m_groupManager.setGroup( group );
}

void Core::applyGroupMemberCards( VNumber group_id, const QList<QByteArray>& cards )
{
  if( cards.isEmpty() )
    return;

  // Judged against OUR copy of the group once the snapshot is applied:
  // its members were accepted from an admin whose signature verified, and
  // the keys that admin signed decide which card is each member's --
  // never the forwarder's word. On a resync the incoming members are not
  // newer, so this is also what vouches for cards sent then.
  const Group group = m_groupManager.findGroup( group_id );
  const GroupAspectSigning::Signature& members_signature = group.aspectSignature( GroupAspectSigning::Aspect::Members );
  if( !group.isValid() || !members_signature.isSigned() || members_signature.signerUuid == m_userManager.localUser().privateUuid() )
    return; // unsigned (a 5.x admin's), or signed by us: we introduced nobody to ourselves

  const User introducer = m_userManager.findUserByUuid( members_signature.signerUuid );
  if( !introducer.isValid() || !group.isAdmin( introducer.id() ) )
    return; // a leave's own signature introduces nobody

  // An admin whose signature we can check vouches for the keys: an
  // introduction. One we hold no signing key for got its members in by
  // the sender rule: the keys are then taken at gossip level, never as
  // an introduction. Checked once, and only when a card is about to be
  // applied: a resync whose cards are all held costs no signature.
  std::optional<Core::TrustSource> source;
  const auto source_of_cards = [ & ]()
  {
    if( !source )
    {
      const bool vouched = GroupAspectSigning::verify( introducer.signingPublicKey(),
                                                       buildGroupPayload( group ).aspectBytes( GroupAspectSigning::Aspect::Members ), members_signature );
      source = vouched ? Core::TrustSource::Introduced : Core::TrustSource::NetworkGossip;
    }
    return *source;
  };

  for( const QByteArray& card_bytes : cards )
  {
    const IdentityCardPayload card = IdentityCardPayload::fromByteArray( card_bytes );
    const User member = m_userManager.findUserByUuid( card.uuid() );
    if( !member.isValid() || !group.hasUser( member.id() ) )
      continue;
    if( member.identityCard() == card_bytes )
      continue; // held byte for byte: nothing to verify again
    const GroupAspectSigning::MemberKeys signed_keys = GroupAspectSigning::keysOf( group.signedMemberKeys(), card.uuid() );
    if( signed_keys.e2ePublicKey.isEmpty() || signed_keys.e2ePublicKey != card.e2ePublicKey() || signed_keys.signingPublicKey != card.signingPublicKey() )
      continue; // not the keys the admin signed for her
    applyIdentityCard( card_bytes, introducer.id(), source_of_cards() );
  }
}

VNumber Core::resolveOrMintGroupId( const QUuid& group_uuid )
{
  const Group existing_group = m_groupManager.findGroupByUuid( group_uuid );
  if( existing_group.isValid() )
    return existing_group.id();

  return m_vnumberManager.newGroupId();
}

GroupPayload Core::buildGroupPayload( const Group& group, bool with_cards ) const
{
  GroupPayload payload;
  payload.setUuid( group.privateUuid() );
  payload.setName( group.storedName() );
  payload.setSignedName( group.signedName() );
  payload.setColor( group.color() );
  payload.setNameLastModified( group.nameLastModified() );

  QList<QUuid> member_uuids;
  for( VNumber member_id : group.usersId() )
    member_uuids.append( m_userManager.findUser( member_id ).privateUuid() );
  payload.setMemberUuids( member_uuids );
  payload.setMembersLastModified( group.membersLastModified() );

  QList<QUuid> admin_uuids;
  for( VNumber admin_id : group.adminsId() )
    admin_uuids.append( m_userManager.findUser( admin_id ).privateUuid() );
  payload.setAdminUuids( admin_uuids );
  payload.setAdminsLastModified( group.adminsLastModified() );

  payload.setAvatar( group.avatar() );
  payload.setAvatarLastModified( group.avatarLastModified() );

  // Every aspect's signature as we hold it, forwarded unchanged, and
  // the keys the members aspect signs.
  for( int aspect = 0; aspect < static_cast<int>( GroupAspectSigning::Aspect::NumAspects ); ++aspect )
    payload.setAspectSignature( static_cast<GroupAspectSigning::Aspect>( aspect ), group.aspectSignature( static_cast<GroupAspectSigning::Aspect>( aspect ) ) );
  payload.setMemberKeys( group.signedMemberKeys() );
  // Verbatim, the ones this build cannot read too: nobody re-signs what
  // it cannot read, and a newer admin's word goes on with its signature.
  payload.setTrailingAspects( group.trailingAspects() );

  if( with_cards )
  {
    QList<QByteArray> cards;
    for( VNumber member_id : group.usersId() )
    {
      if( member_id == ID_LOCAL_USER )
      {
        const IdentityCardPayload& own_card = localIdentityCard();
        if( own_card.isWellFormed() )
          cards.append( own_card.toByteArray() );
        continue;
      }
      // A copy: findUser() returns the User by value, and a reference into
      // that temporary would dangle past this line.
      const QByteArray card = m_userManager.findUser( member_id ).identityCard();
      if( !card.isEmpty() )
        cards.append( card );
    }
    payload.setMemberCards( GroupPayload::cardsUnderBudget( cards ) ); // the frame is refused whole: never the group for its cards
  }

  return payload;
}

void Core::signGroupAspect( Group& group, GroupAspectSigning::Aspect aspect ) const
{
  // The members aspect signs each member's keys as we hold them now: what
  // makes the cards we forward count as our introduction.
  if( aspect == GroupAspectSigning::Aspect::Members )
  {
    QList<GroupAspectSigning::MemberKeys> member_keys;
    for( VNumber member_id : group.usersId() )
    {
      GroupAspectSigning::MemberKeys keys;
      if( member_id == ID_LOCAL_USER )
      {
        keys.uuid = m_userManager.localUser().privateUuid();
        keys.e2ePublicKey = mp_e2eIdentity ? mp_e2eIdentity->publicKey() : QByteArray();
        keys.signingPublicKey = mp_signingIdentity ? mp_signingIdentity->publicKey() : QByteArray();
      }
      else
      {
        const User member = m_userManager.findUser( member_id );
        keys.uuid = member.privateUuid();
        keys.e2ePublicKey = member.e2ePublicKey();
        keys.signingPublicKey = member.signingPublicKey();
      }
      if( !keys.uuid.isNull() && !keys.e2ePublicKey.isEmpty() )
        member_keys.append( keys );
    }
    group.setSignedMemberKeys( member_keys );
    refreshGroupMemberNames( group );
  }

  // Unsigned with no signing identity: such a node's changes travel as a
  // 5.x admin's do, accepted only from a sender that cannot sign.
  GroupAspectSigning::Signature signature;
  if( mp_signingIdentity )
    signature = GroupAspectSigning::sign( *mp_signingIdentity, m_userManager.localUser().privateUuid(), buildGroupPayload( group ).aspectBytes( aspect ) );
  group.setAspectSignature( aspect, signature );
}

void Core::signTrailingAspect( Group& group, quint8 aspect ) const
{
  GroupTrailingAspect trailing_aspect = group.trailingAspect( aspect );
  if( !trailing_aspect.lastModified.isValid() )
    return; // never set: nothing to sign
  trailing_aspect.signature = mp_signingIdentity ? GroupAspectSigning::sign( *mp_signingIdentity, m_userManager.localUser().privateUuid(),
                                                                             trailing_aspect.signedBytes( group.privateUuid() ) )
                                                 : GroupAspectSigning::Signature();
  group.setTrailingAspect( trailing_aspect );
}

bool Core::refreshGroupMemberNames( Group& group, VNumber renamed_user_id ) const
{
  if( !group.isAdministeredHere() )
    return false; // only an admin's word is taken: a member who leaves signs the members, never this

  GroupTrailingAspect names_aspect = group.trailingAspect( c_memberNamesAspect );
  bool reads = false;
  const QMap<QUuid, QString> held = GroupMemberNames::fromByteArray( names_aspect.value, &reads ).names();
  if( !reads && !names_aspect.value.isEmpty() )
    return false; // not ours to write over
  QMap<QUuid, QString> names;
  for( VNumber member_id : group.usersId() )
  {
    if( member_id == ID_LOCAL_USER )
      continue;
    const User member = m_userManager.findUser( member_id );
    const QString held_name = held.value( member.privateUuid() );
    // Known from themselves, and with no card to say it: never a name another group told us.
    const bool known = member.identityCard().isEmpty() && TextRules::isOwnName( member.profile().displayName(), member.privateUuid() )
                       && ( member.profile().lastModified().isValid() || member.lastConnection().isValid() );
    if( known && ( held_name.isEmpty() || member_id == renamed_user_id ) )
      names.insert( member.privateUuid(), member.profile().displayName() );
    else if( !held_name.isEmpty() )
      names.insert( member.privateUuid(), held_name );
  }

  if( names.isEmpty() && names_aspect.value.isEmpty() )
    return false; // none to tell, none told: no aspect at all
  const QByteArray value = GroupMemberNames( names ).toByteArray( names_aspect.value );
  if( value == names_aspect.value )
    return false;

  names_aspect.value = value;
  names_aspect.lastModified = nextGroupStamp( names_aspect.lastModified );
  group.setTrailingAspect( names_aspect );
  signTrailingAspect( group, c_memberNamesAspect );
  return true;
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void Core::tellLegacyNameToGroups( VNumber user_id )
{
  if( !isLegacyPeer( user_id ) )
    return;
  for( const Group& held_group : m_groupManager.customGroups() )
  {
    if( !held_group.hasUser( user_id ) )
      continue;
    Group group = held_group;
    if( !refreshGroupMemberNames( group, user_id ) )
      continue;
    m_groupManager.setGroup( group );
    emit groupUpdated( group.id() );
    broadcastGroupUpdateToMembers( group );
  }
}
#endif

void Core::applyGroupMemberNames( VNumber group_id, bool names_changed )
{
  const Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() )
    return;
  const GroupTrailingAspect names_aspect = group.trailingAspect( c_memberNamesAspect );
  if( names_aspect.value.isEmpty() )
    return;

  const QMap<QUuid, QString> names = GroupMemberNames::fromByteArray( names_aspect.value ).names();
  for( auto it = names.cbegin(); it != names.cend(); ++it )
  {
    User member = m_userManager.findUserByUuid( it.key() );
    if( !member.isValid() || member.id() == ID_LOCAL_USER || !group.hasUser( member.id() ) )
      continue;
    UserProfile profile = member.profile();
    if( !member.identityCard().isEmpty() || profile.lastModified().isValid() || member.lastConnection().isValid() )
      continue; // heard from: their own word stands
    const QString name = TextRules::cleanName( it.value() );
    if( name == profile.displayName() || TextRules::validateName( name ) != TextRules::NameProblem::None
        || ( !names_changed && TextRules::isOwnName( profile.displayName(), member.privateUuid() ) ) )
      continue;
    profile.setDisplayName( name );
    member.setProfile( profile );
    m_userManager.setUser( member );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << member.id() << "never met, named" << qPrintable( LogText::quoted( name ) ) << "by group id" << group_id;
    emit userUpdated( member.id() );
  }
}

bool Core::mintsGroupRows( const GroupManager::AspectAuthority& authority, const Group& local, const GroupPayload& payload, VNumber inviter_id ) const
{
  if( authority.userId == ID_INVALID )
    return false;
  if( local.isValid() )
    return local.adminsId().isEmpty() || local.isAdmin( authority.userId );
  // Joining: the inviter is the root of trust, or an admin the snapshot names, or anyone when it names none.
  return authority.userId == inviter_id || payload.adminUuids().isEmpty()
         || payload.adminUuids().contains( m_userManager.findUser( authority.userId ).privateUuid() );
}

Group Core::translateIncomingGroupPayload( const GroupPayload& payload, bool mint_members, bool mint_admins )
{
  const VNumber group_id = resolveOrMintGroupId( payload.uuid() );

  Group group( group_id, payload.uuid(), payload.storedName() );
  group.setSignedName( payload.signedName() );
  group.setGroupType( Group::CustomGroup );
  group.setColor( payload.color() );
  group.setNameLastModified( payload.nameLastModified() );

  // The local user resolves to ID_LOCAL_USER either way; a uuid no row holds is minted or left out.
  const auto resolve = [ this ]( const QUuid& uuid, bool mint )
  {
    return mint ? resolveOrMintUserId( uuid ) : m_userManager.findUserByUuid( uuid ).id();
  };
  VNumberSet members;
  for( const QUuid& member_uuid : payload.memberUuids() )
  {
    const VNumber member_id = resolve( member_uuid, mint_members );
    if( member_id != ID_INVALID )
      members.add( member_id );
  }
  // Raw assignment, never setUsers(): resolveOrMintUserId() already maps
  // the local user's own uuid to ID_LOCAL_USER via findUserByUuid() (see
  // its own doc comment), so members already correctly contains it
  // whenever the sender's own snapshot genuinely still includes us --
  // setUsers()'s own ensureLocalUser() would otherwise force it back in
  // even when the snapshot genuinely omits it, silently defeating
  // GroupManager::applyIncomingGroupUpdate()'s own ability to apply a
  // real removal (see Core::rejectStrayGroupMessage()).
  group.usersId() = members;
  group.setMembersLastModified( payload.membersLastModified() );

  VNumberSet admins;
  for( const QUuid& admin_uuid : payload.adminUuids() )
  {
    const VNumber admin_id = resolve( admin_uuid, mint_admins );
    if( admin_id != ID_INVALID )
      admins.add( admin_id );
  }
  group.adminsId() = admins;
  group.setAdminsLastModified( payload.adminsLastModified() );

  group.setAvatar( payload.avatar() );
  group.setAvatarLastModified( payload.avatarLastModified() );

  for( int aspect = 0; aspect < static_cast<int>( GroupAspectSigning::Aspect::NumAspects ); ++aspect )
    group.setAspectSignature( static_cast<GroupAspectSigning::Aspect>( aspect ), payload.aspectSignature( static_cast<GroupAspectSigning::Aspect>( aspect ) ) );
  // **Only the members' keys**: the Members aspect signs a member's keys
  // and nobody else's (GroupAspectSigning::membersBytes()), so a key entry
  // for a uuid the list does not name verifies nothing; kept, it was
  // stored and forwarded at every hop.
  // A set, built once: thousands of entries against thousands of members.
  const QSet<QUuid> member_uuids( payload.memberUuids().cbegin(), payload.memberUuids().cend() );
  QList<GroupAspectSigning::MemberKeys> member_keys;
  member_keys.reserve( payload.memberKeys().size() );
  for( const GroupAspectSigning::MemberKeys& keys : payload.memberKeys() )
  {
    if( member_uuids.contains( keys.uuid ) )
      member_keys.append( keys );
  }
  group.setSignedMemberKeys( member_keys );
  group.setTrailingAspects( payload.trailingAspects() );

  return group;
}

bool Core::isLegacyMemberInDoubt( const Group& group, VNumber user_id ) const
{
  if( m_sharedLegacyAccounts.isEmpty() || group.groupType() != Group::CustomGroup || !isLegacyPeer( user_id ) )
    return false;
  const QUuid user_uuid = m_userManager.findUser( user_id ).privateUuid();
  if( !isLegacyAccountShared( user_uuid ) )
    return false;
  return !group.isAdministeredHere() || group.adminsId().size() > 1;
}

bool Core::isGroupListWithheldFrom( const Group& group, VNumber peer_id ) const
{
  if( isLegacyMemberInDoubt( group, peer_id ) )
    return true;
  if( m_sharedLegacyAccounts.isEmpty() || !isLegacyPeer( peer_id ) )
    return false;
  for( VNumber member_id : group.usersId() )
  {
    if( isLegacyMemberInDoubt( group, member_id ) )
      return true;
  }
  return false;
}

void Core::broadcastGroupUpdateToMembers( const Group& group )
{
  // A change: the cards travel to every member that has not had these very
  // cards yet (a rename or an admin toggle need not resend 300 cards), the
  // snapshot without them to the others.
  GroupPayload payload = buildGroupPayload( group, true );
  const QByteArray cards_digest = groupCardsDigest( payload.memberCards() );
  const Message with_cards( Message::Type::Group, payload.toByteArray() );
  payload.setMemberCards( {} );
  const Message without_cards( Message::Type::Group, payload.toByteArray() );

  // Every member unconditionally, not just the directly-online ones -- see
  // addUserToGroup()'s own doc comment on why gating this on User::Online
  // would silently drop the update for a relay-only-reachable member.
  // **But one known out of sight**: nothing is queued for it, as for the
  // group's messages; the admins in its sight bring it the group when it
  // connects to them.
  VNumberSet members = group.usersId();
  members.remove( ID_LOCAL_USER );
  for( VNumber member_id : members )
  {
    if( isUserKnownOutOfSight( member_id ) || isGroupListWithheldFrom( group, member_id ) )
      continue;
    post( member_id, noteGroupCardsSent( member_id, group.id(), cards_digest ) ? with_cards : without_cards, SmartOutbox::Kind::FanOut );
  }
}

GroupPayload Core::groupPayloadForResync( VNumber peer_id, const Group& group )
{
  // Keys always, cards only when this peer has not had these very cards
  // (~90 KB a snapshot at 300 members otherwise, at every connect). The
  // digest, not the membership stamp: a member's new card, a card
  // learned later, travels without a membership change.
  GroupPayload payload = buildGroupPayload( group, true );
  if( !noteGroupCardsSent( peer_id, group.id(), groupCardsDigest( payload.memberCards() ) ) )
    payload.setMemberCards( {} );
  return payload;
}

bool Core::noteGroupCardsSent( VNumber peer_id, VNumber group_id, const QByteArray& cards_digest )
{
  QByteArray& sent = m_groupCardsSent[ peer_id ][ group_id ];
  if( cards_digest.isEmpty() || sent == cards_digest )
    return false;
  sent = cards_digest;
  return true;
}

void Core::postGroupResync( VNumber peer_id )
{
  if( m_unknownTypeLedger.isTypeRefused( peer_id, static_cast<qint32>( Message::Type::GroupDigest ) ) )
  {
    postGroupSnapshotsForResync( peer_id );
    return;
  }

  // Only the groups it is a member of in our view, as the snapshots this
  // replaces: a group's uuid, and how many we hold, reach nobody else.
  QMap<QUuid, QByteArray> digests;
  for( const Group& group : m_groupManager.customGroups() )
  {
    if( group.hasUser( peer_id ) && !isGroupListWithheldFrom( group, peer_id ) )
      digests.insert( group.privateUuid(), groupDigestOf( group ) );
  }
  if( digests.isEmpty() )
    return;

  post( peer_id, Message( Message::Type::GroupDigest, GroupDigestPayload( digests ).toByteArray() ), SmartOutbox::Kind::Backlog );
  m_networkStats.noteGroupDigestSent();
}

void Core::postGroupSnapshotsForResync( VNumber peer_id )
{
  for( const Group& group : m_groupManager.customGroups() )
  {
    if( group.hasUser( peer_id ) && !isGroupListWithheldFrom( group, peer_id ) )
      post( peer_id, Message( Message::Type::Group, groupPayloadForResync( peer_id, group ).toByteArray() ), SmartOutbox::Kind::Backlog );
  }
}

QDateTime Core::invitationExpiryHere( const QDateTime& expires_at, const QDateTime& sent_at ) const
{
  const qint64 longest_secs = std::max( 0, m_groupsConfig.invitationExpirySecs );
  qint64 life_secs = longest_secs;
  if( expires_at.isValid() && sent_at.isValid() )
    life_secs = std::clamp<qint64>( sent_at.secsTo( expires_at ), 0, longest_secs );
  return m_clockGuard.now().addSecs( life_secs );
}

QByteArray Core::groupDigestOf( const Group& group ) const
{
  return GroupDigest::of( buildGroupPayload( group, true ) );
}

bool Core::takeGroupAnswerTurn( VNumber peer_id, VNumber group_id )
{
  const qint64 now_msecs = m_monotonicClock.elapsed();
  QHash<VNumber, qint64>& answered_at = m_groupAnsweredAtMsecs[ peer_id ];
  const auto last = answered_at.constFind( group_id );
  if( last != answered_at.constEnd() && now_msecs - *last < c_minMsecsBetweenGroupAnswers )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not answering user id" << peer_id << "for group id" << group_id
                       << "again -- answered" << ( now_msecs - *last ) << "ms ago";
    return false;
  }
  answered_at.insert( group_id, now_msecs );
  return true;
}

bool Core::tellNotMember( VNumber peer_id, const Group& group, SmartOutbox::Kind kind )
{
  const User peer = m_userManager.findUser( peer_id );
  if( !peer.isValid() || !mp_signingIdentity || !group.isAdministeredHere() )
    return false; // only an admin's word can be checked: anyone else tells nothing
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( peer_id ) )
    return false; // BeeBEEP 5 has no such message
#endif
  const GroupNotMemberPayload notice( group.privateUuid(), peer.privateUuid(), group.membersLastModified(), m_userManager.localUser().privateUuid(), *mp_signingIdentity );
  if( notice.signature().isEmpty() )
    return false;
  post( peer_id, Message( Message::Type::GroupNotMember, notice.toByteArray() ), kind );
  return true;
}

void Core::onGroupNotMemberReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const GroupNotMemberPayload notice = GroupNotMemberPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  Group group = m_groupManager.findGroupByUuid( notice.groupUuid() );
  const auto ignore = [ this, sender_user_id, &notice ]( const char* why )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a GroupNotMember for group" << qPrintable( notice.groupUuid().toString( QUuid::WithoutBraces ) )
                       << "from user id" << sender_user_id << "--" << why;
  };
  if( !group.isValid() || group.groupType() != Group::CustomGroup || !group.hasUser( ID_LOCAL_USER ) )
    return ignore( "not a group we are in" );
  if( notice.removedUuid() != m_userManager.localUser().privateUuid() )
    return ignore( "it removes someone else" );

  // Our copy as it counts: a stamp of ours no admin would take bounds no notice.
  refreshGroupStampCeilings();
  const Group held = m_groupManager.asItCounts( group );

  // **Only an admin of our own copy whose key verifies it**: never a
  // removal on a claim we cannot check.
  const User signer = m_userManager.findUserByUuid( notice.signerUuid() );
  if( !signer.isValid() || !held.isAdmin( signer.id() ) )
    return ignore( "its signer is not an admin of our copy" );
  if( !notice.verify( signer.signingPublicKey() ) )
    return ignore( "its signature does not verify with the admin's key we hold" );

  // The stamp under the members' own rules: past the ceiling a clock far
  // ahead wrote it, none at all while our own clock looks wrong.
  const QDateTime ceiling = groupStampCeiling();
  if( ceiling.isValid() && notice.stamp() > ceiling )
    return ignore( "its stamp is past the ceiling a clock may be ahead" );
  // Newer than our members and than any notice taken: never replayed past a re-add.
  if( held.membersLastModified().isValid() && notice.stamp() <= held.membersLastModified() )
    return ignore( "not newer than our members" );
  if( held.notMemberNoticeAt().isValid() && notice.stamp() <= held.notMemberNoticeAt() )
    return ignore( "not newer than the notice already taken" );

  // Out, as an admin's snapshot without us would put us -- a re-add then
  // needs a new invitation -- but marked with its signer, so a snapshot
  // showing that signer no admin when it signed brings us back; and our
  // members' stamp untouched, so a later re-add is never older than a far
  // stamp.
  group.removeUser( ID_LOCAL_USER );
  group.setNotMemberNoticeAt( notice.stamp() );
  group.setNotMemberNoticeSigner( signer.id() );
  group.setRemovedByNotice( true );
  m_groupManager.setGroup( group );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "no longer a member of group id" << group.id() << "-- told by admin user id" << signer.id();
  emit groupUpdated( group.id() );
}

bool Core::couldTakeGroupSnapshot( const QUuid& group_uuid, const Group& local ) const
{
  return ( local.isValid() && GroupManager::takesSnapshotsAsAMember( local ) ) || m_groupAcceptances.contains( group_uuid );
}

void Core::onGroupDigestReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const GroupDigestPayload payload = GroupDigestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }
  if( m_deliveringPlaintextRelay )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a GroupDigest relayed in plaintext, claimed by user id" << sender_user_id;
    return;
  }

  const qint64 now_msecs = m_monotonicClock.elapsed();
  QHash<QUuid, qint64>& asked_at = m_groupAskedAtMsecs[ sender_user_id ];
  QList<QUuid> asked;
  for( auto it = payload.digests().cbegin(); it != payload.digests().cend(); ++it )
  {
    const Group local = m_groupManager.findGroupByUuid( it.key() );
    const bool is_custom = local.isValid() && local.groupType() == Group::CustomGroup;

    // It missed its removal: our snapshot, which no longer names it, tells
    // it -- once per group per run. Only while we are a member ourselves:
    // a group we left is no longer ours to speak for. **Still asked when
    // its digest differs**: our own view may be the stale one (it was
    // added back), and its snapshot is judged aspect by aspect as any.
    if( is_custom && !local.hasUser( sender_user_id ) && local.hasUser( ID_LOCAL_USER ) && !m_groupRemovalsTold[ sender_user_id ].contains( local.id() ) )
    {
      m_groupRemovalsTold[ sender_user_id ].insert( local.id() );
      qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "lists group id" << local.id()
                         << "it is no longer a member of -- telling it once, if we are an admin";
      static_cast<void>( tellNotMember( sender_user_id, local ) );
    }

    // The cheap refusals first: a group we neither hold nor are joining
    // never reaches the gate, so its table holds only groups we have.
    if( !couldTakeGroupSnapshot( it.key(), is_custom ? local : Group() ) )
      continue;

    // **Deliberately a gate before the digest, not a cache of it**: our
    // digest covers the members' cards, which change by many paths, and a
    // cached one gone stale would silently stop repair; recomputed at
    // most once per (peer, group) a minute, however often the peer posts
    // -- tens of MB of SHA-256 a second otherwise at 50 groups of 300.
    // Checked, not only asked: a digest that matched within the minute is
    // not computed again on the same link. Per link too: a link coming up
    // clears this peer's gate (handleTransportUp()), since a reconnect's
    // digest is the only repair of what changed while it was away.
    const auto last = asked_at.constFind( it.key() );
    if( last != asked_at.constEnd() && now_msecs - *last < c_minMsecsBetweenGroupAnswers )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not checking group" << qPrintable( it.key().toString( QUuid::WithoutBraces ) )
                         << "of user id" << sender_user_id << "again -- checked" << ( now_msecs - *last ) << "ms ago";
      continue;
    }
    asked_at.insert( it.key(), now_msecs );
    if( is_custom && groupDigestOf( local ) == it.value() )
      continue;
    asked.append( it.key() );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "group digest from user id" << sender_user_id << "names" << payload.digests().size()
                     << "group(s) --" << asked.size() << "to ask for";
  if( asked.isEmpty() )
    return;

  post( sender_user_id, Message( Message::Type::GroupRequest, GroupRequestPayload( asked ).toByteArray() ), SmartOutbox::Kind::Backlog );
  m_networkStats.noteGroupRequestSent();
}

void Core::onGroupRequestReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const GroupRequestPayload payload = GroupRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }
  if( m_deliveringPlaintextRelay )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a GroupRequest relayed in plaintext, claimed by user id" << sender_user_id;
    return;
  }

  for( const QUuid& group_uuid : payload.groupUuids() )
  {
    const Group group = m_groupManager.findGroupByUuid( group_uuid );
    if( !group.isValid() || group.groupType() != Group::CustomGroup || !group.hasUser( sender_user_id ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not answering user id" << sender_user_id << "for group"
                         << qPrintable( group_uuid.toString( QUuid::WithoutBraces ) ) << "-- not a member of it here";
      continue;
    }

    if( isGroupListWithheldFrom( group, sender_user_id ) || !takeGroupAnswerTurn( sender_user_id, group.id() ) )
      continue;

    post( sender_user_id, Message( Message::Type::Group, groupPayloadForResync( sender_user_id, group ).toByteArray() ), SmartOutbox::Kind::Backlog );
    m_networkStats.noteGroupSnapshotAnswered();
  }
}

QByteArray Core::groupCardsDigest( const QList<QByteArray>& cards )
{
  if( cards.isEmpty() )
    return QByteArray();
  QCryptographicHash hash( QCryptographicHash::Sha256 );
  for( const QByteArray& card : cards )
  {
    const quint32 size = static_cast<quint32>( card.size() );
    hash.addData( QByteArrayView( reinterpret_cast<const char*>( &size ), sizeof( size ) ) );
    hash.addData( card );
  }
  return hash.result();
}
