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


#ifndef MM_RINGCONTROLLER_H
#define MM_RINGCONTROLLER_H

#include "ChatMessage.h"
#include "CoreTypes.h"
#include "PermissionGate.h"
#include "PluginInviteOutcome.h"
#include "User.h"

#include <QList>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QTimer>
#include <QUuid>
#include <QVariantMap>

class AudioDeviceController;
class CoreClient;
class ForegroundProbeInterface;
class FormFactor;
class MicrophoneAccess;
class QWindow;
class RingTone;
class SystemQuietProbe;
struct PluginSession;

/**
 * @class RingController
 * @brief The ringing interface as QML sees it (context property `ringController`): who rings here, whom this side rings, and the way out of both.
 *
 * **Generic**: it reads a mode's `rings` and `needsMicrophone`, never what
 * the mode is -- a call, a live game that rings, the walkie-talkie. Every
 * state is decided here from PluginHost's facts, never in QML, so the
 * tests read what the banner shows:
 *
 * - **`ringing`** -- the first ringing invitation this side was asked to
 *   answer (an automatic answer never rings), until it is answered,
 *   declined, cancelled by its caller, over by its expiry, or its session
 *   starts. Another that rings meanwhile waits behind it; once one is
 *   answered, the ones behind it wait unseen until its session starts --
 *   PluginHost then answers them Busy, so none rings during the call -- or
 *   comes to nothing, and the next rings. While one rings, BeeBEEP's own
 *   ring sounds (RingTone) as BeeBEEP's beep would: never with the
 *   notifications or their sound off, nor when the system says quiet
 *   (SystemQuietProbe, asked again every c_quietRecheckMsecs since it has
 *   no change signal) or the caller's chat is muted -- the banner and the
 *   window's flash still show -- and ringStarted() asks
 *   for the desktop notification.
 * - **`calling`** -- this side's own ring: `calling` while it rings there,
 *   then for c_callingOutcomeMsecs what became of it -- `unreachable` (the
 *   pager's missed attempt went instead), `declined`, `busy`,
 *   `unavailable`, `noAnswer` -- and gone at once when it is answered (the
 *   session's screen opens) or cancelled. While it rings, call() refuses a
 *   second ring (callBlockedText()): one ring of ours out at a time.
 *
 * **Where the ring shows**, decided here as the rest:
 * on a phone a page over everything (ringFullScreen), elsewhere the strip
 * on top of the window (ringStripShown); and on a computer, while the main
 * window is not active -- another program in front, minimized, in the
 * tray -- also a small window of its own at the screen's bottom right
 * (on Windows above the system's notifications),
 * always on top and never taking the keyboard (ringWindowShown): it
 * replaces the desktop notification a ring had, so it follows that
 * notification's own rule -- none with the notifications off or while the
 * system says quiet, only the strip and the flash then --
 * and ringStarted() asks for the notification only where no
 * such window can show (Android, iOS, Wayland). **"Not active" is Qt's
 * answer or the system's** (setForegroundProbe(), Windows only): a window
 * Windows' foreground lock left active for Qt while another program is in
 * front shows the ring window too. The system is asked when the
 * presentation is decided -- a ring starting or ending, the window's
 * activation, the device -- never polled.
 *
 * **The microphone first** (`needsMicrophone`): call() and answer( true )
 * go through a PermissionGate for the microphone; refused, nothing goes out and
 * microphoneDenied() says, in one line, where the system allows it.
 */
class RingController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantMap ringing READ ringing NOTIFY ringingChanged )
  Q_PROPERTY( QVariantMap calling READ calling NOTIFY callingChanged )
  Q_PROPERTY( QString callBlockedText READ callBlockedText NOTIFY callingChanged )
  Q_PROPERTY( QString noMicrophoneText READ noMicrophoneText NOTIFY microphoneMissingChanged )
  Q_PROPERTY( bool ringStripShown READ ringStripShown NOTIFY presentationChanged )
  Q_PROPERTY( bool ringFullScreen READ ringFullScreen NOTIFY presentationChanged )
  Q_PROPERTY( bool ringWindowShown READ ringWindowShown NOTIFY presentationChanged )
