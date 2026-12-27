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

#include "SmartMessageChange.h"
#include "CoreTypes.h"
#include "TextRules.h"

namespace
{

/** @brief Refusal::None while now is within window_secs of the message's creation, TooLate past it, TurnedOff for a window of 0. */
SmartMessageChange::Refusal windowRefusal( const ChatMessage& message, const QDateTime& now, int window_secs, bool may_have_arrived )
{
  if( window_secs <= 0 )
    return SmartMessageChange::Refusal::TurnedOff;
  if( !may_have_arrived )
    return SmartMessageChange::Refusal::None; // nobody has it yet: no record to protect
  if( !message.timestamp().isValid() || message.timestamp().secsTo( now ) > window_secs )
    return SmartMessageChange::Refusal::TooLate;
  return SmartMessageChange::Refusal::None;
}

} // anonymous namespace

bool SmartMessageChange::isEditableKind( const ChatMessage& message ) noexcept
{
  return message.senderId() == ID_LOCAL_USER && !message.isDeleted() && !message.hasAttachment() && !message.isForwarded()
         && !message.isAutoResponse() && !message.isSystemLine() && !message.isInvitation() && !message.isInvitationAnswer()
         && !message.isPluginInvitation() && !message.isPluginInvitationAnswer() && !message.isPluginMissedAttempt()
         && !message.isPoll(); // an edit after the first vote would change what was voted for
}

bool SmartMessageChange::isDeletableKind( const ChatMessage& message ) noexcept
{
  return message.senderId() == ID_LOCAL_USER && !message.isDeleted() && !message.isSystemLine() && !message.isInvitation()
         && !message.isInvitationAnswer() && !message.isPluginInvitation() && !message.isPluginInvitationAnswer() && !message.isPluginMissedAttempt();
}

bool SmartMessageChange::mayHaveArrived( const ChatMessage& message, const VNumberSet& left_before_start )
{
  for( VNumber recipient_id : message.recipients() )
  {
    if( recipient_id == ID_LOCAL_USER )
      continue;
    const ChatMessage::ReceiptState state = message.recipientState( recipient_id );
    if( state == ChatMessage::ReceiptState::Sent || state == ChatMessage::ReceiptState::Delivered || state == ChatMessage::ReceiptState::Read
        || ( state == ChatMessage::ReceiptState::Pending && left_before_start.contains( recipient_id ) ) )
      return true;
  }
  return false;
}

SmartMessageChange::Refusal SmartMessageChange::editRefusal( const ChatMessage& message, const QDateTime& now, const MessageChangeConfig& config, bool may_have_arrived )
{
  if( !message.isValid() )
    return Refusal::NotFound;
  if( message.senderId() != ID_LOCAL_USER )
    return Refusal::NotOwn;
  if( message.isDeleted() )
    return Refusal::AlreadyDeleted;
  if( !isEditableKind( message ) )
    return Refusal::NotChangeable;
  return windowRefusal( message, now, config.messageEditWindowSecs, may_have_arrived );
}

SmartMessageChange::Refusal SmartMessageChange::editRefusal( const ChatMessage& message, const QString& new_text, const QDateTime& now, const MessageChangeConfig& config,
                                                             bool may_have_arrived, int max_room_text_bytes )
{
  const Refusal refusal = editRefusal( message, now, config, may_have_arrived );
  if( refusal != Refusal::None )
    return refusal;
  if( new_text.trimmed().isEmpty() )
    return Refusal::EmptyText;
  if( !TextRules::isChatTextWithinLimit( new_text ) || ( message.groupId() == ID_DEFAULT_CHAT && TextRules::utf8Size( new_text ) > max_room_text_bytes ) )
    return Refusal::TooLong;
  if( new_text == message.text() )
    return Refusal::Unchanged;
  return Refusal::None;
}

SmartMessageChange::Refusal SmartMessageChange::deleteRefusal( const ChatMessage& message, const QDateTime& now, const MessageChangeConfig& config, bool may_have_arrived )
{
  if( !message.isValid() )
    return Refusal::NotFound;
  if( message.senderId() != ID_LOCAL_USER )
    return Refusal::NotOwn;
  if( message.isDeleted() )
    return Refusal::AlreadyDeleted;
  if( !isDeletableKind( message ) )
    return Refusal::NotChangeable;
  return windowRefusal( message, now, config.messageDeleteWindowSecs, may_have_arrived );
}

bool SmartMessageChange::needsEditStamp( bool may_have_arrived ) noexcept
{
  return may_have_arrived;
}

SmartMessageChange::Treatment SmartMessageChange::treatmentOf( ChatMessage::ReceiptState state, bool left_before_start, bool is_delete ) noexcept
{
  switch( state )
  {
  case ChatMessage::ReceiptState::Pending:
    if( left_before_start )
      return Treatment::Hold;
    return is_delete ? Treatment::Withdraw : Treatment::Rewrite;
  case ChatMessage::ReceiptState::Sent:
    return Treatment::Hold;
  case ChatMessage::ReceiptState::Delivered:
  case ChatMessage::ReceiptState::Read:
    return Treatment::SendNow;
  case ChatMessage::ReceiptState::Failed:
  case ChatMessage::ReceiptState::NumReceiptStates:
    break;
  }
  return Treatment::Nothing;
}

QString SmartMessageChange::refusalWord( Refusal refusal )
{
  switch( refusal )
  {
  case Refusal::None: return QString();
  case Refusal::NotFound: return QStringLiteral( "notFound" );
  case Refusal::NotOwn: return QStringLiteral( "notOwn" );
  case Refusal::NotChangeable: return QStringLiteral( "notChangeable" );
  case Refusal::AlreadyDeleted: return QStringLiteral( "alreadyDeleted" );
  case Refusal::TurnedOff: return QStringLiteral( "turnedOff" );
  case Refusal::TooLate: return QStringLiteral( "tooLate" );
  case Refusal::EmptyText: return QStringLiteral( "emptyText" );
  case Refusal::TooLong: return QStringLiteral( "tooLong" );
  case Refusal::Unchanged: return QStringLiteral( "unchanged" );
  case Refusal::NumRefusals: break;
  }
  return QStringLiteral( "unknown" );
}
