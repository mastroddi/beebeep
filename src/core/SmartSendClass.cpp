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

#include "SmartSendClass.h"

SmartSendClass::Class SmartSendClass::classOf( Message::Type message_type ) noexcept
{
  // A switch with no default: a new Message::Type is a compile-time
  // decision here (-Wswitch), never silently Control.
  switch( message_type )
  {
  case Message::Type::FileChunk:
    return Class::Bulk;
  case Message::Type::LiveChannelFrame: // a live session's frame on the TCP fallback: late is useless
    return Class::Media;
  case Message::Type::LinkRetire:
  case Message::Type::LinkRetireAck:
    return Class::Fence;
  case Message::Type::Undefined:
  case Message::Type::SelfTest:
  case Message::Type::Hello:
  case Message::Type::Bye:
  case Message::Type::Ping:
  case Message::Type::Pong:
  case Message::Type::Identity:
  case Message::Type::UserPreferences:
  case Message::Type::UserProfileRequest:
  case Message::Type::UserProfile:
  case Message::Type::UserAvatarRequest:
  case Message::Type::UserAvatar:
  case Message::Type::Group:
  case Message::Type::ChatMessage:
  case Message::Type::ChatMessageReceipt:
  case Message::Type::ChatMessageRead:
  case Message::Type::ChatMessageReadRequest:
  case Message::Type::UserIdentityRequest:
  case Message::Type::UserIdentity:
  case Message::Type::Relay:          // never opened here: a relayed chunk is Control too
  case Message::Type::PeerListGossip:
  case Message::Type::FileTransferRequest:
  case Message::Type::FileChunkAck:   // the receiver's acks never wait behind its own outgoing chunks
  case Message::Type::FileTransferControl:
  case Message::Type::TypingIndicator:
  case Message::Type::RelayRefusal:
  case Message::Type::ChatMessageReaction:
  case Message::Type::ChatMessageEdit:
  case Message::Type::ChatMessageDelete:
  case Message::Type::ChatMessageChangeAck:
  case Message::Type::ConnectionTestRequest:
  case Message::Type::ConnectionTestReply:
  case Message::Type::IdentityCardRequest:
  case Message::Type::IdentityCards:
  case Message::Type::ChatPollVote:
  case Message::Type::ChatPollClose:
  case Message::Type::LanEndpoints:
  case Message::Type::GroupDigest:
  case Message::Type::GroupRequest:
  case Message::Type::PreferencesExchange:
  case Message::Type::GroupNotMember:
  case Message::Type::PresenceStatus:
  case Message::Type::AnnounceBinding:
  case Message::Type::SightDeclaration:
  case Message::Type::PeerListDigest:
  case Message::Type::PeerListRequest:
  case Message::Type::PeerCheck:
  case Message::Type::UnknownTypeNotice:
  case Message::Type::PluginData:
  case Message::Type::NumMessageTypes:
    return Class::Control;
  }
  return Class::Control;
}

SmartSendClass::Class SmartSendClass::classFor( Message::Type message_type, std::optional<Class> hint ) noexcept
{
  const Class decided = classOf( message_type );
  if( hint.has_value() && ( *hint == Class::Media || *hint == Class::Bulk ) && message_type == Message::Type::PluginData && decided == Class::Control )
    return *hint;
  return decided;
}

std::optional<SmartSendClass::Class> SmartSendClass::hintFor( SendPriority priority ) noexcept
{
  switch( priority )
  {
  case SendPriority::Media: return Class::Media;
  case SendPriority::Bulk: return Class::Bulk;
  case SendPriority::Control:
  case SendPriority::Chat:
  case SendPriority::NumSendPriorities:
    break;
  }
  return std::nullopt;
}

QString SmartSendClass::name( Class send_class )
{
  switch( send_class )
  {
  case Class::Control: return QStringLiteral( "control" );
  case Class::Media: return QStringLiteral( "media" );
  case Class::Bulk: return QStringLiteral( "bulk" );
  case Class::Fence: return QStringLiteral( "fence" );
  case Class::NumClasses: break;
  }
  return QStringLiteral( "unknown" );
}
