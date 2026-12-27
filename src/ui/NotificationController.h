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

#ifndef MM_NOTIFICATIONCONTROLLER_H
#define MM_NOTIFICATIONCONTROLLER_H

#include "ChatNotice.h"
#include "CoreTypes.h"
#include "InChatNotice.h"
#include "NoticedMessages.h"
#include "WindowAlerts.h"
#include "TrayHideNotice.h"

#include <QHash>
#include <QList>
#include <QObject>

#include <functional>
#include <optional>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QUuid>

class ChatMessage;
class CoreState;
class CoreClient;
class DesktopNotifier;
class ForegroundProbeInterface;
class NotificationSound;
class QWindow;
class SystemQuietProbe;
class WindowAlertInterface;

/**
 * @class NotificationController
 * @brief Decides whether a just-arrived chat message/file offer needs an OS-level notification.
 *
 * Core deliberately doesn't know about window focus or which chat is
 * currently on screen -- that's UI-layer state. This controller listens
 * to Core::chatMessageAdded() (the one signal every notifiable event
 * already funnels through -- chat text, file offers, and eventually
 * synthesized presence rows) and, for each genuinely new incoming
 * message, decides: suppress it, or route it to setDesktopNotifier()'s
 * own DesktopNotifier.
 *
 * **With the chat list in sight no message is said in the window**: its
 * badge and its order are the cue, as in WhatsApp and Telegram on a
 * computer. **With an open chat covering the list** (one column: a phone, a
 * narrow window), a message of another chat is one line on top of that chat
 * (inChatNotice()) **in place of the system's notification**, so it is said
 * once; its beep follows as ever. Suppressed whenever windowActive is
 * true *and* the message's own chat is the one currentChatId names -- the
 * user is looking straight at it. Every other case (windowActive but a
 * *different* chat open, or the window not active at all) routes to the
 * DesktopNotifier set via setDesktopNotifier(), when one exists (desktop
 * only for now -- mobile has no adapter yet). No DesktopNotifier set at
 * all (every non-desktop platform for now, and every unit test) means
 * that case is simply silent -- the chat list's own unread
 * badge/reordering is still the passive cue, same as it is for the
 * suppressed case.
 *
 * windowActive and currentChatId are pushed in from QML -- Main.qml's
 * top-level Window.active via a Binding, ConversationScreen.qml calling
 * setCurrentChatId()/clearCurrentChatId() as it becomes/stops being the
 * active StackView item.
 *
 * **The mute is Core's, not this controller's**: the global switch
 * (Core::notificationsEnabled(), `Notifications/Enabled`) and each chat's
 * own (Core::isChatMuted(), MutedChatStore) are persisted there, so the
 * console reads and sets them too. Either one holds only the OS
 * notification -- the unread badges and the chat list's order never
 * depend on them. **A message that calls the local user passes a chat's
 * own mute** (ChatMessage::mentionsMe(): a mention, an "@all", a reply to
 * one of their messages, in a group), as WhatsApp does; the global switch
 * still holds it, and its title says why it came. **An archived chat
 * (Core::isChatArchived()) is held the same way as a muted one**: it
 * stays archived when a message arrives, so the message must not call the
 * user to a chat they put away -- unless it mentions them.
 *
 * **The beep follows the notification**: right after one is routed to the
 * DesktopNotifier, setNotificationSound()'s NotificationSound plays -- only
 * when that notifier is silent (DesktopNotifier::playsItsOwnSound()), so a
 * notification never sounds twice. No notification, no beep: a suppressed
 * message and a plugin's in-app notice stay silent. Whether to beep at
 * all is Core's too (Core::notificationSoundEnabled(), `Notifications/Sound`).
 *
 * **The window flashes with every notification while it is not active**:
 * windowAlertRequested() asks Main.qml for QWindow::alert(), which keeps
 * the taskbar button flashing (the Dock icon bouncing, the urgency hint
 * set) until the window is activated -- so whoever was away from the desk
 * sees on coming back that something arrived, as the 5.x client did. Asked
 * even without a DesktopNotifier; held by the global switch like the rest,
 * and by its own (Core::windowAlertEnabled(), `Notifications/FlashWindow`).
 *
 * **A new message may also show the window** (windowShowRequested(), off
 * unless chosen: Core::windowShownOnMessage()), on the same decision as its
 * notification, and never while the system asks for quiet: a window over a
 * presentation is worse than a sound. It comes up on the message's chat, the
 * newest one's when several arrived together. A reaction, a ring, a plugin's notice
 * never do. **With nobody there to see** (the session locked) it waits for the
 * return, judged then, once: up only for what arrived meanwhile and still waits.
 *
 * **"The window is in front" is two facts** where the system can say the
 * second (setForegroundProbe(), Windows only): Qt's windowActive, and the
 * system's foreground window being one of ours. Windows' foreground lock
 * can leave a window started behind another program active for Qt while
 * the person looks at that other program; every decision here asks
 * isWindowInFront(), at the moment it decides. **The flash in that state
 * is the system's** (setWindowAlert()): QWindow::alert() does nothing for
 * a window Qt believes active, so requestWindowAlert() picks Qt's alert
 * (windowAlertRequested(), Main.qml) for an inactive window and
 * WindowAlertInterface's for an active one that is not in front. **A chat in
 * a window of its own flashes that one** (setChatWindowFinder()), also while
 * the main one is in front: it may be behind another program, or minimized.
 */
