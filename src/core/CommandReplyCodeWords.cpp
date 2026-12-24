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



#include "CommandReplyCodeWords.h"
#include "CircleRefusalWords.h"
#include "GroupRefusalWords.h"
#include "PresetMessageRefusalWords.h"

namespace CommandReplyCodeWords
{

QString codeWord( CommandReplyCode code )
{
  switch( code )
  {
  case CommandReplyCode::NotAuthenticated:
    return QStringLiteral( "notAuthenticated" );
  case CommandReplyCode::InvalidPassword:
    return QStringLiteral( "invalidPassword" );
  case CommandReplyCode::NoPasswordConfigured:
    return QStringLiteral( "noPasswordConfigured" );
  case CommandReplyCode::MalformedJson:
    return QStringLiteral( "malformedJson" );
  case CommandReplyCode::UnknownCommand:
    return QStringLiteral( "unknownCommand" );
  case CommandReplyCode::MissingField:
    return QStringLiteral( "missingField" );
  case CommandReplyCode::ScopeTooLow:
    return QStringLiteral( "scopeTooLow" );
  case CommandReplyCode::PathNotAllowed:
    return QStringLiteral( "pathNotAllowed" );
  case CommandReplyCode::UnknownEvent:
    return QStringLiteral( "unknownEvent" );
  case CommandReplyCode::InvalidType:
    return QStringLiteral( "invalidType" );
  case CommandReplyCode::InvalidValue:
    return QStringLiteral( "invalidValue" );
  case CommandReplyCode::DefaultChatTooManyPeople:
    return QStringLiteral( "defaultChatTooManyPeople" );
  case CommandReplyCode::DefaultChatTooLong:
    return QStringLiteral( "defaultChatTooLong" );
  case CommandReplyCode::DefaultChatTooFast:
    return QStringLiteral( "defaultChatTooFast" );
  case CommandReplyCode::DefaultChatNobodyOnline:
    return QStringLiteral( "defaultChatNobodyOnline" );
  case CommandReplyCode::DefaultChatTextOnly:
    return QStringLiteral( "defaultChatTextOnly" );
  case CommandReplyCode::NetworkNotStarted:
    return QStringLiteral( "networkNotStarted" );
  case CommandReplyCode::NoWindow:
    return QStringLiteral( "noWindow" );
  case CommandReplyCode::DebugBuildOnly:
    return QStringLiteral( "debugBuildOnly" );
  case CommandReplyCode::ConnectionTestRunning:
    return QStringLiteral( "connectionTestRunning" );
  case CommandReplyCode::InterfaceNotAnswering:
    return QStringLiteral( "interfaceNotAnswering" );
  case CommandReplyCode::UserNotFound:
    return GroupRefusalWords::refusalWord( GroupRefusal::UserNotFound );
  case CommandReplyCode::LocalUser:
    return GroupRefusalWords::refusalWord( GroupRefusal::LocalUser );
  case CommandReplyCode::PublicAnnouncementsLocked:
    return QStringLiteral( "publicAnnouncementsLocked" );
  case CommandReplyCode::SecureDeleteLocked:
    return QStringLiteral( "secureDeleteLocked" );
  case CommandReplyCode::AutoAcceptKeyChangesLocked:
    return QStringLiteral( "autoAcceptKeyChangesLocked" );
  case CommandReplyCode::VoiceMessagesLocked:
    return QStringLiteral( "voiceMessagesLocked" );
  case CommandReplyCode::BluetoothUseLocked:
    return QStringLiteral( "bluetoothUseLocked" );
  case CommandReplyCode::KeepMessagesLocked:
    return QStringLiteral( "keepMessagesLocked" );
  case CommandReplyCode::DefaultChatReceiveOnly:
    return QStringLiteral( "defaultChatReceiveOnly" );
  case CommandReplyCode::DisplayNameLocked:
    return QStringLiteral( "displayNameLocked" );
  case CommandReplyCode::OfficeLocked:
    return QStringLiteral( "officeLocked" );
  case CommandReplyCode::DefaultChat:
    return QStringLiteral( "defaultChat" );
  case CommandReplyCode::AlreadyHidden:
    return QStringLiteral( "alreadyHidden" );
  case CommandReplyCode::UserOnline:
    return QStringLiteral( "userOnline" );
  case CommandReplyCode::Blocked:
    return GroupRefusalWords::refusalWord( GroupRefusal::Blocked );
  case CommandReplyCode::NumCommandReplyCodes:
    break;
  }
  return QString();
}

QStringList allCodeWords()
{
  QStringList words;
  for( int value = 0; value < static_cast<int>( CommandReplyCode::NumCommandReplyCodes ); ++value )
    words.append( codeWord( static_cast<CommandReplyCode>( value ) ) );
  for( int value = static_cast<int>( GroupRefusal::None ) + 1; value < static_cast<int>( GroupRefusal::NumGroupRefusals ); ++value )
  {
#ifndef BEEBEEP_USE_LEGACY_BRIDGE
    if( static_cast<GroupRefusal>( value ) == GroupRefusal::LegacyPeer )
      continue; // no 5.x peer in a build without the bridge: no reply carries it
#endif
    if( static_cast<GroupRefusal>( value ) == GroupRefusal::UserNotFound || static_cast<GroupRefusal>( value ) == GroupRefusal::LocalUser
        || static_cast<GroupRefusal>( value ) == GroupRefusal::Blocked )
      continue; // the word CommandReplyCode's own UserNotFound, LocalUser or Blocked already listed: one word, one meaning, listed once
    words.append( GroupRefusalWords::refusalWord( static_cast<GroupRefusal>( value ) ) );
  }
  for( int value = static_cast<int>( CircleRefusal::None ) + 1; value < static_cast<int>( CircleRefusal::NumCircleRefusals ); ++value )
    words.append( CircleRefusalWords::refusalWord( static_cast<CircleRefusal>( value ) ) );
  for( int value = static_cast<int>( PresetMessageRefusal::None ) + 1; value < static_cast<int>( PresetMessageRefusal::NumPresetMessageRefusals ); ++value )
    words.append( PresetMessageRefusalWords::refusalWord( static_cast<PresetMessageRefusal>( value ) ) );
  return words;
}

} // namespace CommandReplyCodeWords
