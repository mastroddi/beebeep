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

#include "SmartKeyChangeHold.h"
#include "ChatMessageDeletePayload.h"
#include "ChatMessageEditPayload.h"
#include "ChatMessagePayload.h"
#include "ChatMessageReactionPayload.h"
#include "ChatMessageReadPayload.h"

bool SmartKeyChangeHold::holds( Message::Type type ) noexcept
{
  switch( type )
  {
  // What any linked peer gets, or how the person verifies the new key.
  case Message::Type::Undefined:
  case Message::Type::SelfTest:
  case Message::Type::Hello:
  case Message::Type::Bye:
  case Message::Type::Ping:
  case Message::Type::Pong:
  case Message::Type::Identity:
  case Message::Type::UserPreferences:
  case Message::Type::UserProfileRequest:
  case Message::Type::UserAvatarRequest:
  case Message::Type::ChatMessageReceipt:
  case Message::Type::ChatMessageReadRequest:
  case Message::Type::UserIdentityRequest:
  case Message::Type::UserIdentity:
  case Message::Type::Relay:
  case Message::Type::PeerListGossip:
  case Message::Type::FileChunk:
  case Message::Type::FileChunkAck:
  case Message::Type::FileTransferControl:
  case Message::Type::RelayRefusal:
  case Message::Type::LinkRetire:
  case Message::Type::LinkRetireAck:
  case Message::Type::PeerListDigest:
  case Message::Type::PeerListRequest:
  case Message::Type::PeerCheck:
  case Message::Type::UnknownTypeNotice:
  case Message::Type::ChatMessageChangeAck:
  case Message::Type::ConnectionTestRequest:
  case Message::Type::ConnectionTestReply:
  case Message::Type::IdentityCardRequest:
  case Message::Type::IdentityCards:
  case Message::Type::LanEndpoints:
  case Message::Type::PreferencesExchange:
  case Message::Type::AnnounceBinding:
  case Message::Type::SightDeclaration:
  // Our photo goes to every linked peer, a stranger included: held, it protected nothing.
  case Message::Type::UserAvatar:
    return false;
  case Message::Type::ChatMessageReaction:
    return c_holdsReactions;
  // What the contact it replaced was shown: our profile, when we read and type.
  case Message::Type::UserProfile:
  case Message::Type::ChatMessageRead:
  case Message::Type::TypingIndicator:
  // What the person wrote, asked for, played or said.
  case Message::Type::ChatMessage:
  case Message::Type::ChatMessageEdit:
  case Message::Type::ChatMessageDelete:
  case Message::Type::ChatPollVote:
  case Message::Type::ChatPollClose:
  case Message::Type::FileTransferRequest:
  case Message::Type::PluginData:
  case Message::Type::LiveChannelFrame:
  // What the person's groups and photos are: the new key may be someone else's.
  case Message::Type::Group:
  case Message::Type::GroupDigest:
  case Message::Type::GroupRequest:
  case Message::Type::GroupNotMember:
  case Message::Type::PresenceStatus: // what the person is doing: never to an unconfirmed key (drops(): told fresh at the confirmation)
  case Message::Type::NumMessageTypes:
    break;
  }
  return true; // a raw value outside the enum too
}

bool SmartKeyChangeHold::isForEveryone( const Message& message, const QUuid& room_uuid )
{
  if( room_uuid.isNull() )
    return false;

  bool ok = false;
  QUuid group_uuid;
  switch( message.type() )
  {
  case Message::Type::ChatMessage:
    group_uuid = ChatMessagePayload::fromByteArray( message.data(), &ok ).groupUuid();
    break;
  case Message::Type::ChatMessageEdit:
    group_uuid = ChatMessageEditPayload::fromByteArray( message.data(), &ok ).groupUuid();
    break;
  case Message::Type::ChatMessageDelete:
    group_uuid = ChatMessageDeletePayload::fromByteArray( message.data(), &ok ).groupUuid();
    break;
  case Message::Type::ChatMessageReaction:
    group_uuid = ChatMessageReactionPayload::fromByteArray( message.data(), &ok ).groupUuid();
    break;
  default:
    return false;
  }
  return ok && group_uuid == room_uuid;
}

bool SmartKeyChangeHold::drops( Message::Type type ) noexcept
{
  return type == Message::Type::TypingIndicator || type == Message::Type::PresenceStatus;
}

bool SmartKeyChangeHold::supersedes( const Message& newer, const Message& queued )
{
  if( newer.type() != queued.type() )
    return false;
  switch( newer.type() )
  {
  case Message::Type::UserProfile:
    return true;
  case Message::Type::ChatMessageRead:
  {
    bool newer_ok = false;
    bool queued_ok = false;
    const ChatMessageReadPayload newer_read = ChatMessageReadPayload::fromByteArray( newer.data(), &newer_ok );
    const ChatMessageReadPayload queued_read = ChatMessageReadPayload::fromByteArray( queued.data(), &queued_ok );
    return newer_ok && queued_ok && newer_read.messageUuids().isEmpty() && newer_read.chatUuid() == queued_read.chatUuid();
  }
  default:
    return false;
  }
}
