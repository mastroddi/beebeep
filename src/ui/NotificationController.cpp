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

#include "NotificationController.h"
#include "ChatMessagePreview.h"
#include "CoreStatePreviewSource.h"

#include "BeepFileCheck.h"
#include "BeepSoundNames.h"
#include "ChatMessage.h"
#include "CoreClient.h"
#include "DesktopNotifier.h"
#include "ForegroundProbeInterface.h"
#include "Log.h"
#include "NotificationSound.h"
#include "PluginManifest.h"
#include "SystemQuietProbe.h"
#include "WindowAlertInterface.h"

#include <algorithm>
#include <utility>

NotificationController::NotificationController( CoreClient& client, QObject* parent )
 : QObject( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "NotificationController" ) );

  connect( &m_client, &CoreClient::chatMessageAdded, this, &NotificationController::onChatMessageAdded );
  // Deleted for everyone by its sender: what is still on screen for it goes, where the backend can.
  connect( &m_client, &CoreClient::chatMessageDeleted, this, [ this ]( VNumber, const QUuid& message_uuid, VNumber, const QDateTime&, const QDateTime& )
  {
    m_heldNotifications.removeIf( [ &message_uuid ]( const HeldNotification& held ) { return held.notice.messageUuid == message_uuid; } );
    if( mp_desktopNotifier )
      mp_desktopNotifier->withdraw( message_uuid );
  } );
  // Nothing unread in a chat any more, wherever it was read: its notifications go, where the backend can.
  // Above 0 the count is passed on, for a backend whose notifications carry it to the launcher's badge.
  connect( &m_client, &CoreClient::unreadCountChanged, this, &NotificationController::onUnreadCountChanged );
  // Another installation with this identity: the banner says it, the window's flash makes sure it is seen.
  // **Deliberately on the event alone**: one told before this client attached gets its banner from the state
  // (AppController), not a flash -- the window that is just opening is the one being looked at.
  connect( &m_client, &CoreClient::identityInUseElsewhere, this, [ this ]() { requestWindowAlert(); } );
  // After a hold the messages' and the counts' signals were dropped: what they meant is derived once.
  connect( &m_client, &CoreClient::pictureApplied, this, &NotificationController::catchUp );
  connect( &m_client, &CoreClient::chatMessageReactionChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber message_sender_id, VNumber reactor_id, const QString& emoji, bool is_removal, const QDateTime& )
  {
    onChatMessageReactionChanged( chat_id, message_uuid, message_sender_id, reactor_id, emoji, is_removal );
  } );
  connect( &m_client, &CoreClient::notificationsEnabledChanged, this, &NotificationController::notificationsEnabledChanged );
  connect( &m_client, &CoreClient::notificationSoundEnabledChanged, this, &NotificationController::notificationSoundEnabledChanged );
  connect( &m_client, &CoreClient::beepSoundChanged, this, &NotificationController::beepSoundChanged );
  connect( &m_client, &CoreClient::windowAlertEnabledChanged, this, &NotificationController::windowAlertEnabledChanged );

  // A plugin's notify(), and a move that waits for a session not
  // running here.
  connect( &m_client, &CoreClient::notificationRequested, this, [ this ]( const QUuid& session_id, const QString&, const QString& title, const QString& text )
  {
    notifyPlugin( session_id, title, text );
  } );
  connect( &m_client, &CoreClient::dataWaitingForSession, this, [ this ]( const QUuid& session_id, const QUuid& from, bool is_news )
  {
    const CoreState& state = m_client.state();
    if( !is_news )
      return; // a session about to start, a live or ringing one: it gets the data a moment later, nothing to resume
    const std::optional<PluginManifest> manifest = state.plugins().findManifest( state.plugins().session( session_id ).pluginId );
    if( !manifest )
      return; // a session this side cannot run any more: nothing to resume
    const QString sender_name = state.users().findUserByUuid( from ).profile().displayName();
    notifyPlugin( session_id, manifest->name, tr( "%1 made a move: resume the game to see it." ).arg( sender_name ) );
  } );
}

void NotificationController::notifyPlugin( const QUuid& session_id, const QString& title, const QString& text )
{
  if( !m_client.state().settings().notificationsEnabled() || text.isEmpty() )
    return;
  if( !session_id.isNull() && session_id == m_currentSessionId )
    return; // its screen is seen: the game says it itself
  if( !isWindowInFront() )
  {
    requestWindowAlert();
    if( mp_desktopNotifier )
    {
      showOnDesktop( ChatNotice{ .title = title, .text = text }, false );
      return;
    }
  }
  emit pluginNoticeRequested( title.isEmpty() ? text : QStringLiteral( "%1: %2" ).arg( title, text ),
                              session_id.isNull() ? QString() : session_id.toString( QUuid::WithoutBraces ) );
}