class NotificationController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool windowActive READ isWindowActive WRITE setWindowActive NOTIFY windowActiveChanged )
  /** Whether the system has BeeBEEP in front: always on a computer, where a window's own "active" says it (setApplicationState()). */
  Q_PROPERTY( bool applicationInFront READ isApplicationInFront NOTIFY applicationInFrontChanged )
  Q_PROPERTY( bool notificationsEnabled READ notificationsEnabled WRITE setNotificationsEnabled NOTIFY notificationsEnabledChanged )
  Q_PROPERTY( bool notificationSoundEnabled READ notificationSoundEnabled WRITE setNotificationSoundEnabled NOTIFY notificationSoundEnabledChanged )
  Q_PROPERTY( bool windowAlertEnabled READ windowAlertEnabled WRITE setWindowAlertEnabled NOTIFY windowAlertEnabledChanged )
  Q_PROPERTY( bool windowShownOnMessage READ windowShownOnMessage WRITE setWindowShownOnMessage NOTIFY windowShownOnMessageChanged )
  Q_PROPERTY( bool windowShowSupported READ isWindowShowSupported CONSTANT )
  Q_PROPERTY( QString beepSound READ beepSound WRITE setBeepSound NOTIFY beepSoundChanged )
  Q_PROPERTY( bool systemSoundAvailable READ isSystemSoundAvailable NOTIFY systemSoundAvailableChanged )
  Q_PROPERTY( VNumber currentChatId READ currentChatId NOTIFY currentChatIdChanged )
  Q_PROPERTY( bool chatListInSight READ isChatListInSight WRITE setChatListInSight NOTIFY chatListInSightChanged )
  Q_PROPERTY( InChatNotice* inChatNotice READ inChatNotice CONSTANT )