public:
  /** @brief How long the caller's strip says what became of the ring before it goes. */
  static constexpr int c_callingOutcomeMsecs = 4000;
  /** @brief How often the system's quiet is asked again while something rings: SystemQuietProbe has no change signal. */
  static constexpr int c_quietRecheckMsecs = 3000;
  /** @brief The ring window's distance from the screen's edges (the available area: the taskbar and the panels stay clear). */
  static constexpr int c_ringWindowMarginPx = 16;
  /** @brief One Windows notification banner with its margins: 396 x 165 px at 100 %, measured on Windows 11 24H2. */
  static constexpr int c_windowsNotificationBannerPx = 165;
  /**
   * @brief What the system's own notifications take above the ring window's corner, kept free under it.
   *
   * **Deliberately Windows only**: Windows stacks its banners -- up to three at once -- at the
   * bottom right of the work area, above any topmost window of ours, and a click meant for Answer landed on one.
   * The ring window goes above that whole column, which is not ours to hold back. Elsewhere it stays in the corner.
   */
#if defined( Q_OS_WIN )
  static constexpr int c_systemNotificationColumnPx = 3 * c_windowsNotificationBannerPx;
#else
  static constexpr int c_systemNotificationColumnPx = 0;
#endif

  explicit RingController( CoreClient& client, QObject* parent = nullptr );
  ~RingController() override;

  /** @brief The ring's sound; null rings in silence (a test, a build without audio). Not owned. */
  void setRingTone( RingTone* p_ring_tone );
  /** @brief The system's quiet, asked before the ring sounds; null is never quiet. Not owned. */
  void setQuietProbe( SystemQuietProbe* p_quiet_probe );

  /**
   * @brief What rang before this controller: each invitation the state says rings here now (CoreStatePlugins::ringingInvitations()), taken as if just received -- called once the tone and the quiet probe are set.
   *
   * The network starts before the interface attaches, and their
   * inviteReceived() reached nobody. The state decides which still ring,
   * expiry included, by Core's own clock: nothing here reads one.
   */
  void catchUpWithTheStart();
  /** @brief The gate call() and answer() go through: a test sets its system. */
  [[nodiscard]] PermissionGate& microphoneGate() noexcept { return m_microphoneGate; }
  /**
   * @brief Asks access, not Qt alone, whether the microphone may be used, and says its line when it may not.
   *
   * On Windows a microphone turned off in Settings is refused here, before a ring goes out or is answered. Without
   * one, Qt's permission alone and the platform's line. Must outlive this object.
   */
  void setMicrophoneAccess( MicrophoneAccess* access );
  /**
   * @brief The devices this side lists: with none a call that needs the microphone is refused here, and Core is told,
   * so an invitation to one is answered by itself. Not owned; must outlive this object. Null never refuses.
   */
  void setAudioDevices( const AudioDeviceController* p_devices );
  /** @brief The device, read for ringFullScreen: a phone's ring is a page over everything. Not owned; null is a computer. */
  void setFormFactor( const FormFactor* p_form_factor );
  /** @brief Whether the main window is active (NotificationController's, from Main.qml): not active, a computer shows the ring window. */
  void setWindowActive( bool active );
  /** @brief The system's answer to "is the foreground ours?", asked as the presentation is decided; null is Qt's answer alone. Not owned. */
  void setForegroundProbe( ForegroundProbeInterface* p_foreground_probe ) noexcept;
  /**
   * @brief Whether this platform can show the ring window over another program. Test seam; the platform's by default.
   *
   * A computer yes; Android and iOS no; **Wayland no**: there the
   * compositor decides the place, whether it stays on top and whether it
   * takes the keyboard, so a ring could open behind or take the typing --
   * the desktop notification is the sure way there.
   */
  void setRingWindowSupported( bool supported );
  /** @brief The platform's answer: not on Android or iOS, nor on a Wayland session (platform_name). */
  [[nodiscard]] static bool ringWindowSupportedOn( const QString& platform_name ) noexcept;
  /** @brief Test seam: how long an outcome stays (c_callingOutcomeMsecs by default). */
  void setCallingOutcomeMsecs( int msecs );
  /** @brief Test seam: how often the system's quiet is asked again while something rings (c_quietRecheckMsecs by default). */
  void setQuietRecheckMsecs( int msecs );

  /** @brief {sessionId, pluginId, modeId, pluginName, modeName, iconName, callerId, callerName, colorHex, avatarVersion, needsMicrophone, stateText, text, title}; empty when nothing rings. */
  [[nodiscard]] QVariantMap ringing() const;
  /** @brief {sessionId, pluginId, modeId, pluginName, modeName, iconName, otherId, otherName, colorHex, avatarVersion, state, text, canCancel}; empty when this side rings nobody. */
  [[nodiscard]] QVariantMap calling() const noexcept { return m_calling; }
  /** @brief Why call() refuses now ("You are already calling Laura"), empty when it may ring: the header's button and Call back read it. */
  [[nodiscard]] QString callBlockedText() const;
  /** @brief Why a call that needs the microphone cannot be made ("No microphone found: connect one to call"), empty while one is listed. */
  [[nodiscard]] QString noMicrophoneText() const;
  /** @brief A ring shows on the strip on top of the window: something rings, and the device is not a phone. */
  [[nodiscard]] bool ringStripShown() const;
  /** @brief A ring shows as a page over everything: something rings, and the device is a phone. */
  [[nodiscard]] bool ringFullScreen() const;
  /** @brief The ring window shows: something rings, on a computer, while the main window is not active or another program is in front. */
  [[nodiscard]] bool ringWindowShown() const;

  /**
   * @brief Makes p_ring_window a ring window and puts it at the bottom right of the screen p_main_window is on (on Windows above the system's notifications, c_systemNotificationColumnPx).
   *
   * Shown without being activated (Windows) and kept visible while
   * BeeBEEP is not the active application (macOS hides a tool window
   * then); the flags themselves are the QML Window's. **Deliberately the
   * main window's screen**, the one the person last saw BeeBEEP on. Where
   * the system decides the place itself (Wayland), the window shows
   * where it puts it.
   */
  Q_INVOKABLE void placeRingWindow( QWindow* p_ring_window, QWindow* p_main_window ) const;
  /**
   * @brief Where a window of size goes: the right of available, c_ringWindowMarginPx inside it, its bottom that margin
   * above the bottom_reserve kept free at the bottom (c_systemNotificationColumnPx) -- pushed up to the top, never off
   * it, when the screen is too short for both.
   */
  [[nodiscard]] static QPoint ringWindowPosition( const QRect& available, const QSize& size, int bottom_reserve ) noexcept;

  /** @brief Rings user_id in mode_id of plugin_id (a header button, Call back), the microphone asked first when the mode needs it. */
  Q_INVOKABLE void call( const QString& plugin_id, const QString& mode_id, VNumber user_id );
  /** @brief Answers what rings now: accept (the microphone asked first when the mode needs it) or decline. */
  Q_INVOKABLE void answer( bool accept );
  /**
   * @brief Answers from the ring window: accept brings BeeBEEP's window forward first (mainWindowRequested()).
   *
   * The call runs in the main window -- its bar, Mute, Hang up -- and any
   * line about the answer (the microphone refused, too late) is said in its
   * snackbar: a person answering from the ring window must not be left in a
   * call with BeeBEEP minimized or in the tray. A decline brings it forward
   * only when it could not go and there is something to say. Never on a
   * ring itself.
   */
  Q_INVOKABLE void answerFromRingWindow( bool accept );
  /**
   * @brief Keeps the ring window while one of its buttons is pressed, whatever the main window's activity.
   *
   * A click on a tool window of an inactive application may make the
   * application active first (macOS): the main window active would take
   * the ring window away between the press and the release, and the answer
   * would never come. Held only while a ring shows.
   */
  Q_INVOKABLE void holdRingWindow( bool held );
  /** @brief Hangs up this side's own ring while it rings (the callee's ring stops at once). */
  Q_INVOKABLE void cancelCalling();
  /** @brief Takes the outcome off the strip before its time. */
  Q_INVOKABLE void dismissCalling();