void NotificationController::notifyApp( const QString& key, const QString& title, const QString& text )
{
  if( key.isEmpty() || text.isEmpty() || m_appNotices.contains( key ) )
    return; // one per key until it is withdrawn
  if( !m_client.state().settings().notificationsEnabled() || mp_desktopNotifier == nullptr )
    return;
  if( isWindowInFront() )
    return; // the banner that asks it is the notice
  const QUuid notice_id = QUuid::createUuid();
  m_appNotices.insert( key, notice_id );
  if( m_appNotices.size() == 1 )
    emit appAttentionChanged();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "notifies" << key << "on the desktop";
  showOnDesktop( ChatNotice{ .title = title, .text = text, .messageUuid = notice_id }, false );
}

void NotificationController::withdrawApp( const QString& key )
{
  const QUuid notice_id = m_appNotices.take( key );
  if( notice_id.isNull() )
    return;
  if( m_appNotices.isEmpty() )
    emit appAttentionChanged();
  m_heldNotifications.removeIf( [ &notice_id ]( const HeldNotification& held ) { return held.notice.messageUuid == notice_id; } );
  if( mp_desktopNotifier )
    mp_desktopNotifier->withdraw( notice_id );
}

TrayHideNotice::Delivery NotificationController::notifyPutAway( const QString& title, const QString& text )
{
  if( !m_ringsShown.isEmpty() )
    return TrayHideNotice::Delivery::Later; // the ring is what the person sees now
  if( !m_client.state().settings().notificationsEnabled() || mp_desktopNotifier == nullptr
      || ( mp_quietProbe != nullptr && mp_quietProbe->isQuiet() ) || !mp_desktopNotifier->reachesThePerson() )
    return TrayHideNotice::Delivery::InWindow;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "notifies the window put away";
  showOnDesktopNow( ChatNotice{ .title = title, .text = text, .messageUuid = QUuid::createUuid() }, false, false );
  return TrayHideNotice::Delivery::Shown;
}

bool NotificationController::isWindowActive() const noexcept
{
  return m_windowActive;
}

void NotificationController::setWindowActive( bool active )
{
  if( m_windowActive == active )
    return;

  m_windowActive = active;
  emit windowActiveChanged();
}

bool NotificationController::isWindowInFront()
{
  return m_windowActive && isForegroundOurs();
}

bool NotificationController::isForegroundOurs()
{
  return mp_foregroundProbe == nullptr || mp_foregroundProbe->isForegroundOurs();
}

bool NotificationController::notificationsEnabled() const noexcept
{
  return m_client.state().settings().notificationsEnabled();
}

void NotificationController::setNotificationsEnabled( bool enabled )
{
  m_client.setNotificationsEnabled( enabled ); // notificationsEnabledChanged() follows Core's own signal, only on a real change
}

bool NotificationController::notificationSoundEnabled() const noexcept
{
  return m_client.state().settings().notificationSoundEnabled();
}

void NotificationController::setNotificationSoundEnabled( bool enabled )
{
  m_client.setNotificationSoundEnabled( enabled ); // as setNotificationsEnabled()
}

bool NotificationController::windowAlertEnabled() const noexcept
{
  return m_client.state().settings().windowAlertEnabled();
}

void NotificationController::setWindowAlertEnabled( bool enabled )
{
  m_client.setWindowAlertEnabled( enabled ); // as setNotificationsEnabled()
}

VNumber NotificationController::currentChatId() const noexcept
{
  return m_currentChatId;
}

void NotificationController::setCurrentChatId( VNumber chat_id )
{
  if( m_currentChatId == chat_id )
    return;

  m_currentChatId = chat_id;
  emit currentChatIdChanged();
}

void NotificationController::clearCurrentChatId( VNumber chat_id )
{
  if( m_currentChatId != chat_id || chat_id == ID_INVALID )
    return;

  m_currentChatId = ID_INVALID;
  emit currentChatIdChanged();
}

void NotificationController::setCurrentSessionId( const QString& session_id )
{
  const QUuid uuid = QUuid::fromString( session_id );
  if( uuid.isNull() )
    return;

  m_currentSessionId = uuid;
  emit pluginNoticeWithdrawn( uuid.toString( QUuid::WithoutBraces ) );
}

