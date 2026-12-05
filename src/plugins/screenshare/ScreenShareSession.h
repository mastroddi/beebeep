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


#ifndef MM_SCREENSHARESESSION_H
#define MM_SCREENSHARESESSION_H

#include "ScreenShareConfig.h"
#include "ScreenShareControlPayload.h"
#include "ScreenShareEncodedFrame.h"
#include "ScreenShareSourceInterface.h"
#include "ScreenShareFramePayload.h"
#include "ScreenShareViewController.h"
#include "ScreenShareViewer.h"
#include "PluginParticipant.h"
#include "PluginSessionInterface.h"
#include "SendPriority.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QThread>
#include <QTimer>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>

class PluginHostInterface;
class ScreenShareEncodeWorker;

/**
 * @class ScreenShareSession
 * @brief One screen share, as the host sees it and as its window and the console read it: the sharer's side or a viewer's.
 *
 * **The inviter shares** (PluginHostInterface::inviterId(), the mode's
 * capturesScreen): on that side the session is the sharer and keeps one
 * ScreenShareViewer per other participant; on every other side it is a
 * viewer. Everything runs on Core's thread, as the host's callbacks do.
 *
 * **The flow inside the session** (the invitation and its answer are the
 * host's): the sharer sends an Offer to each viewer; a viewer answers
 * Ready and the sharer sends it a keyframe, then frames paced by its acks;
 * either side's Stop says why before the session ends. **A frame and its
 * acks ride Fresh at SendPriority::Media**, behind the chat and ahead of
 * file chunks; the Ready and the Stop Fresh at Chat, so a Stop is never
 * overtaken by the host's own End. **The Offer rides Bounded** (its
 * deadline the offer timeout): the viewer's session may start a moment
 * after the sharer's, and the host holds a datum for a session that does
 * not run yet without delivering it -- the host's retry is what carries
 * the Offer across that moment.
 *
 * **Timers on the session's own clock**, a monotonic one replaced in the
 * tests (setClock()), all read by tick(), which a timer calls a few times a
 * second: the Offer unanswered (offerTimeoutSecs, both sides), the
 * viewer's silence (silenceTimeoutSecs: not even a keep-alive), the
 * sharer's keep-alive (keepAliveSecs with nothing sent), the ack timeout
 * (ackTimeoutSecs with frames waiting: a keyframe, then the viewer is let
 * go -- the 5.x had none, and a viewer that stopped acking stalled for
 * ever).
 *
 * **Pause** (the mode's second option, the sharer's switch on the bar): the
 * share stays open, the capture keeps running -- a new one would ask the
 * system's picker again on Wayland, and the recording sign of macOS would
 * blink --, but nothing is encoded or sent: no frame request reaches the
 * encoder, only the keep-alives go on, so no timer of the viewer's ever
 * fires however long the pause. A frame already being encoded when the
 * pause comes still goes (the encoder counts it as the viewer's). On
 * resume nothing special: the encoder keeps what each viewer holds, so
 * the next frame carries what changed since. The film detection starts
 * again from empty: a pause is no film. **The viewer is told** with a
 * Pause control on every change, and with its Ready while paused: its
 * paused property says the picture is held, not a still screen.
 *
 * **A viewer decodes on Core's side** (ScreenShareViewController, its
 * own thread): the ack goes when a frame is decoded, never waiting for the
 * interface. The picture goes to the GUI part one at a time
 * (ScreenShareGuiMessage), the newest only: an interface that stalls holds
 * one picture, and the sharer never lets the viewer go for it.
 *
 * **The real screen is captured on the GUI side** (ScreenShareGuiPart,
 * the GUI thread's): the sharer asks its GUI part for the capture once the
 * part says ready, and sends the Offers when the part's frames come. A part
 * that never comes ends the share after offerTimeoutSecs -- the viewers
 * give up as long after their start -- with captureFailed; the person
 * choosing a screen in the portal's picker is not bounded by it (that comes
 * after the frames are handed over, the share open on keep-alives). With no
 * interface beside Core (a headless instance) it fails at once.
 *
 * **The session is its own state object**: its properties are what the
 * viewer's window binds to and what the console's get_plugin_session_state
 * reads -- the role, the state, the stream's size and title, the counters.
 */