public:
  /**
   * @brief Constructs the controller and subscribes to CoreClient::chatMessageAdded().
   * @param client The door to Core: its relayed signals and its published state; must outlive this controller.
   * @param parent Optional QObject parent.
   */
  explicit NotificationController( CoreClient& client, QObject* parent = nullptr );

  /**
   * @brief Whether Qt says the main window has focus -- see Main.qml's own Binding to Window.active.
   *
   * **Deliberately Qt's answer alone**, the property QML writes: the
   * decisions ask isWindowInFront(), which adds the system's.
   */
  [[nodiscard]] bool isWindowActive() const noexcept;
  void setWindowActive( bool active );

  /**
   * @brief Whether what BeeBEEP shows can be looked at: on a phone, the application on the screen; everywhere, the session not locked nor away.
   *
   * **The session here, not left to the windows**: on Wayland a locked
   * session's windows stay where they are, and whether one still counts
   * as active meanwhile is the compositor's affair. What arrives then is
   * unread whatever it says.
   */
  [[nodiscard]] bool isApplicationInFront() const noexcept;
  /**
   * @brief Takes the state the system gives BeeBEEP: on a phone only "active" is in front; on a computer it changes nothing.
   *
   * **Needed beside the window's own "active"**: on Android a window still says "active" after the screen went off with it in
   * front (seen with Qt 6.12.1). Whoever asks whether a person is looking at a screen asks both: a message would count as seen,
   * and make no notification.
   */
  void setApplicationState( Qt::ApplicationState state, bool is_phone );

  /** @brief Whether a chat's own window has the focus (ChatWindows::activeChanged()): the chat in it is looked at with the main window behind. */
  void setChatWindowActive( bool active ) noexcept;

  /** @brief Whether chat_id is the chat being seen, in the main window or in its own, the foreground ours: nothing of it is notified. */
  [[nodiscard]] bool isLookedAt( VNumber chat_id );

  /** @brief Whether the person looks at BeeBEEP, in the main window or in a chat's own: nothing of ours comes over what they are doing. */
  [[nodiscard]] bool isAnyWindowInFront();

  /** @brief Whether the person looks at the window: Qt's active, and the foreground ours when a probe can say (setForegroundProbe()). */
  [[nodiscard]] bool isWindowInFront();

  /** @brief Whether OS notifications are shown at all -- Core::notificationsEnabled(), persisted there. */
  [[nodiscard]] bool notificationsEnabled() const noexcept;

  /**
   * @brief Turns OS notifications on or off -- posted to Core::setNotificationsEnabled(); the property changes when Core's change comes back.
   * @param enabled False to hold every notification.
   */
  void setNotificationsEnabled( bool enabled );

  /** @brief Whether a notification also beeps -- Core::notificationSoundEnabled(), persisted there. */
  [[nodiscard]] bool notificationSoundEnabled() const noexcept;

  /**
   * @brief Turns the beep on or off -- posted to Core::setNotificationSoundEnabled(), as setNotificationsEnabled().
   * @param enabled False to keep every notification silent.
   */
  void setNotificationSoundEnabled( bool enabled );

  /** @brief The sound of a new message -- Core::beepSound(): "beebeep", "beebeep5", "own" or "system". */
  [[nodiscard]] QString beepSound() const;

  /** @brief Chooses value -- posted to Core::setBeepSound(); any value but "own" deletes the own copy there. */
  void setBeepSound( const QString& value );

  /** @brief Whether "The system's sound" can be offered: the desktop notifier can carry it now. */
  [[nodiscard]] bool isSystemSoundAvailable() const noexcept;

  /**
   * @brief Takes the WAV at file as the own sound of a new message, if BeepFileCheck allows it: copied by Core, then chosen.
   * @param file The file the person picked.
   * @return False at once for a file that cannot be a beep; a copy that then fails emits ownBeepFileRefused().
   */
  Q_INVOKABLE bool chooseOwnBeepFile( const QUrl& file );

  /** @brief Plays the chosen sound once, whatever the switch, the system's quiet and the last beep say: the Play button. */
  Q_INVOKABLE void previewBeep();

  /** @brief Whether a notification also flashes the window -- Core::windowAlertEnabled(), persisted there. */
  [[nodiscard]] bool windowAlertEnabled() const noexcept;

  /**
   * @brief Turns the window's flash on or off -- posted to Core::setWindowAlertEnabled(), as setNotificationsEnabled().
   * @param enabled False to never flash the window.
   */
  void setWindowAlertEnabled( bool enabled );

  /** @brief Whether a new message also shows the window, without the focus -- Core::windowShownOnMessage(), persisted there. */
  [[nodiscard]] bool windowShownOnMessage() const noexcept;

  /**
   * @brief Turns it on or off -- posted to Core::setWindowShownOnMessage(), as setNotificationsEnabled().
   * @param shown True to have a new message show the window.
   */
  void setWindowShownOnMessage( bool shown );

  /** @brief Whether this system lets BeeBEEP show its window without the focus: the setting's row is absent otherwise. */
  [[nodiscard]] inline bool isWindowShowSupported() const noexcept { return m_windowShowSupported; }

  /** @brief Says so, before the interface is loaded; false until then (a phone, a desktop that does not let it). */
  inline void setWindowShowSupported( bool supported ) noexcept { m_windowShowSupported = supported; }

  /** @brief The chat being seen now (ConversationScreen.qml's "seen"); ID_INVALID when none -- the chat list shows no "Draft:" on that one row. */
  [[nodiscard]] VNumber currentChatId() const noexcept;

  /** @brief Records chat_id as the chat currently on screen -- call from ConversationScreen.qml the moment it becomes the active StackView item. */
  Q_INVOKABLE void setCurrentChatId( VNumber chat_id );

  /**
   * @brief Clears the current-chat marker, but only if it still names chat_id.
   *
   * Guards against a fast chat-to-chat navigation clearing the *new*
   * screen's own just-set value: the outgoing ConversationScreen.qml's
   * StackView deactivation can arrive after the incoming one's own
   * activation already called setCurrentChatId() with a different id.
   * @param chat_id The chat this screen itself was showing.
   */
  Q_INVOKABLE void clearCurrentChatId( VNumber chat_id );

  /** @brief Whether the chat list shows beside the chat being seen (two columns); true until ConversationScreen.qml says otherwise. */
  [[nodiscard]] bool isChatListInSight() const noexcept { return m_chatListInSight; }
  void setChatListInSight( bool in_sight );

  /**
   * @brief BeeBEEP is left for another program: the taskbar is asked for attention once more while a message notified is still unread.
   *
   * Bringing the window to the front ends the flash whether the message is read or not, and nothing said it waits any
   * more. **Once, at the leaving**: the system itself keeps the mark until the window is back. With the flash's own
   * switch; not while the system asks for quiet; never for what was kept quiet at its arrival (NoticedMessages).
   */
  void remindOfUnread();

  /** @brief How many messages a notice was given for are still unread. */
  [[nodiscard]] int noticedCount() const noexcept { return m_noticed.count(); }
  /** @brief Opens the chat of the newest of them in the window, brought forward; nothing when none waits any more. */
  void openNewestNoticed();

  /** @brief The line on top of the open chat about a message of another one: the one way the window itself says it. */
  [[nodiscard]] InChatNotice* inChatNotice() noexcept { return &m_inChatNotice; }

  /**
   * @brief Records the plugin session whose screen is seen now (PluginSessionScreen.qml's "seen"), and withdraws its notice.
   *
   * **The game says it itself**: a notice of that session already in the
   * snackbar goes (pluginNoticeWithdrawn()), and notifyPlugin() shows none
   * for it while it stays seen -- as a chat's banner goes once the chat is
   * open. Left in place, the snackbar covers the session's screen, and a
   * native web view hides under anything that covers it.
   * @param session_id The session's id, as PluginController gives it.
   */
  Q_INVOKABLE void setCurrentSessionId( const QString& session_id );

  /**
   * @brief Clears the seen-session marker, but only if it still names session_id -- the same guard as clearCurrentChatId().
   * @param session_id The session this screen itself was showing.
   */
  Q_INVOKABLE void clearCurrentSessionId( const QString& session_id );

  /**
   * @brief What a plugin asks through PluginHostInterface::notify(), and "your move" for a session not running here.
   *
   * Reaches the user as a chat message does, never as a window popping up: the desktop notifier while the window
   * is not active (a click brings the window back, no chat to open), else pluginNoticeRequested() for Shell.qml's
   * snackbar. Held with every other notification by notificationsEnabled(); not shown at all while session_id's
   * own screen is seen (setCurrentSessionId()).
   * @param session_id The session the notice is about; a null one is about none.
   * @param title The plugin's name, or empty.
   * @param text What to say.
   */
  void notifyPlugin( const QUuid& session_id, const QString& title, const QString& text );

  /**
   * @brief A notice about BeeBEEP itself, not a chat's: another installation using this profile, for one.
   *
   * A desktop notification while the window is not in front -- in front,
   * the in-app banner that asks it is the notice -- with no chat to open:
   * a click brings the window back, where the banner is. Held by the
   * global switch (whoever turned the notifications off chose quiet; the
   * banner still says it inside BeeBEEP) and while something rings, as
   * every notification; its beep as any other. **One per key**: a notice
   * of key already shown is not shown again until withdrawApp(), so a
   * banner shown, hidden and shown again does not pile notices up.
   * **Deliberately given its words by the caller**: they are the banner's
   * own, already translated where the banner is (Shell.qml), so the
   * notice adds no string to translate.
   * @param key What the notice is about, as withdrawApp() names it ("identityInUse").
   * @param title Its title.
   * @param text What to say.
   */
  Q_INVOKABLE void notifyApp( const QString& key, const QString& title, const QString& text );
  /** @brief The notice of key is over (its banner closed): taken back where the backend can, and shown again by the next notifyApp(). */
  Q_INVOKABLE void withdrawApp( const QString& key );
  /** @brief True while a notifyApp() notice is shown and not withdrawn: what the tray's "!" says (AppBadge). */
  [[nodiscard]] bool hasAppAttention() const noexcept { return !m_appNotices.isEmpty(); }
  /**
   * @brief A notice that the window is being put away while BeeBEEP keeps running: shown by the system at once, or said to be the window's to say.
   *
   * **Deliberately not notifyApp()**: the window was hidden a moment ago,
   * and whether it is still in front is the system's to say later; this
   * notice is never held while something rings either. Silent, no beep.
   * **The one decision of where it goes**: the desktop notifier only when
   * the system will show it -- BeeBEEP's notifications on, a notifier
   * there and reaching the person (DesktopNotifier::reachesThePerson()),
   * the system not asking for quiet; a ring on screen says nothing now;
   * anything else is the window's to say.
   * @param title Its title.
   * @param text What to say.
   * @return Where it went: Shown, InWindow or Later.
   */
  TrayHideNotice::Delivery notifyPutAway( const QString& title, const QString& text );

  /**
   * @brief A ring began to show (RingController::ringStarted()): while the window is not active, the window's flash -- and, where BeeBEEP has no ring window of its own, a desktop notification, silent: the ring sounds.
   *
   * **Never a raise of the window**: the person may be typing elsewhere.
   * **On a computer the ring window is the notice** (RingController's):
   * Answer and Decline in a small window of its own, so
   * with_desktop_notification is false and only the flash comes; on a
   * phone or a tablet, where no window of BeeBEEP's can show over another
   * program, the notification brings BeeBEEP back to the ring. That
   * notification is held by the global switch as every other; **the flash
   * is not**: someone waits for an answer now, and the
   * notifications off only silence the ring (RingController). A muted chat
   * still shows both.
   */
  void notifyRing( const QString& title, const QString& text, VNumber chat_id, const QUuid& notification_id, bool with_desktop_notification );
  /** @brief The ring is over: its notification goes, where the backend can. */
  void withdrawRing( const QUuid& notification_id );

  /**
   * @brief Sets (or clears, with nullptr) the OS-level notification backend to route to while the window isn't active -- see this class's own header comment.
   *
   * Not owned -- the caller (Main.cpp, the composition root) keeps
   * whatever DesktopNotifier it constructs alive for at least as long as
   * this controller.
   */
  void setDesktopNotifier( DesktopNotifier* notifier );

  /**
   * @brief Sets (or clears, with nullptr) the beep played after a notification the notifier shows silently.
   *
   * Not owned, like setDesktopNotifier()'s notifier. None (mobile, and
   * most unit tests) means no beep of BeeBEEP's own.
   */
  void setNotificationSound( NotificationSound* sound );

  /**
   * @brief Sets (or clears, with nullptr) the system's answer to "is the foreground ours?" -- see this class's own header comment.
   *
   * Not owned. None (every platform but Windows, and most unit tests)
   * means Qt's windowActive alone decides.
   */
  void setForegroundProbe( ForegroundProbeInterface* probe ) noexcept;

  /**
   * @brief Sets (or clears, with nullptr) the system's own flash, for a window active for Qt but not in front.
   *
   * Not owned. None means no flash in that state, as QWindow::alert() gives none.
   */
  void setWindowAlert( WindowAlertInterface* alert ) noexcept;

  /** @brief Sets who says which window a chat has of its own, null for a chat in the main one. Unset, every chat is the main one's. */
  void setChatWindowFinder( std::function<QWindow*( VNumber chat_id )> finder );

  /**
   * @brief What came before this controller: the messages Core received between the database's load and the window, notified once -- called when the notifier and the sound are set.
   *
   * The network starts before the interface attaches, and their
   * chatMessageAdded() reached nobody. As catchUp() after a hold, from the
   * unread counts the database gave at the load (CoreStateChats::unreadCountsAtLoad()):
   * what was unread before this run is never notified again. **No window
   * alert**: the window that is just opening is the one being looked at.
   */
  void catchUpWithTheStart();

  /**
   * @brief Sets (or clears, with nullptr) the system's do-not-disturb, asked by notifyPutAway().
   *
   * Not owned. None (macOS, and most unit tests) means never quiet.
   */
  void setQuietProbe( SystemQuietProbe* probe ) noexcept;

  /** @brief Whether the session is on the screen (SessionActivityWatcher's word, after the windows are given back); true until told, and where nothing tells. */
  void setSessionActive( bool active );

  /** @brief How often a window waiting for the return asks whether the person is back; tests shorten it. */
  void setReturnRecheckMsecs( int msecs );