void NotificationController::clearCurrentSessionId( const QString& session_id )
{
  if( m_currentSessionId.isNull() || m_currentSessionId != QUuid::fromString( session_id ) )
    return;

  m_currentSessionId = QUuid();
}

void NotificationController::setDesktopNotifier( DesktopNotifier* notifier )
{
  mp_desktopNotifier = notifier;

  if( notifier )
  {
    connect( notifier, &DesktopNotifier::clicked, this, &NotificationController::chatOpenRequested );
    connect( notifier, &DesktopNotifier::systemSoundAvailabilityChanged, this, &NotificationController::systemSoundAvailableChanged );
  }
  emit systemSoundAvailableChanged();
}

QString NotificationController::beepSound() const
{
  return m_client.state().settings().beepSound();
}

void NotificationController::setBeepSound( const QString& value )
{
  m_client.setBeepSound( value );
}

bool NotificationController::isSystemSoundAvailable() const noexcept
{
  return mp_desktopNotifier && mp_desktopNotifier->canPlaySystemSound();
}

bool NotificationController::usesSystemSound()
{
  if( beepSound() != BeepSoundNames::c_system )
    return false;
  if( isSystemSoundAvailable() )
    return true;
  if( !m_systemSoundFallbackSaid )
  {
    m_systemSoundFallbackSaid = true;
    qCInfo( lcUi ) << qPrintable( objectName() ) << "the system cannot sound with a notification here now -- BeeBEEP's beep plays instead";
  }
  return false;
}

bool NotificationController::chooseOwnBeepFile( const QUrl& file )
{
  const QString file_path = file.isLocalFile() ? file.toLocalFile() : file.toString();
  QString reason;
  if( !BeepFileCheck::isPlayableWavFile( file_path, &reason ) )
  {
    qCInfo( lcUi ) << qPrintable( objectName() ) << "refuses a sound of a new message:" << reason;
    return false;
  }
  m_client.setOwnBeepFile( file_path, this, [ this ]( bool taken )
  {
    if( !taken )
      emit ownBeepFileRefused();
  } );
  return true;
}

void NotificationController::previewBeep()
{
  if( mp_notificationSound )
    mp_notificationSound->preview();
}

void NotificationController::setNotificationSound( NotificationSound* sound )
{
  mp_notificationSound = sound;
}

void NotificationController::setForegroundProbe( ForegroundProbeInterface* probe ) noexcept
{
  mp_foregroundProbe = probe;
}

void NotificationController::setQuietProbe( SystemQuietProbe* probe ) noexcept
{
  mp_quietProbe = probe;
}

void NotificationController::setWindowAlert( WindowAlertInterface* alert ) noexcept
{
  mp_windowAlert = alert;
}

void NotificationController::onUnreadCountChanged( VNumber chat_id, int unread_count )
{
  if( unread_count > 0 )
  {
    if( mp_desktopNotifier )
      mp_desktopNotifier->setChatUnreadCount( chat_id, unread_count );
    return;
  }
  m_heldNotifications.removeIf( [ chat_id ]( const HeldNotification& held ) { return held.isChatMessage && held.notice.chatId == chat_id; } );
  if( mp_desktopNotifier )
    mp_desktopNotifier->withdrawChat( chat_id );
}

void NotificationController::onChatMessageAdded( const ChatMessage& message )
{
  const std::optional<HeldNotification> notification = noticeFor( message, message.mentionsMe() );
  if( !notification )
    return;

  requestWindowAlert();

  // No in-app toast (see this class's own header comment) -- routes to the
  // real OS-level notification when one exists; otherwise this is simply
  // silent, same as the suppressed case above, leaving the chat list's own
  // unread badge/reordering as the only cue.
  if( mp_desktopNotifier )
    showOnDesktop( notification->notice, true, notification->withSound );
}

void NotificationController::catchUpWithTheStart()
{
  const CoreStateChats& chats = m_client.state().chats();
  catchUpFrom( chats.unreadCountsAtLoad(), chats.unreadMentionCountsAtLoad(), false );
}

void NotificationController::catchUp( const CoreState& previous )
{
  catchUpFrom( previous.chats().unreadCounts(), previous.chats().unreadMentionCounts(), true );
}