class ScreenShareSession : public QObject, public PluginSessionInterface
{
  Q_OBJECT
  // The console's alone, read here: they move with every frame.
  Q_CLASSINFO( "BeeBEEP-NotMirrored", "viewers stats pictureHash screenHash" )
  Q_PROPERTY( QString role READ role CONSTANT )
  Q_PROPERTY( QString state READ state NOTIFY changed )
  Q_PROPERTY( QString title READ title NOTIFY changed )
  Q_PROPERTY( int width READ width NOTIFY changed )
  Q_PROPERTY( int height READ height NOTIFY changed )
  Q_PROPERTY( QString sharerName READ sharerName CONSTANT )
  Q_PROPERTY( QString stopReason READ stopReason NOTIFY changed )
  Q_PROPERTY( QVariantList viewers READ viewers NOTIFY changed )
  Q_PROPERTY( QVariantMap stats READ stats NOTIFY changed )
  Q_PROPERTY( QString pictureHash READ pictureHash NOTIFY changed )
  Q_PROPERTY( QString screenHash READ screenHash NOTIFY changed )
  Q_PROPERTY( bool paused READ isPaused NOTIFY changed )
public:
  /** @brief Where the session is. Local, never on the wire. */
  enum class State
  {
    Starting, /**< The sharer waits for its capture, or offered and waits for a Ready; the viewer waits for the Offer. */
    Running,  /**< Frames flow (to at least one viewer, on the sharer). */
    Ended     /**< Stopped on this side; the host's End follows or came. */
  };

  /** @brief The mode's first session option (PluginMode::sessionOptions): more frames a second, for a film. */
  static const QString c_optimizeForVideoOption;
  /** @brief Its second: the picture stops, the share stays open. */
  static const QString c_pauseOption;

  /** @brief How often tick() runs: a fraction of the shortest timer, the keep-alive's second. */
  static constexpr int c_tickMsecs = 250;
  /**
   * @brief The longest the end of a share waits for its encoding thread, on Core's thread: past it the thread is left running
   * (BoundedThreadStop) -- a capture stuck in the system must not stop Core, its network and its deliveries, for good.
   */
  static constexpr int c_encodeStopMsecs = 3000;

  /** @brief The session's clock in milliseconds: monotonic, only differences count. */
  using Clock = std::function<qint64()>;
  /** @brief Makes the sharer's frame source from the session's numbers and a clock; nullptr when this build cannot capture. */
  using SourceFactory = std::function<std::unique_ptr<ScreenShareSourceInterface>( const ScreenShareConfig& config, const Clock& clock )>;

  ScreenShareSession( PluginHostInterface* host, const ScreenShareConfig& config, QObject* parent = nullptr );
  ~ScreenShareSession() override;

