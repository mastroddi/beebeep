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

#include "ChatMessagePreview.h"
#include "ChatMessage.h"
#include "ChatMessageAttachment.h"
#include "ChatPreviewSource.h"
#include "DurationText.h"
#include "PluginShownName.h"
#include "RemoteFileName.h"

#include <QCoreApplication>

namespace ChatMessagePreview
{

namespace
{
  QString voiceMessageText( qint64 duration_ms )
  {
    if( duration_ms <= 0 )
      return QCoreApplication::translate( "ChatMessagePreview", "Voice message" );

    return QCoreApplication::translate( "ChatMessagePreview", "Voice message (%1)", "%1 is the note's length: 4s, 4m,32s" ).arg( DurationText::compact( duration_ms ) );
  }
}

QString attachmentText( const ChatMessageAttachment& attachment )
{
  if( attachment.isVoiceMessage )
    return voiceMessageText( attachment.durationMs );
  return QCoreApplication::translate( "ChatMessagePreview", "Sent a file" );
}

QString quotedAttachmentText( const ChatMessageAttachment& attachment )
{
  if( attachment.fileName.isEmpty() )
    return QString();
  if( attachment.isVoiceMessage )
    return voiceMessageText( attachment.durationMs );
  return RemoteFileName::shownName( attachment.fileName );
}

QString quotedAttachmentIconName( const ChatMessageAttachment& attachment )
{
  if( attachment.fileName.isEmpty() )
    return QString();
  return attachment.isVoiceMessage ? QStringLiteral( "mic" ) : QStringLiteral( "file" );
}

QString invitationText( const QString& group_name )
{
  return QCoreApplication::translate( "ChatMessagePreview", "Invitation to %1", "%1 is the group's name" ).arg( group_name );
}

QString invitationAnswerText( GroupInvitationAnswer::Answer answer, bool is_own, const QString& sender_name, const QString& group_name, bool automatic, const QString& inviter_name )
{
  // No name at hand (a group we never held, its invitation not loaded):
  // the line without it, never "a group".
  const bool named = !group_name.isEmpty();
  switch( answer )
  {
  case GroupInvitationAnswer::Answer::Accept:
    // Accepted by itself: nobody was asked, so the line says what happened
    // to us, not what we did.
    if( is_own && automatic )
      return named ? QCoreApplication::translate( "ChatMessagePreview", "%1 added you to %2", "%1 is the person who invited, %2 the group's name" ).arg( inviter_name, group_name )
                   : QCoreApplication::translate( "ChatMessagePreview", "%1 added you to a group" ).arg( inviter_name );
    if( is_own )
      return named ? QCoreApplication::translate( "ChatMessagePreview", "You accepted the invitation to %1" ).arg( group_name )
                   : QCoreApplication::translate( "ChatMessagePreview", "You accepted the invitation" );
    return named ? QCoreApplication::translate( "ChatMessagePreview", "%1 accepted the invitation to %2" ).arg( sender_name, group_name )
                 : QCoreApplication::translate( "ChatMessagePreview", "%1 accepted the invitation" ).arg( sender_name );
  case GroupInvitationAnswer::Answer::Decline:
    if( is_own )
      return named ? QCoreApplication::translate( "ChatMessagePreview", "You declined the invitation to %1" ).arg( group_name )
                   : QCoreApplication::translate( "ChatMessagePreview", "You declined the invitation" );
    return named ? QCoreApplication::translate( "ChatMessagePreview", "%1 declined the invitation to %2" ).arg( sender_name, group_name )
                 : QCoreApplication::translate( "ChatMessagePreview", "%1 declined the invitation" ).arg( sender_name );
  case GroupInvitationAnswer::Answer::NoLongerValid:
    return named ? QCoreApplication::translate( "ChatMessagePreview", "The invitation to %1 is no longer valid" ).arg( group_name )
                 : QCoreApplication::translate( "ChatMessagePreview", "The invitation is no longer valid" );
  case GroupInvitationAnswer::Answer::NumAnswers:
    break;
  }
  return QString();
}

QString pluginInvitationText( const QString& plugin_name, const QString& mode_name )
{
  if( mode_name.isEmpty() || mode_name == plugin_name )
    return QCoreApplication::translate( "ChatMessagePreview", "Invitation to %1", "%1 is the plugin's name" ).arg( plugin_name );
  return QCoreApplication::translate( "ChatMessagePreview", "Invitation to %1 (%2)", "%1 is the plugin's name, %2 the mode's" ).arg( plugin_name, mode_name );
}

QString pluginInvitationAnswerText( PluginInvitationAnswer::Answer answer, bool is_own, const QString& sender_name, const QString& plugin_name, const QString& mode_name,
                                    bool is_game )
{
  const QString what = mode_name.isEmpty() || mode_name == plugin_name ? plugin_name : QStringLiteral( "%1 (%2)" ).arg( plugin_name, mode_name );
  const bool named = !plugin_name.isEmpty();
  switch( answer )
  {
  case PluginInvitationAnswer::Answer::Accept:
    if( is_own )
      return named ? QCoreApplication::translate( "ChatMessagePreview", "You accepted the invitation to %1" ).arg( what )
                   : QCoreApplication::translate( "ChatMessagePreview", "You accepted the invitation" );
    return named ? QCoreApplication::translate( "ChatMessagePreview", "%1 accepted the invitation to %2" ).arg( sender_name, what )
                 : QCoreApplication::translate( "ChatMessagePreview", "%1 accepted the invitation" ).arg( sender_name );
  case PluginInvitationAnswer::Answer::Decline:
    if( is_own )
      return named ? QCoreApplication::translate( "ChatMessagePreview", "You declined the invitation to %1" ).arg( what )
                   : QCoreApplication::translate( "ChatMessagePreview", "You declined the invitation" );
    return named ? QCoreApplication::translate( "ChatMessagePreview", "%1 declined the invitation to %2" ).arg( sender_name, what )
                 : QCoreApplication::translate( "ChatMessagePreview", "%1 declined the invitation" ).arg( sender_name );
  case PluginInvitationAnswer::Answer::Busy:
    if( is_own )
      return named ? QCoreApplication::translate( "ChatMessagePreview", "You are already in a session: the invitation to %1 was answered busy" ).arg( what )
                   : QCoreApplication::translate( "ChatMessagePreview", "You are already in a session: the invitation was answered busy" );
    return named ? QCoreApplication::translate( "ChatMessagePreview", "%1 is already in a session: the invitation to %2 was answered busy" ).arg( sender_name, what )
                 : QCoreApplication::translate( "ChatMessagePreview", "%1 is already in a session: the invitation was answered busy" ).arg( sender_name );
  case PluginInvitationAnswer::Answer::Unavailable:
    if( named && is_game )
      return QCoreApplication::translate( "ChatMessagePreview", "The invitation to %1 could not be accepted", "%1 is a game's name" ).arg( plugin_name );
    if( is_own )
      return named ? QCoreApplication::translate( "ChatMessagePreview", "You do not have %1: the invitation could not be accepted" ).arg( plugin_name )
                   : QCoreApplication::translate( "ChatMessagePreview", "You do not have that plugin: the invitation could not be accepted" );
    return named ? QCoreApplication::translate( "ChatMessagePreview", "%1 does not have %2: the invitation could not be accepted" ).arg( sender_name, plugin_name )
                 : QCoreApplication::translate( "ChatMessagePreview", "%1 does not have that plugin: the invitation could not be accepted" ).arg( sender_name );
  case PluginInvitationAnswer::Answer::NoMicrophone:
    if( is_own )
      return QCoreApplication::translate( "ChatMessagePreview", "No microphone found here: the call was answered by itself" );
    return QCoreApplication::translate( "ChatMessagePreview", "%1 has no microphone: the call was answered by itself" ).arg( sender_name );
  case PluginInvitationAnswer::Answer::NumAnswers:
    break;
  }
  return QString();
}

QString missedAttemptOutcomeText( std::optional<PluginMissedAttempt::Reason> reason, bool is_own )
{
  if( is_own )
    return QCoreApplication::translate( "ChatMessagePreview", "Not reachable", "a missed attempt this side made" );
  if( reason == PluginMissedAttempt::Reason::Busy )
    return QCoreApplication::translate( "ChatMessagePreview", "Missed: you were busy" );
  if( reason == PluginMissedAttempt::Reason::Unreachable )
    return QCoreApplication::translate( "ChatMessagePreview", "Missed: you were away" );
  if( reason == PluginMissedAttempt::Reason::NoMicrophone )
    return QCoreApplication::translate( "ChatMessagePreview", "Missed: no microphone found" );
  return QCoreApplication::translate( "ChatMessagePreview", "Missed", "a missed attempt" );
}

QString notAContactLineText( const std::optional<PluginManifest>& manifest, const PluginMissedAttempt& attempt, const QString& sender_name, const QString& mode_name )
{
  const PluginMode mode = manifest ? manifest->mode( attempt.modeId ) : PluginMode();
  if( mode.rings )
    //: The line a call from someone not a contact leaves in the chat (it never rang): %1 who.
    return QCoreApplication::translate( "ChatMessagePreview", "%1 tried to call you" ).arg( sender_name );
  if( mode.capturesScreen )
    //: The line a screen share from someone not a contact leaves in the chat: %1 who.
    return QCoreApplication::translate( "ChatMessagePreview", "%1 wanted to share their screen with you" ).arg( sender_name );
  //: The line a Mini App's invitation from someone not a contact leaves in the chat: %1 who, %2 the Mini App or its mode.
  return QCoreApplication::translate( "ChatMessagePreview", "%1 invited you to a session of %2" ).arg( sender_name, mode_name.isEmpty() ? attempt.pluginName : mode_name );
}

QString notAContactWhyText( const std::optional<PluginManifest>& manifest, const PluginMissedAttempt& attempt, const QString& sender_name, bool ask_again )
{
  //: Under the line a non-contact's call, screen share or game invitation leaves: why nothing rang.
  const QString why = QCoreApplication::translate( "ChatMessagePreview", "It didn't ring: only your contacts can call you, share their screen or invite you to a Mini App session." );
  const PluginMode mode = manifest ? manifest->mode( attempt.modeId ) : PluginMode();
  if( !ask_again || mode.rings )
    return why;
  if( mode.capturesScreen )
    //: Under a non-contact's screen share line: %1 who. Nothing is joined from the line: they share again once a contact.
    return why + u' ' + QCoreApplication::translate( "ChatMessagePreview", "Add %1 to your contacts, then ask them to share again." ).arg( sender_name );
  //: Under a non-contact's game invitation line: %1 who.
  return why + u' ' + QCoreApplication::translate( "ChatMessagePreview", "Add %1 to your contacts, then ask them to invite you again." ).arg( sender_name );
}

QString pluginMissedAttemptText( std::optional<PluginMissedAttempt::Reason> reason, bool is_own, const QString& plugin_name, const QString& mode_name )
{
  return QCoreApplication::translate( "ChatMessagePreview", "%1 · %2", "a call, then where it stands" )
    .arg( mode_name.isEmpty() ? plugin_name : mode_name, missedAttemptOutcomeText( reason, is_own ) );
}

QString senderName( const ChatPreviewSource& source, VNumber user_id )
{
  const User user = source.findUser( user_id );
  return user.isValid() ? user.profile().displayName() : QCoreApplication::translate( "ChatMessagePreview", "Unknown", "the sender of a message whose user is gone" );
}

QString senderName( const ChatPreviewSource& source, const ChatMessage& message )
{
  if( !message.hasPublicSender() )
    return senderName( source, message.senderId() );
  const ChatMessagePublicSender& sender = message.publicSender();
  return sender.name.isEmpty() ? sender.shortFingerprint() : sender.name;
}

QString deletedText( bool is_own )
{
  return is_own ? QCoreApplication::translate( "ChatMessagePreview", "You deleted this message" )
                : QCoreApplication::translate( "ChatMessagePreview", "This message was deleted" );
}

QString takenRingText( const PluginSession& session, std::optional<qint64> stored )
{
  if( !session.isValid() && stored )
  {
    if( *stored < 0 )
      return QCoreApplication::translate( "ChatMessagePreview", "Interrupted", "a call cut short when BeeBEEP stopped" );
    return QCoreApplication::translate( "ChatMessagePreview", "Ended %1" ).arg( DurationText::compact( *stored ) );
  }
  if( session.state == PluginSessionState::Active )
    return QCoreApplication::translate( "ChatMessagePreview", "In progress", "a call that runs now" );
  if( !session.isEnded() || session.startedAtMsecs <= 0 )
    return QString(); // never taken here: its other words say what became of it
  if( session.endedAtMsecs < session.startedAtMsecs )
    return QCoreApplication::translate( "ChatMessagePreview", "Ended", "a call that is over" );
  //: A call that is over; %1 its length ("4m,12s").
  return QCoreApplication::translate( "ChatMessagePreview", "Ended %1" ).arg( DurationText::compact( session.endedAtMsecs - session.startedAtMsecs ) );
}

QString pollText( const QString& question )
{
  return ChatPoll::sign() + QLatin1Char( ' ' ) + question;
}

QString codeText( const QString& code )
{
  for( const QStringView line : QStringView( code ).split( QLatin1Char( '\n' ) ) )
  {
    const QStringView trimmed = line.trimmed();
    if( !trimmed.isEmpty() )
      //: A code message in a preview, a notification or a quote; %1 its first line.
      return QCoreApplication::translate( "ChatMessagePreview", "Code: %1" ).arg( trimmed );
  }
  return QCoreApplication::translate( "ChatMessagePreview", "Code" );
}

QString defaultChatPreviewText( const ChatMessage& preview_row )
{
  const DefaultChatPreview& preview = preview_row.defaultChatPreview();
  ChatMessageAttachment attachment;
  switch( preview.kind )
  {
  case DefaultChatPreview::Kind::Code:
    return codeText( preview_row.text() );
  case DefaultChatPreview::Kind::File:
    attachment.fileName = preview.fileName;
    return attachmentText( attachment );
  case DefaultChatPreview::Kind::VoiceMessage:
    attachment.fileName = preview.fileName;
    attachment.isVoiceMessage = true;
    attachment.durationMs = preview.durationMs;
    return attachmentText( attachment );
  case DefaultChatPreview::Kind::Text:
  case DefaultChatPreview::Kind::NumKinds:
    break;
  }
  return preview_row.text();
}

QString standInText( const ChatMessage& message, const ChatPreviewSource& source )
{
  if( message.isDeleted() )
    return deletedText( message.senderId() == ID_LOCAL_USER );
  if( message.isPoll() )
    return pollText( message.text() );
  if( message.isCode() )
    return codeText( message.text() );
  if( message.isDefaultChatPreview() )
    return defaultChatPreviewText( message );
  if( message.isInvitation() )
    return invitationText( message.invitation().groupName );
  if( message.isPluginInvitation() )
  {
    // A ring reads as one, as its card does: "Voice call from Laura", "Voice call to Laura".
    const PluginInvitation& invitation = message.pluginInvitation();
    const std::optional<PluginManifest> manifest = source.findPluginManifest( invitation.pluginId );
    if( manifest && manifest->mode( invitation.modeId ).rings )
    {
      const bool is_own = message.senderId() == ID_LOCAL_USER;
      const QString other_name = source.findUser( is_own ? message.groupId() : message.senderId() ).profile().displayName();
      const QString mode_name = PluginShownName::mode( manifest, invitation.pluginId, invitation.modeId, invitation.modeName, invitation.pluginName );
      const QString ring = is_own ? QCoreApplication::translate( "ChatMessagePreview", "%1 to %2", "a ring this side sent: the mode, then whom" ).arg( mode_name, other_name )
                                  : QCoreApplication::translate( "ChatMessagePreview", "%1 from %2", "a ring this side received: the mode, then who" ).arg( mode_name, other_name );
      // Taken: where it stands, as the card says it.
      const QString taken = takenRingText( source.findPluginSession( invitation.sessionId ), message.callLengthMsecs() );
      return taken.isEmpty() ? ring : QCoreApplication::translate( "ChatMessagePreview", "%1 · %2", "a call, then where it stands" ).arg( ring, taken );
    }
    // The host's offer to continue a session this side lost asks its question, as its card does; the notification's title names the host.
    if( invitation.continuesSession && message.senderId() != ID_LOCAL_USER )
      return QCoreApplication::translate( "ChatMessagePreview", "Do you want to continue the session in progress?" );
    return pluginInvitationText( invitation.pluginName, PluginShownName::mode( manifest, invitation.pluginId, invitation.modeId, invitation.modeName, QString() ) );
  }
  if( message.isPluginInvitationAnswer() )
  {
    // The names are on the invitation row, not the answer: the plugin host's record names it when this side still holds one.
    const PluginSession session = source.findPluginSession( message.pluginInvitationAnswer().sessionId );
    if( !session.isValid() && message.senderId() == ID_LOCAL_USER && message.pluginInvitationAnswer().answer == PluginInvitationAnswer::Answer::Unavailable )
      return QString(); // BeeBEEP's own answer to an invitation it never showed (the rc policy): nothing to say here either
    QString plugin_name;
    QString mode_name;
    bool rings = false;
    bool is_game = false;
    if( const std::optional<PluginManifest> manifest = session.isValid() ? source.findPluginManifest( session.pluginId ) : std::nullopt )
    {
      plugin_name = manifest->name;
      mode_name = manifest->mode( session.modeId ).name;
      rings = manifest->mode( session.modeId ).rings;
      is_game = manifest->category == PluginManifest::Category::Game;
    }
    const QString sender_name = source.findUser( message.senderId() ).profile().displayName();
    const bool is_own = message.senderId() == ID_LOCAL_USER;
    // An answer to a ring, in a ring's words.
    if( rings && !mode_name.isEmpty() )
    {
      switch( message.pluginInvitationAnswer().answer )
      {
      case PluginInvitationAnswer::Answer::Accept:
      {
        // The call's one row is its card: the preview reads it, not the answer the chat hides.
        const QString taken = takenRingText( session );
        if( !taken.isEmpty() )
        {
          const QString other_name = source.findUser( is_own ? message.groupId() : message.senderId() ).profile().displayName();
          const QString ring = is_own ? QCoreApplication::translate( "ChatMessagePreview", "%1 from %2", "a ring this side received: the mode, then who" ).arg( mode_name, other_name )
                                      : QCoreApplication::translate( "ChatMessagePreview", "%1 to %2", "a ring this side sent: the mode, then whom" ).arg( mode_name, other_name );
          return QCoreApplication::translate( "ChatMessagePreview", "%1 · %2", "a call, then where it stands" ).arg( ring, taken );
        }
        return is_own ? QCoreApplication::translate( "ChatMessagePreview", "You answered: %1" ).arg( mode_name )
                      : QCoreApplication::translate( "ChatMessagePreview", "%1 answered: %2" ).arg( sender_name, mode_name );
      }
      case PluginInvitationAnswer::Answer::Decline:
        return is_own ? QCoreApplication::translate( "ChatMessagePreview", "You declined: %1" ).arg( mode_name )
                      : QCoreApplication::translate( "ChatMessagePreview", "%1 declined: %2" ).arg( sender_name, mode_name );
      case PluginInvitationAnswer::Answer::Busy:
        return is_own ? QCoreApplication::translate( "ChatMessagePreview", "You were busy: %1" ).arg( mode_name )
                      : QCoreApplication::translate( "ChatMessagePreview", "%1 is busy: %2" ).arg( sender_name, mode_name );
      case PluginInvitationAnswer::Answer::NoMicrophone:
        return is_own ? QCoreApplication::translate( "ChatMessagePreview", "No microphone found here: %1" ).arg( mode_name )
                      : QCoreApplication::translate( "ChatMessagePreview", "%1 has no microphone: %2" ).arg( sender_name, mode_name );
      case PluginInvitationAnswer::Answer::Unavailable:
      case PluginInvitationAnswer::Answer::NumAnswers:
        break;
      }
    }
    return pluginInvitationAnswerText( message.pluginInvitationAnswer().answer, message.senderId() == ID_LOCAL_USER, sender_name, plugin_name, mode_name, is_game );
  }
  if( message.isPluginMissedAttempt() )
  {
    const PluginMissedAttempt& attempt = message.pluginMissedAttempt();
    const std::optional<PluginManifest> manifest = source.findPluginManifest( attempt.pluginId );
    const QString mode_name = PluginShownName::mode( manifest, attempt.pluginId, attempt.modeId, attempt.modeName, QString() );
    if( attempt.reason() == PluginMissedAttempt::Reason::NotAContact )
      return notAContactLineText( manifest, attempt, senderName( source, message.senderId() ), mode_name );
    return pluginMissedAttemptText( attempt.reason(), message.senderId() == ID_LOCAL_USER, attempt.pluginName, mode_name );
  }
  if( message.isInvitationAnswer() )
  {
    const GroupInvitationAnswer& answer = message.invitationAnswer();
    const QString sender_name = source.findUser( message.senderId() ).profile().displayName();
    const QString inviter_name = source.findUser( message.groupId() ).profile().displayName(); // our own answer: the private chat is the inviter's
    return invitationAnswerText( answer.answer, message.senderId() == ID_LOCAL_USER, sender_name,
                                 source.findGroupByUuid( answer.groupUuid ).name(), message.isAutoResponse(), inviter_name );
  }
  if( message.hasAttachment() )
    return attachmentText( message.attachment() );
  return QString();
}

}