void NotificationController::catchUpFrom( const QHash<VNumber, int>& unread_before_by_chat, const QHash<VNumber, int>& mentions_before_by_chat, bool alerts_window )
{
  const CoreStateChats& chats = m_client.state().chats();
  QSet<VNumber> chat_ids;
  for( auto it = chats.unreadCounts().cbegin(); it != chats.unreadCounts().cend(); ++it )
    chat_ids.insert( it.key() );
  for( auto it = unread_before_by_chat.cbegin(); it != unread_before_by_chat.cend(); ++it )
    chat_ids.insert( it.key() );

  // One notice per chat that has more unread than before, from its newest
  // message, of the kind the person would have had: a mention calls them
  // through the chat's mute, a missed call keeps its silence.
  QList<HeldNotification> derived;
  for( const VNumber chat_id : std::as_const( chat_ids ) )
  {
    const int unread_count = chats.unreadCounts().value( chat_id, 0 );
    const int unread_before = unread_before_by_chat.value( chat_id, 0 );
    if( unread_count == unread_before )
      continue;
    onUnreadCountChanged( chat_id, unread_count );
    if( unread_count < unread_before )
      continue;
    const ChatMessage newest = chats.lastMessages().value( chat_id );
    if( newest.messageUuid().isNull() )
      continue;
    const bool called = chats.unreadMentionCounts().value( chat_id, 0 ) > mentions_before_by_chat.value( chat_id, 0 );
    std::optional<HeldNotification> notification = noticeFor( newest, called || newest.mentionsMe() );
    if( !notification )
      continue;
    if( called && !newest.mentionsMe() )
      notification->notice.title = tr( "You were mentioned in %1", "the chat's name" ).arg( chatTitleFor( chat_id ) );
    derived.append( *notification );
  }
  if( derived.isEmpty() )
    return;

  qCDebug( lcUi ) << qPrintable( objectName() ) << ( alerts_window ? "after a hold:" : "received before the window:" ) << derived.size() << "notification(s), one sound at most";
  if( alerts_window )
    requestWindowAlert();
  if( !mp_desktopNotifier )
    return;
  if( !m_ringsShown.isEmpty() )
  {
    m_heldNotifications.append( derived ); // shown with one sound once the ring ends
    return;
  }
  bool beep = false;
  for( const HeldNotification& notification : std::as_const( derived ) )
  {
    // One sound for all: the first that has one gives it to a backend that sounds by itself, BeeBEEP's beep follows.
    showOnDesktopNow( notification.notice, true, notification.withSound && !beep, false );
    beep = beep || notification.withSound;
  }
  if( beep && m_client.state().settings().notificationSoundEnabled() && mp_notificationSound && !mp_desktopNotifier->playsItsOwnSound()
      && !usesSystemSound() )
    mp_notificationSound->play();
}

std::optional<NotificationController::HeldNotification> NotificationController::noticeFor( const ChatMessage& message, bool calls_me )
{
  // Muted, globally or this chat, or archived: only the interruption is
  // held -- the unread count and the chat list's order are Core's and the
  // models'. A message that calls the local user passes a chat's own mute
  // and its archive (as WhatsApp), never the global switch.
  const bool chat_quiet = m_client.state().chats().isChatMuted( message.groupId() ) || m_client.state().chats().isChatArchived( message.groupId(), m_client.state().users() );
  if( !m_client.state().settings().notificationsEnabled() || ( chat_quiet && !calls_me ) )
    return std::nullopt;

  // Never notify about this installation's own outgoing message -- the
  // sender already knows it sent it -- nor about a placeholder: a message
  // deleted before it arrived here has nothing to read.
  if( message.senderId() == ID_LOCAL_USER || message.isDeleted() )
    return std::nullopt;

  // A message sent to BEEP that BEEP does not take: its preview there is
  // the one notified, under the room's own mute -- never the whole of it,
  // kept read in the private chat, a second time.
  if( message.isSentToEveryone() )
    return std::nullopt;

  // A venue's announcement in BEEP: never a notification, only the room's unread count -- a business does not
  // interrupt, whoever asked to see its offers.
  if( message.hasPublicSender() && message.publicSender().kind == ChatMessagePublicSender::Kind::Venue )
    return std::nullopt;

  // A BEEP the square's history served late: Core counted it unread, it interrupts nobody.
  if( message.arrivesQuietly() )
    return std::nullopt;

  // Suppressed: this exact chat is already the one on screen and the
  // window itself is in front -- the user has already, effectively, seen it.
  if( isWindowInFront() && message.groupId() == m_currentChatId )
    return std::nullopt;

  // A ring is its own notification, never a chat message's: the ringing
  // interface has it. What it leaves behind, when nobody answered, is the
  // missed attempt BeeBEEP writes -- shown without a second sound, the ring
  // was heard. One that never rang (busy here, or sent while we were away)
  // is notified as any message.
  if( message.isPluginInvitation() )
  {
    const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( message.pluginInvitation().pluginId );
    if( manifest && manifest->mode( message.pluginInvitation().modeId ).rings )
      return std::nullopt;
  }
  const std::optional<PluginMissedAttempt::Reason> missed_reason = message.isWrittenHere() ? message.pluginMissedAttempt().reason() : std::nullopt;
  const bool after_a_ring = missed_reason == PluginMissedAttempt::Reason::NotAnswered || missed_reason == PluginMissedAttempt::Reason::Cancelled;

  QString text = message.text();
  if( text.isEmpty() || message.isInvitation() || message.isInvitationAnswer() || message.isPoll() || message.isCode() || message.isDefaultChatPreview() )
    text = ChatMessagePreview::standInText( message, CoreStatePreviewSource( m_client.state() ) );
  if( text.isEmpty() )
    return std::nullopt; // nothing meaningful to show (e.g. a receipt-only synthesized row)

  return HeldNotification{ chatNoticeFor( message, text ), true, !after_a_ring };
}