  // PluginSessionInterface
  void onStarted( const QList<PluginParticipant>& participants ) override;
  void onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes ) override;
  void onParticipantPresenceChanged( const QUuid& participant, bool online ) override;
  void onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path ) override;
  void onDeliveryFailed( quint32 sequence ) override;
  void onLiveChannelReady() override {}
  void onLiveChannelClosed() override {}
  void onSuspended() override;
  void onEnded( PluginSessionControlPayload::Reason reason ) override;
  [[nodiscard]] QObject* stateObject() override { return this; }
  /** @brief The GUI part's ready (the sharer's capture asked for then; the viewer's newest picture sent), its ScreenShareCaptureHandle (the sharer's Offer then, or its failure) and its shown (the viewer's next picture may go). */
  void onGuiPartMessage( const QVariant& value ) override;
  [[nodiscard]] bool isSessionOptionOn( const QString& option_id ) const override;
  /** @brief The sharer's switches: "Optimize for video" (videoFramesPerSecond instead of maxFramesPerSecond, for the capture and the timer, and every moving tile lossy) and Pause (nothing encoded or sent but keep-alives); a viewer has neither. */
  void setSessionOption( const QString& option_id, bool on ) override;

  [[nodiscard]] bool isSharer() const noexcept { return m_isSharer; }
  /** @brief "sharer" or "viewer". */
  [[nodiscard]] QString role() const;
  /** @brief "starting", "running", "ended". */
  [[nodiscard]] QString state() const;
  [[nodiscard]] State stateValue() const noexcept { return m_state; }
  [[nodiscard]] const QString& title() const noexcept { return m_title; }
  [[nodiscard]] int width() const noexcept { return m_width; }
  [[nodiscard]] int height() const noexcept { return m_height; }
  [[nodiscard]] const QString& sharerName() const noexcept { return m_sharerName; }
  /** @brief Why it stopped, the far end's Stop or this side's: "user", "timeout", "captureFailed", "ackTimeout", "captureRefused"; empty while it runs. */
  [[nodiscard]] QString stopReason() const;
  /** @brief The sharer's viewers: {userId, state, framesInFlight, bytesInFlight, lastFrameSeq, lastAckedFrameSeq}; empty on a viewer. */
  [[nodiscard]] QVariantList viewers() const;
  [[nodiscard]] QVariantMap stats() const;
  /** @brief The sharer's captures a second now: maxFramesPerSecond, or videoFramesPerSecond while it optimizes for video or its encoder finds a film. */
  [[nodiscard]] int framesPerSecond() const noexcept;
  /** @brief The encoder says the share shows a film, by itself. */
  [[nodiscard]] bool isVideoFound() const noexcept { return m_videoFound; }
  /** @brief The sharer: its Pause is on -- nothing of the screen leaves; a viewer: the sharer said so. */
  [[nodiscard]] bool isPaused() const noexcept { return m_paused; }

  /** @brief The test seam: the session's clock (before onStarted()); the timer still calls tick(), a test may call it itself. */
  void setClock( Clock clock );
  /** @brief The test seam: a viewer decodes on this thread, every part inside its arrival (before onStarted()); a thread of its own otherwise. */
  void setDecodingThreaded( bool threaded );
  /** @brief The test seam: the sharer encodes on this thread, every frame inside its request, on the session's clock (before onStarted()). */
  void setEncodingThreaded( bool threaded );
  /** @brief The sharer's frame source (before onStarted()); by default defaultSource(). A factory's nullptr: the GUI part's capture, when an interface makes one (capturesThroughGuiPart()), else a failure. */
  void setSourceFactory( SourceFactory factory );
  /** @brief The synthetic screen when config.captureBackend names it (a Debug build's only); else nullptr: the real screen is the GUI part's to capture. */
  [[nodiscard]] static std::unique_ptr<ScreenShareSourceInterface> defaultSource( const ScreenShareConfig& config, const Clock& clock );
  /** @brief The sharer waits for its GUI part's capture (ScreenShareGuiPart): ready, then the frames, before any Offer. */
  [[nodiscard]] bool isAwaitingCapture() const noexcept { return m_awaitingCapture; }
  /** @brief The sharer: the MD5 of the newest capture's pixels as encoded, hex; empty before one. */
  [[nodiscard]] const QString& screenHash() const noexcept { return m_screenHash; }
  /** @brief A viewer's decoding half, on Core's side (its pictures go to the GUI part one at a time); nullptr on the sharer and before the start. */
  [[nodiscard]] ScreenShareViewController* viewController() const noexcept { return mp_view.get(); }
  /** @brief A viewer: the MD5 of the newest decoded picture's pixels, hex; empty before one -- what a scenario compares with the sharer's screen. */
  [[nodiscard]] QString pictureHash() const;
  /** @brief Every timer's check, on the clock's now: what the timer calls. */
  void tick();
  /** @brief The sharer: asks the encoder for a frame for every watching viewer whose window has room and has none being encoded, from the newest capture -- what every ack calls; a test may call it itself. */
  void pumpFrames();
  /** @brief The sharer: a new capture is due, then pumpFrames() -- what the capture timer calls, framesPerSecond() times a second; a test may call it itself. */
  void captureTick();

  // The sharer's side, for the encoder
  /** @brief The stream's size and title, sent in the Offer (before onStarted()) and in every frame's header. */
  void setStream( int width, int height, const QString& title );
  /** @brief The viewers watching now. */
  [[nodiscard]] QList<QUuid> watchingViewers() const;
  /** @brief True when viewer's window has room for one more frame: under framesInFlight and maxBytesInFlight, or nothing in flight at all. */
  [[nodiscard]] bool canSendTo( const QUuid& viewer ) const;
  /** @brief True when the next frame to viewer must be a keyframe. */
  [[nodiscard]] bool isKeyframeDue( const QUuid& viewer ) const;
  /**
   * @brief Sends one frame to viewer, cut into parts: its sequence is the viewer's next, a keyframe clears isKeyframeDue().
   * @return The frame's sequence; 0 when viewer is not watching.
   */
  quint32 sendFrame( const QUuid& viewer, const QList<ScreenShareOperation>& operations, bool keyframe, const QPoint& cursor = QPoint( -1, -1 ) );

  /** @brief Stops the share from this side -- the sharer for everybody, a viewer for itself: a Stop, then the session ends. */
  Q_INVOKABLE void stop();