signals:
  void windowActiveChanged();
  void applicationInFrontChanged();

  /** @brief notifyPlugin()'s in-app form while the window is active: the text for Shell.qml's snackbar, and the session it is about (empty for none). */
  void pluginNoticeRequested( const QString& text, const QString& session_id );

  /** @brief session_id's screen is seen: a notice of it still in the snackbar goes. */
  void pluginNoticeWithdrawn( const QString& session_id );
  void notificationsEnabledChanged();
  void notificationSoundEnabledChanged();
  void beepSoundChanged();
  void systemSoundAvailableChanged();
  /** @brief chooseOwnBeepFile()'s file passed the check but Core could not copy it. */
  void ownBeepFileRefused();
  void windowAlertEnabledChanged();
  void windowShownOnMessageChanged();
  /** @brief A new message of chat_id asks for the window in sight, never activated, on that chat (Shell.qml's showMessagedChat()). */
  void windowShowRequested( VNumber chat_id );

  /** @brief hasAppAttention() changed: the first notice about BeeBEEP itself shown, or the last one withdrawn. */
  void appAttentionChanged();

  /** @brief A notification arrived while Qt says the window is not active: Main.qml calls the window's alert() -- see this class's own header comment. */
  void windowAlertRequested();
  /** @brief The same for a chat in window, a window of its own: its alert() is to be called. */
  void chatWindowAlertRequested( QWindow* window );
  /** @brief What window (null: the main one) was asked to call for has been read elsewhere, and nothing else waits for it: WindowAlerts::end() is to be called. */
  void windowAlertEnded( QWindow* window );
  void currentChatIdChanged();
  void chatListInSightChanged();
  /** @brief A message was just notified, or said in the open chat. */
  void messageNoticed();
  /** @brief noticedCount() changed. After messageNoticed() when a new one is why. */
  void noticedCountChanged();
  /** @brief chat_id is being opened from outside the window (openNewestNoticed()): the main window comes forward, unless the chat has its own. */
  void mainWindowRequested( VNumber chat_id );

  /**
   * @brief The user clicked an OS-level notification raised through setDesktopNotifier() -- relays DesktopNotifier::clicked() verbatim.
   *
   * Shell.qml's own Connections target for actually navigating to
   * message_chat_id/message_uuid.
   */
  void chatOpenRequested( VNumber message_chat_id, const QUuid& message_uuid );