void NotificationController::onChatMessageReactionChanged( VNumber chat_id, const QUuid& message_uuid, VNumber message_sender_id, VNumber reactor_id,
                                                           const QString& emoji, bool is_removal )
{
  if( !m_client.state().settings().notificationsEnabled() || m_client.state().chats().isChatMuted( chat_id ) || m_client.state().chats().isChatArchived( chat_id, m_client.state().users() ) )
    return;

  if( reactor_id == ID_LOCAL_USER || is_removal || emoji.isEmpty() || message_sender_id != ID_LOCAL_USER )
    return; // see this method's own doc comment -- only a peer reacting to something we sent

  if( isWindowInFront() && chat_id == m_currentChatId )
    return;

  requestWindowAlert();
  if( !mp_desktopNotifier )
    return;

  const QString reactor_name = m_client.state().users().findUser( reactor_id ).profile().displayName();
  const QString text = reactor_name.isEmpty()
    ? tr( "Reacted %1 to your message" ).arg( emoji )
    : tr( "%1 reacted %2 to your message", "reactor name, then their emoji" ).arg( reactor_name, emoji );
  showOnDesktop( ChatNotice{ .title = chatTitleFor( chat_id ), .text = text, .chatId = chat_id, .messageUuid = message_uuid }, false );
}

QString NotificationController::titleFor( const ChatMessage& message ) const
{
  const QString chat_title = chatTitleFor( message.groupId() );
  if( !message.mentionsMe() )
    return chat_title;

  const QString sender_name = m_client.state().users().findUser( message.senderId() ).profile().displayName();
  const QUuid local_uuid = m_client.state().users().localUser().privateUuid();
  const bool by_mention = std::ranges::any_of( message.mentions(), [ &local_uuid ]( const ChatMention& mention )
  {
    return mention.isEveryone() || mention.userUuid == local_uuid;
  } );
  return by_mention ? tr( "%1 mentioned you in %2", "sender name, then the group's name" ).arg( sender_name, chat_title )
                    : tr( "%1 replied to you in %2", "sender name, then the group's name" ).arg( sender_name, chat_title );
}

ChatNotice NotificationController::chatNoticeFor( const ChatMessage& message, const QString& text ) const
{
  const Group group = m_client.state().users().findGroup( message.groupId() );
  ChatNotice notice;
  notice.title = titleFor( message );
  // The host's offer to continue a session this side lost: titled as its card, the host's name first, then the app as the Apps tab
  // names it ("Giulia - Briscola"); "Session" when the app is not here. The text asks the question.
  if( message.isPluginInvitation() && message.pluginInvitation().continuesSession && message.senderId() != ID_LOCAL_USER )
  {
    const QString host_name = m_client.state().users().findUser( message.senderId() ).profile().displayName();
    const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( message.pluginInvitation().pluginId );
    notice.title = manifest && !manifest->name.isEmpty()
                   //: A notification's title for a host's offer to continue a session this side lost: %1 is the host, %2 the app ("Giulia - Briscola").
                   ? tr( "%1 - %2" ).arg( host_name, manifest->name )
                   //: A notification's title for a host's offer to continue a session this side lost, its app not here: %1 is the host.
                   : tr( "%1 - Session" ).arg( host_name );
  }
  notice.text = text;
  notice.chatId = message.groupId();
  notice.messageUuid = message.messageUuid();
  notice.conversationTitle = chatTitleFor( message.groupId() );
  notice.senderName = ChatMessagePreview::senderName( CoreStatePreviewSource( m_client.state() ), message ); // a stranger over Bluetooth has no user
  notice.isGroupChat = group.isValid() && group.groupType() != Group::PrivateGroup;
  notice.sentAt = message.timestamp();
  return notice;
}