signals:
  void changed();
  /** @brief A viewer: one part of a frame arrived from the sharer, in order (what the view controller draws). */
  void framePartReceived( const ScreenShareFramePayload& part );
  /** @brief A viewer: a keyframe is coming -- its cache and its picture start again. */
  void keyframeStarting();

private:
  /** @brief sequence is the host's: a viewer keeps only the newest Pause. */
  void onControlReceived( const QUuid& from, quint32 sequence, const ScreenShareControlPayload& control );
  void onFrameReceived( const QUuid& from, const QByteArray& payload_bytes );
  /** @brief A viewer: frame_seq fully decoded (or not drawn at all) -- the ack goes with the stream's byte offset when its last part came. */
  void acknowledge( quint32 frame_seq, quint64 byte_offset );
  /** @brief A viewer: the view controller applied frame_seq's last part, or skipped it after a failure. */
  void onFrameDecoded( quint32 frame_seq, bool ok );
  /** @brief A viewer: the newest picture to the GUI part, when it said ready and holds none unanswered; else kept for then. */
  void offerPicture();
  /** @brief A viewer given a picture past ScreenShareFramePayload::isPlausibleSize(): says why to the sharer and ends. */
  void stopAsTooLarge( int width, int height );
  void requestKeyframe();
  /** @brief The sharer: Pause on or off. */
  void setPaused( bool paused );
  /** @brief The sharer's real screen comes from its GUI part: a desktop build, and an interface beside Core making GUI parts (PluginHostInterface::makesGuiParts()). */
  [[nodiscard]] bool capturesThroughGuiPart() const;
  /** @brief Why a sharer with no source cannot share: no interface to capture with, or a build with no capture. */
  [[nodiscard]] static QString noCaptureReason();
  /** @brief Asks the GUI part to start the capture. */
  void requestCapture();
  /** @brief The sharer with its source, or without one and error: the capture started and the Offers sent, or the failure told and the end. */
  void beginSharing( std::unique_ptr<ScreenShareSourceInterface> source, const QString& error );
  [[nodiscard]] Clock encoderClock() const;
  /** @brief The sharer: source started, the encoder made; false (error kept) when there is none or it does not start. */
  bool startCapture( std::unique_ptr<ScreenShareSourceInterface> source, QString error );
  void onFrameEncoded( const ScreenShareEncodedFrame& frame, const QVariantMap& stats, const QString& screen_hash, int encode_msecs );
  void onCaptureFailed( const QString& reason, bool refused );
  void stopEncoder();
  void sendControl( const QUuid& to, const ScreenShareControlPayload& control, SendPriority priority );
  /** @brief The sharer: whether it is paused now, to to (Bounded). */
  void sendPause( const QUuid& to );
  void letViewerGo( ScreenShareViewer& viewer, ScreenShareControlPayload::StopReason reason, bool tell_it );
  /** @brief A Stop to to: Bounded while to may not run the session yet (no Ready from it), as the Offer goes; Fresh after. */
  void sendStop( const QUuid& to, ScreenShareControlPayload::StopReason reason, bool bounded );
  /** @brief The sharer: ends the session once no viewer is invited or watching. */
  void endIfNobodyLeft();
  void setState( State state );
  /** @brief Ends the session on the next turn of the event loop: never inside a call into this object, which the host deletes at the end. */
  void endLater( PluginSessionControlPayload::Reason reason );
  [[nodiscard]] qint64 now() const;
  [[nodiscard]] static QString stopReasonWord( ScreenShareControlPayload::StopReason reason );
  /** @brief A viewer's operations drawn, by kind's name. */
  [[nodiscard]] QVariantMap operationCounts() const;

  PluginHostInterface* mp_host;
  ScreenShareConfig m_config;
  Clock m_clock;
  QElapsedTimer m_monotonic;
  QTimer m_tickTimer;
  bool m_isSharer = false;
  bool m_started = false;          ///< onStarted() came: before it no timer counts.
  State m_state = State::Starting;
  bool m_ending = false;
  QString m_title;
  int m_width = 0;
  int m_height = 0;
  QString m_sharerName;
  QUuid m_sharerId;
  bool m_hasStopReason = false;
  ScreenShareControlPayload::StopReason m_stopReason = ScreenShareControlPayload::StopReason::User;
  qint64 m_startedAtMsecs = 0;
  QList<PluginParticipant> m_participants; ///< onStarted()'s: whom the Offers go to once the capture runs.

  // The sharer
  QHash<QUuid, ScreenShareViewer> m_viewers;
  bool m_encodingThreaded = true;
  SourceFactory m_sourceFactory;
  Clock m_encoderClock;            ///< The source's and the encoder's: one clock for both.
  bool m_guiPartReady = false;     ///< The GUI part said ready: it may be asked for the capture.
  bool m_awaitingCapture = false;  ///< Started, waiting for the GUI part's capture: no Offer yet.
  bool m_captureRequested = false; ///< The GUI part was asked: it is told to stop at the end.
  std::unique_ptr<QThread> mp_encodeThread; ///< made at the capture's start when threaded; released, never destroyed, if it outlives c_encodeStopMsecs
  ScreenShareEncodeWorker* mp_encoder = nullptr;
  QTimer m_captureTimer;
  quint64 m_captureTick = 0;       ///< Counted by captureTick(): the worker takes a new capture when it changes.
  QSet<QUuid> m_encoding;          ///< Viewers with a frame being encoded: never two at once for one.
  QVariantMap m_encoderStats;
  QString m_screenHash;
  quint64 m_encodes = 0;
  quint64 m_encodeMsecsTotal = 0;
  QString m_captureFailure;
  bool m_optimizeForVideo = false; ///< The bar's "Optimize for video": the sharer's frame rate raised.
  bool m_videoFound = false;       ///< The encoder found a film by itself (its stats' videoFound): the frame rate raised too.
  bool m_paused = false;           ///< The sharer: the bar's Pause, no frame is asked of the encoder, keep-alives only; a viewer: the sharer's last Pause said so.
  bool m_captureRefused = false; ///< m_captureFailure is the system refusing BeeBEEP the screen (ScreenShareSourceInterface::refused()).

  // A viewer
  qint64 m_lastHeardAtMsecs = 0;   ///< Anything from the sharer: what the silence timeout counts from.
  quint32 m_expectedFrameSeq = 1;  ///< The frame the next part must belong to, or the one after it.
  quint16 m_expectedPartIndex = 0;
  bool m_awaitingKeyframe = true;  ///< Nothing is drawn before a keyframe: the first, and after a request.
  bool m_decodingThreaded = true;
  std::unique_ptr<ScreenShareViewController> mp_view;
  bool m_picturePending = false;   ///< A picture decoded and not sent to the GUI part yet: only the newest goes.
  bool m_pictureInFlight = false;  ///< One sent to the GUI part and not answered shown yet: nothing more goes.
  QHash<quint32, quint64> m_pendingAcks; ///< Frames submitted to the view and not decoded yet: the byte offset when their last part came.
  quint64 m_bytesReceived = 0;     ///< Frame bytes since the Offer: the ack's byte offset.
  quint32 m_pauseSequence = 0;     ///< The host's sequence of the Pause applied last: an older one retried later is ignored.

  // Counters (stats())
  quint64 m_framesSent = 0;
  quint64 m_partsSent = 0;
  quint64 m_frameBytesSent = 0;
  quint64 m_keyframesSent = 0;
  quint64 m_keepAlivesSent = 0;
  quint64 m_acksReceived = 0;
  quint64 m_keyframeRequestsReceived = 0;
  quint64 m_ackTimeouts = 0;
  quint64 m_partsReceived = 0;
  quint64 m_framesReceived = 0;
  quint64 m_keyframesReceived = 0;
  quint64 m_keepAlivesReceived = 0;
  quint64 m_acksSent = 0;
  quint64 m_keyframeRequestsSent = 0;
  quint64 m_partsOutOfOrder = 0;
  quint64 m_partsBeforeKeyframe = 0;
  quint64 m_skippedOperations = 0;
  quint64 m_messagesDropped = 0;
};

#endif // MM_SCREENSHARESESSION_H