signals:
  void ringingChanged();
  void callingChanged();
  /** @brief A microphone came or the last one went: noMicrophoneText() changed. */
  void microphoneMissingChanged();
  /** @brief ringStripShown, ringFullScreen or ringWindowShown may have changed. */
  void presentationChanged();
  /** @brief A ring began to show: the window's flash while the window is not active, and the desktop notification where no ring window can show (NotificationController::notifyRing()). */
  void ringStarted( const QString& title, const QString& text, VNumber chat_id, const QUuid& notification_id, bool with_desktop_notification );
  /** @brief That ring is over: its notification goes. */
  void ringEnded( const QUuid& notification_id );
  /** @brief An answer from the ring window: BeeBEEP's window to the front and active (Main.cpp's raiseMainWindow()). */
  void mainWindowRequested();
  /** @brief The microphone is refused: a ring was not sent, or not answered; text says where the system allows it. */
  void microphoneDenied( const QString& text );
  /** @brief A line for the Shell's snackbar (who could not be rung, and why). */
  void noticeRequested( const QString& text );

private:
  /** @brief A ringing invitation asked to the user: kept until it is answered or over. */
  void onInviteReceived( const ChatMessage& message, const QString& auto_answer );
  /** @brief A session is over (declined, cancelled, expired, ended) or started: what rang for it goes. */
  void forgetRing( const QUuid& session_id );
  /** @brief The ring shown now, or null: none rings, or one was answered and its Start is awaited. */
  [[nodiscard]] const ChatMessage* shownRing() const;
  /** @brief The answered ring's session started or came to nothing: whatever still waits behind it rings now. */
  void releaseAnswered( const QUuid& session_id );
  /** @brief The desktop notification and the window's flash for the ring shown now. */
  void announceShownRing();
  /** @brief Emits presentationChanged() when ringStripShown, ringFullScreen or ringWindowShown changed. */
  void updatePresentation();
  /** @brief The ring sounds while one is shown, as BeeBEEP's beep would: the notifications and their sound on, the system not quiet, the caller's chat not muted. */
  void updateTone();
  void startCall( const QString& plugin_id, const QString& mode_id, VNumber user_id );
  /** @brief What startCall()'s ring came to: the strip ringing other, or the line saying why it could not go. */
  void showCalling( const QString& plugin_id, const QString& mode_id, const User& other, const PluginInviteOutcome& outcome );
  /** @brief Answers what rings now; notice_brings_window brings BeeBEEP's window forward when a line about the answer is said. */
  void answerShown( bool accept, bool notice_brings_window );
  /** @brief Takes message off the ring at once and sends the answer; a line follows when it could not go. */
  void answerNow( const ChatMessage& message, bool accept, bool notice_brings_window );
  /** @brief What became of this side's own ring: shown for the outcome's time, then gone. */
  void setOutcome( const QString& state );
  void clearCalling();
  [[nodiscard]] QString callingText( const QString& state, const QString& other_name ) const;
  /** @brief A call ended by a microphone that could not start: whose, in words for this side. */
  [[nodiscard]] QString microphoneEndText( const QUuid& session_id ) const;

  CoreClient& m_client;
  PermissionGate m_microphoneGate;
  MicrophoneAccess* mp_microphoneAccess{ nullptr };
  QPointer<const AudioDeviceController> mp_audioDevices;
  bool m_microphoneMissing{ false };
  RingTone* mp_ringTone{ nullptr };
  SystemQuietProbe* mp_quietProbe{ nullptr };
  ForegroundProbeInterface* mp_foregroundProbe{ nullptr };
  QPointer<const FormFactor> mp_formFactor;
  bool m_windowActive{ true };
  bool m_foregroundOurs{ true }; /**< mp_foregroundProbe's answer when the presentation was last decided. */
  bool m_ringWindowSupported;
  bool m_ringWindowHeld{ false };
  bool m_shownStrip{ false }; ///< The presentation last told, so presentationChanged() says only a change
  bool m_shownFullScreen{ false };
  bool m_shownWindow{ false };
  QList<ChatMessage> m_rings; ///< The invitations ringing here, the first shown; bounded by the per-contact cap and the ring's expiry
  QUuid m_answeredSession; ///< The ring this side accepted, until its session starts or ends: what waits behind it is held
  QVariantMap m_calling;
  bool m_startingCall{ false }; ///< startCall()'s ring asked of Core, its answer not back yet: a second call() is refused meanwhile
  QString m_startingCallName;   ///< Whom it rings
  QTimer m_outcomeTimer;
  QTimer m_quietTimer;
};

#endif // MM_RINGCONTROLLER_H