QString NotificationController::chatTitleFor( VNumber chat_id ) const
{
  const Group group = m_client.state().users().findGroup( chat_id );
  if( group.isValid() && group.groupType() != Group::PrivateGroup )
    return group.name();

  return m_client.state().users().findUser( chat_id ).profile().displayName();
}

void NotificationController::requestWindowAlert()
{
  if( !m_client.state().settings().windowAlertEnabled() )
    return;
  if( !m_windowActive )
    emit windowAlertRequested();
  else if( mp_windowAlert && !isForegroundOurs() )
    mp_windowAlert->flashUntilForeground(); // Qt believes the window active: its alert() would not flash
}

void NotificationController::notifyRing( const QString& title, const QString& text, VNumber chat_id, const QUuid& notification_id, bool with_desktop_notification )
{
  m_ringsShown.insert( notification_id ); // the window active or not: our notifications wait while it rings
  if( isWindowInFront() )
    return; // on screen, the banner is the ring
  // The flash even with the notifications off: someone waits for an answer now; the tone is RingController's.
  requestWindowAlert();
  if( with_desktop_notification && m_client.state().settings().notificationsEnabled() && mp_desktopNotifier )
    mp_desktopNotifier->showRing( title, text, chat_id, notification_id );
}

void NotificationController::withdrawRing( const QUuid& notification_id )
{
  if( mp_desktopNotifier )
    mp_desktopNotifier->withdraw( notification_id );
  if( m_ringsShown.remove( notification_id ) && m_ringsShown.isEmpty() && !m_heldNotifications.isEmpty() )
    QMetaObject::invokeMethod( this, &NotificationController::releaseHeldNotifications, Qt::QueuedConnection );
}

void NotificationController::showOnDesktop( const ChatNotice& notice, bool is_chat_message, bool with_sound )
{
  if( !m_ringsShown.isEmpty() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "holds a notification while something rings";
    m_heldNotifications.append( HeldNotification{ notice, is_chat_message, with_sound } );
    return;
  }
  showOnDesktopNow( notice, is_chat_message, with_sound );
}

void NotificationController::showOnDesktopNow( ChatNotice notice, bool is_chat_message, bool with_sound, bool beeps )
{
  notice.silent = !with_sound || !m_client.state().settings().notificationSoundEnabled();
  // The system's own sound goes with the notification itself; one that is silent stays so.
  mp_desktopNotifier->setSystemSoundForNext( !notice.silent && usesSystemSound() );
  if( is_chat_message )
    mp_desktopNotifier->showChatMessage( notice );
  else
    mp_desktopNotifier->show( notice.title, notice.text, notice.chatId, notice.messageUuid );
  mp_desktopNotifier->setSystemSoundForNext( false );
  if( beeps && with_sound && mp_notificationSound && !mp_desktopNotifier->playsItsOwnSound() && !usesSystemSound() )
    mp_notificationSound->play();
}

void NotificationController::releaseHeldNotifications()
{
  if( !m_ringsShown.isEmpty() || m_heldNotifications.isEmpty() )
    return; // another ring began meanwhile: they wait for that one too
  const QList<HeldNotification> held = std::exchange( m_heldNotifications, {} );
  if( !m_client.state().settings().notificationsEnabled() || mp_desktopNotifier == nullptr )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "shows the" << held.size() << "notification(s) held while it rang";
  bool beep = false;
  for( const HeldNotification& notification : held )
  {
    if( isWindowInFront() && notification.notice.chatId == m_currentChatId )
      continue; // that chat is on screen now: seen
    // One sound for all: the first that has one gives it to a backend that sounds by itself, BeeBEEP's beep follows.
    showOnDesktopNow( notification.notice, notification.isChatMessage, notification.withSound && !beep, false );
    beep = beep || notification.withSound;
  }
  if( beep && mp_notificationSound && !mp_desktopNotifier->playsItsOwnSound() )
    mp_notificationSound->play();
}