private:
  void onChatMessageAdded( const ChatMessage& message );

  /** @brief Core's count of a chat's unread: above 0 handed to a backend that shows it, at 0 the chat's notifications withdrawn. */
  void onUnreadCountChanged( VNumber chat_id, int unread_count );

  /**
   * @brief After a hold: what the dropped messages and counts meant for the person, derived once from previous to the state now.
   *
   * One notice per chat with more unread than before, from its newest
   * message and of the kind the person would have had -- a mention (the
   * chat's mention count grew) calls them through the chat's mute, a
   * missed call keeps its silence -- at most one sound for all, the window
   * alert once; a chat read meanwhile has its notifications withdrawn.
   */
  void catchUp( const CoreState& previous );
  /** @brief catchUp()'s body, from the unread counts before; alerts_window false for catchUpWithTheStart(). */
  void catchUpFrom( const QHash<VNumber, int>& unread_before_by_chat, const QHash<VNumber, int>& mentions_before_by_chat, bool alerts_window );

  /**
   * @brief The reaction twin of onChatMessageAdded().
   *
   * Notifies only for a peer's reaction (never the local user's own, never
   * a removal) **to a message the local user sent** -- WhatsApp's own rule;
   * a reaction in a group to someone else's message only ever updates the
   * chat list's preview line. Same window-active/current-chat suppression
   * as a message, same DesktopNotifier, the chat's own title, the text
   * "<Name> reacted <emoji> to your message".
   * @param chat_id The message's chat.
   * @param message_uuid The reacted-to message.
   * @param message_sender_id Who wrote it: only ID_LOCAL_USER notifies.
   * @param reactor_id Whose reaction changed.
   * @param emoji The reaction now in place, empty for a removal.
   * @param is_removal True for a removal.
   */
  void onChatMessageReactionChanged( VNumber chat_id, const QUuid& message_uuid, VNumber message_sender_id, VNumber reactor_id, const QString& emoji, bool is_removal );

  /**
   * @brief The notification's title for message: its chat's, or "<Name> mentioned you in <group>" / "<Name> replied to you in <group>" when it calls the local user.
   *
   * A mention (by name or "@all") wins over a reply to one of the local
   * user's messages when a message is both.
   */
  [[nodiscard]] QString titleFor( const ChatMessage& message ) const;

  /** @brief The notification of message: titleFor() and text as a desktop shows them, the chat, the sender and the time apart. */
  [[nodiscard]] ChatNotice chatNoticeFor( const ChatMessage& message, const QString& text ) const;

  /** @brief Best-effort display name for chat_id -- a CustomGroup/Default chat's own name if it resolves to one, otherwise the matching remote user's displayName(). Empty if chat_id resolves to neither (shouldn't happen for a real chatMessageAdded(), a defensive fallback only). */
  [[nodiscard]] QString chatTitleFor( VNumber chat_id ) const;

  /**
   * @brief The window's flash, when the flash's switch is on and the window is not in front.
   *
   * windowAlertRequested() (QWindow::alert()) while Qt says inactive; the
   * WindowAlertInterface's own while Qt says active but the foreground is
   * another program's; nothing while the window is in front.
   * @param chat_id The chat it is about: its own window flashes, if it has one. ID_INVALID for what is about none.
   */
  void requestWindowAlert( VNumber chat_id = ID_INVALID );

  /** @brief windowShowRequested(), when chosen and possible, the window not in front already and the system not asking for quiet; chat_id is the message's. With nobody there, note() keeps it for the return. */
  void requestWindowShow( VNumber chat_id );

  /** @brief Whether nobody can be looking: the session's word, or the system's when asked. */
  [[nodiscard]] bool isPersonAway();

  /**
   * @brief What m_noticedWhileAway waits for: judged, once, when the person is back; asked again later while they are not.
   *
   * **The order of the two words does not matter**: the session's return
   * comes here, and where only the system knows (Windows tells nobody, and
   * may still say "locked" for a moment after the unlock) the timer asks.
   */
  void judgeTheReturn();

  /** @brief Nothing waits for the return any more. */
  void forgetTheReturn();

  /** @brief The probe's answer, or true without a probe. */
  [[nodiscard]] bool isForegroundOurs();

  /**
   * @brief Shows it through mp_desktopNotifier (which must be set), then beeps -- unless with_sound is false (the ring that came before was heard) or that notifier sounds by itself.
   *
   * **Held while something rings**: BeeBEEP's own desktop notifications wait, in order, until the
   * last ring shown is over -- a notification popping up in the same corner would lie over the ring window, and a click
   * meant for Answer would land on it. Other programs' notifications are not ours to hold. The ring's own notification
   * (notifyRing()) is never held.
   */
  void showOnDesktop( const ChatNotice& notice, bool is_chat_message, bool with_sound = true );
  /**
   * @brief The show itself, and its beep: never held.
   *
   * A chat message goes to DesktopNotifier::showChatMessage(), anything else (a plugin's notice, a reaction) to show()
   * with the notice's title and text. Silent when with_sound is false or BeeBEEP's sound is off: a backend that
   * sounds by itself honours it. beeps false leaves BeeBEEP's own beep to the caller.
   */
  void showOnDesktopNow( ChatNotice notice, bool is_chat_message, bool with_sound, bool beeps = true );
  /**
   * @brief The last ring is over: what was held is shown now, in order, with one beep for all of them at most.
   *
   * **Deliberately queued after the ring's end, and checked again**: a ring that ends lets the one waiting behind it
   * ring in the same call, and what was held must not pop up over that one. Dropped instead, each as it would have been
   * at its arrival, when the notifications were switched off meanwhile or its chat is now the one on screen.
   */
  void releaseHeldNotifications();

  struct HeldNotification;
  /** @brief Several notices at once, each in its place, with one sound for all of them at most: after a hold, after a ring. */
  void showTogether( const QList<HeldNotification>& notifications );

  /** @brief A desktop notification held while something rings. A plain data holder. */
  struct HeldNotification
  {
    ChatNotice notice;
    bool isChatMessage{ false };
    bool withSound{ true };
  };

  /**
   * @brief Whether the notification shown next carries the system's own sound instead of BeeBEEP's beep: the person
   *        chose it and the notifier can; where it cannot, said once and BeeBEEP's beep plays.
   */
  [[nodiscard]] bool usesSystemSound();

  /**
   * @brief Says notice on the line of the open chat, when that is its place; false, the system's notification is.
   *
   * Its place while the window is in front on a chat that covers the list, the system not asking for quiet. A
   * notifier that keeps what is unread (a phone's) is given it too, silent: its shade and its launcher's count follow.
   */
  bool sayInTheOpenChat( const ChatNotice& notice );

  /** @brief BeeBEEP's beep for a notice the system raised nothing for, or raised silent: none when the person chose the system's own sound. */
  void beep();

  /** @brief A chat muted or archived, or the notifications turned off: what waited there calls the person no more. */
  void forgetQuietNoticed( VNumber chat_id );

  /** @brief A notice given: remembered until it is read, and told. */
  void note( VNumber chat_id, const QUuid& message_uuid, int how_many );

  /** @brief The notice message would give, by this class's rules -- none for a chat that is quiet unless calls_me, the one on screen, an own message -- with or without its sound. */
  [[nodiscard]] std::optional<HeldNotification> noticeFor( const ChatMessage& message, bool calls_me );

  CoreClient& m_client;
  DesktopNotifier* mp_desktopNotifier{ nullptr };
  NotificationSound* mp_notificationSound{ nullptr };
  ForegroundProbeInterface* mp_foregroundProbe{ nullptr };
  WindowAlertInterface* mp_windowAlert{ nullptr };
  WindowAlerts m_windowAlerts;                  /**< Which windows call the person now, and for which chats. */
  std::function<QWindow*( VNumber )> m_chatWindowFinder;
  bool m_windowShowSupported{ false };
  SystemQuietProbe* mp_quietProbe{ nullptr };
  bool m_windowActive{ true };
  bool m_chatWindowActive{ false };
  bool m_applicationInFront{ true };
  bool m_systemSoundFallbackSaid{ false };
  VNumber m_currentChatId{ ID_INVALID };
  bool m_chatListInSight{ true };
  InChatNotice m_inChatNotice;
  NoticedMessages m_noticed;
  bool m_sessionActive{ true };
  NoticedMessages m_noticedWhileAway;           /**< Of m_noticed, what arrived with nobody there and "Bring BeeBEEP to the front" on. */
  QTimer m_returnTimer;                         /**< Runs only while m_noticedWhileAway waits and the session's word is "active". */
  QUuid m_currentSessionId;                     /**< The plugin session whose screen is seen; null when none. */
  QHash<QString, QUuid> m_appNotices;            /**< notifyApp()'s notices shown (or held while it rings) and not withdrawn, by key. */
  QSet<QUuid> m_ringsShown;                      /**< The rings notifyRing() was told of and withdrawRing() not yet: one or two at a time. */
  QList<HeldNotification> m_heldNotifications;  /**< In arrival order, while m_ringsShown is not empty; bounded by what arrives during one ring. */

};

#endif // MM_NOTIFICATIONCONTROLLER_H
