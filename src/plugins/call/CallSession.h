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

#ifndef MM_CALLSESSION_H
#define MM_CALLSESSION_H

#include "CallConfig.h"
#include "CallControlPayload.h"
#include "CallMediaEngine.h"
#include "PluginSessionInterface.h"
#include "SmartCallBitrate.h"
#include "SmartCallPacketTime.h"
#include "SmartCallQuality.h"
#include "SmartCallTalkMode.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QThread>
#include <QUuid>
#include <QVariantMap>

#include <memory>

class LiveChannel;
class PluginHostInterface;
class QTimer;

/**
 * @class CallSession
 * @brief One voice call, 1:1, as the host sees it and as its screen and the console read it.
 *
 * On Core's thread: the session's callbacks, the control messages
 * (CallControlPayload over send()), the live channel's lifetime. The audio
 * is CallMediaEngine's, on "CallMediaThread", and **no frame passes through
 * Core's thread**: the engine sends on the live channel's stream 0 from the
 * media thread, and is the channel's frame receiver, so the far end's
 * frames reach it on the channel's own thread. The session sets the
 * receiver when the media starts and clears it -- waiting for a frame in
 * progress -- before the engine stops. The hops are measured and reported
 * with the engine's counters.
 *
 * **The session is its own state object**: its properties are what the
 * call's window binds to and what the console's get_plugin_session_state
 * reads -- the state, mute and hold both ways, the path, the quality, and `stats` (the
 * jitter buffer's counters, the levels, the hops, and with the synthetic
 * devices every mark's emission and hearing on the monotonic clock: two
 * instances on one machine pair them by order for mouth to ear).
 *
 * **A path that fails**: on the TCP fallback the call goes on (the screen
 * says so); with no path at all for pathLostEndSecs it ends Error; with no
 * live channel at all by then (no UDP port) it ends Error too.
 *
 * **The far end's mute and hold are its control messages' word**: the
 * frames carry the same flags, kept in the statistics, never two sources
 * for one property. **Each side sends at its own frame duration**: the
 * Hello says it, and the receiving side counts in it.
 *
 * **A Hello, Mute or Hold is never lost for the whole call**: they ride
 * Bounded with a short deadline, and a lost one would leave the far end
 * counting the wrong frame duration (concealment for the whole call) or
 * showing the wrong mute. The far end's every Stats echoes what it heard,
 * and a disagreement sends this side's *current* state again -- never the
 * old message --, as does a delivery the host reports failed.
 *
 * **Push-to-talk's floor is this object's**: one side talks at a time.
 * Taking it is optimistic (the burst starts with its Floor message
 * alongside, no round trip waited for); the far end's Floor message or
 * its first voice message of a new burst says it took it. **A collision
 * goes to the inviter**: both sides know who invited, no clocks compared;
 * the other stops at once and its burst is dropped. A press while the far
 * end holds the floor is refused, so its burst is never cut. The far end
 * lets go with its Floor message, its burst's last voice message, or
 * nothing heard of it for pttBurstIdleMsecs: over Bluetooth each voice
 * message passes here, over the live channel the engine tells the frames'
 * silence.
 *
 * **A device lost mid-call** goes on with the system's default
 * (`deviceLost` names it for the screen); with none, the call ends Error.
 */
class CallSession : public QObject, public PluginSessionInterface
{
  Q_OBJECT
  // The console's alone, read here: the counters move at every stats tick, the length at every read.
  // deviceLost too: a screen reads the loss as one value, lostDevice.
  Q_CLASSINFO( "BeeBEEP-NotMirrored", "farEndProcessor durationMsecs stats farEndStats deviceLost" )
  Q_PROPERTY( QString state READ state NOTIFY changed )
  Q_PROPERTY( bool muted READ isMuted NOTIFY changed )
  Q_PROPERTY( bool onHold READ isOnHold NOTIFY changed )
  Q_PROPERTY( bool farEndMuted READ isFarEndMuted NOTIFY changed )
  Q_PROPERTY( bool farEndOnHold READ isFarEndOnHold NOTIFY changed )
  Q_PROPERTY( QString path READ path NOTIFY changed )
  Q_PROPERTY( QString farEndProcessor READ farEndProcessor NOTIFY changed )
  Q_PROPERTY( qint64 durationMsecs READ durationMsecs NOTIFY changed )
  Q_PROPERTY( qint64 startedAtMsecs READ startedAtMsecs NOTIFY changed )
  Q_PROPERTY( qint64 endedAtMsecs READ endedAtMsecs NOTIFY changed )
  Q_PROPERTY( QVariantMap stats READ stats NOTIFY changed )
  Q_PROPERTY( QVariantMap farEndStats READ farEndStats NOTIFY changed )
  Q_PROPERTY( QString deviceLost READ deviceLost NOTIFY changed )
  Q_PROPERTY( QVariantMap lostDevice READ lostDevice NOTIFY changed )
  Q_PROPERTY( QString quality READ quality NOTIFY changed )
  Q_PROPERTY( bool talking READ isTalking NOTIFY changed )
  Q_PROPERTY( bool farEndTalking READ isFarEndTalking NOTIFY changed )
  Q_PROPERTY( bool canTalk READ canTalk NOTIFY changed )
  Q_PROPERTY( bool pushToTalk READ isPushToTalk NOTIFY changed )
  Q_PROPERTY( bool pushToTalkChosen READ isPushToTalkChosen NOTIFY changed )
  Q_PROPERTY( bool canChoosePushToTalk READ canChoosePushToTalk NOTIFY changed )
  Q_PROPERTY( QVariantMap talkNotice READ talkNotice NOTIFY changed )
public:
  /** @brief The deadline of a Hello, a Mute, a Hold: a state the far end must hear, worthless later. */
  static constexpr quint32 c_controlDeadlineMsecs = 3000;
  /**
   * @brief The longest the end of a call waits for its media thread, on Core's thread: past it the thread is left running
   * (BoundedThreadStop) -- a device stuck there must not stop Core, its network and its deliveries, for good.
   */
  static constexpr int c_mediaStopMsecs = 3000;
  /** @brief How often a measured call (the synthetic devices) samples the lag of its own thread, the host's: a timer that should fire this often. */
  static constexpr int c_coreLagSampleMsecs = 10;
  /** @brief How many lag samples the statistics keep, the oldest dropped: 20 s at the sampling pace. */
  static constexpr int c_maxCoreLagSamples = 2000;

  CallSession( PluginHostInterface* host, const CallConfig& config, QObject* parent = nullptr );
  ~CallSession() override;

  // PluginSessionInterface
  void onStarted( const QList<PluginParticipant>& participants ) override;
  void onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes ) override;
  void onParticipantPresenceChanged( const QUuid& participant, bool online ) override;
  void onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path ) override;
  void onDeliveryFailed( quint32 sequence ) override;
  void onLiveChannelReady() override;
  void onLiveChannelClosed() override;
  void onLiveFrameReceived( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes ) override;
  void onSuspended() override;
  void onEnded( PluginSessionControlPayload::Reason reason ) override;
  [[nodiscard]] QObject* stateObject() override;
  /** @brief A call always has its microphone to mute: BeeBEEP's bar offers Mute. */
  [[nodiscard]] bool canMute() const override { return true; }

  /** @brief "starting", "active", "ended". */
  [[nodiscard]] QString state() const;
  [[nodiscard]] bool isMuted() const noexcept override { return m_muted; }
  [[nodiscard]] bool isOnHold() const noexcept { return m_onHold; }
  [[nodiscard]] bool isFarEndMuted() const noexcept { return m_farEndMuted; }
  [[nodiscard]] bool isFarEndOnHold() const noexcept { return m_farEndOnHold; }
  /** @brief "udp", "tcp", "probing" or "none": where the media goes now. */
  [[nodiscard]] QString path() const;
  [[nodiscard]] const QString& farEndProcessor() const noexcept { return m_farEndProcessor; }
  [[nodiscard]] qint64 durationMsecs() const;
  /** @brief When the call started, on the monotonic clock (monotonicMsecs(), the base a screen's own clock reads too); 0 before. A hold still counts. */
  [[nodiscard]] qint64 startedAtMsecs() const noexcept { return m_started ? m_startedAtMsecs : 0; }
  /** @brief When it ended, on the same clock; 0 while it runs. */
  [[nodiscard]] qint64 endedAtMsecs() const noexcept { return m_ended ? m_endedAtMsecs : 0; }
  [[nodiscard]] QVariantMap stats() const;
  [[nodiscard]] const QVariantMap& farEndStats() const noexcept { return m_farEndStats; }
  /** @brief The device that last stopped by itself and was replaced by the system's default ("microphone", "speaker"); empty while none was. */
  [[nodiscard]] const QString& deviceLost() const noexcept { return m_deviceLost; }
  /** @brief How many devices the call lost so far. */
  [[nodiscard]] int deviceLosses() const noexcept { return m_deviceLosses; }
  /**
   * @brief The last loss as one value, what the screen reads: `losses` (deviceLosses()) and `name` (deviceLost()).
   *
   * **Deliberately one value**: the screen's handler reads the device of the very loss it was told of, whatever order
   * the mirror tells keys in, and `losses` moves for the same device lost again.
   */
  [[nodiscard]] QVariantMap lostDevice() const { return { { QStringLiteral( "losses" ), m_deviceLosses }, { QStringLiteral( "name" ), m_deviceLost } }; }
  /** @brief The connection as a person reads it, SmartCallQuality's: "good", "fair", "poor", or empty before there is a verdict. */
  [[nodiscard]] QString quality() const { return SmartCallQuality::levelName( m_quality.level() ); }

  /** @brief The test seam: the engine's devices come from these factories (before the call starts). */
  void setDeviceFactories( CallMediaEngine::CaptureFactory capture, CallMediaEngine::PlaybackFactory playback );
  /** @brief The test seam: which device a direction opens, from the person's choice (before the call starts); the system's list by default. */
  void setDevicePicker( CallMediaEngine::DevicePicker picker );

  /** @brief From BeeBEEP's bar (PluginSessionInterface) or the call's own screen alike; the host is told either way. */
  Q_INVOKABLE void setMuted( bool muted ) override;
  Q_INVOKABLE void setOnHold( bool on_hold );
  /**
   * @brief Push-to-talk: the button held or let go. Ignored while the call talks both at once.
   *
   * Held: a new burst and its Floor message, at once; refused while the far end holds the floor. Let go: the Floor
   * message, and over Bluetooth the burst's last voice message.
   */
  Q_INVOKABLE void setTalking( bool talking );
  /** @brief The way of talking now. */
  [[nodiscard]] SmartCallTalkMode::Way talkWay() const noexcept { return m_talkWay; }
  /** @brief True while push-to-talk and the button is held: this side holds the floor. */
  [[nodiscard]] bool isTalking() const noexcept { return m_talking; }
  /** @brief True while the far end holds the floor: from its Floor message or its burst's first voice message to its end. */
  [[nodiscard]] bool isFarEndTalking() const noexcept { return m_farEndTalking; }
  /** @brief True in either way of push-to-talk: the window shows "Hold to talk" in place of Mute. */
  [[nodiscard]] bool isPushToTalk() const noexcept { return SmartCallTalkMode::isPushToTalk( m_talkWay ); }
  /** @brief The person's push-to-talk on a direct path, the window's switch. */
  [[nodiscard]] bool isPushToTalkChosen() const noexcept { return m_pushToTalkChosen; }
  /** @brief True where the switch means something: the live channel reaches the far end (both at once, or push-to-talk by hand). */
  [[nodiscard]] bool canChoosePushToTalk() const noexcept
  {
    return !m_ended && ( m_talkWay == SmartCallTalkMode::Way::Duplex || m_talkWay == SmartCallTalkMode::Way::PushToTalkLive );
  }
  /**
   * @brief The latest change of way to say, as one value: `count` (how many so far) and `notice` ("weakPath", "pathBack").
   *
   * **Deliberately one value with a count**, as lostDevice: the window says each change for a while, the same one again too.
   */
  [[nodiscard]] QVariantMap talkNotice() const;
  /** @brief True when a press would start a burst: push-to-talk, the call not over, the far end not talking. */
  [[nodiscard]] bool canTalk() const noexcept { return !m_ended && SmartCallTalkMode::isPushToTalk( m_talkWay ) && !m_farEndTalking; }
  /** @brief The window's switch: push-to-talk on a direct path, or both at once again. Over Bluetooth it is push-to-talk whatever the choice. */
  Q_INVOKABLE void setPushToTalkChosen( bool chosen );
  /** @brief The screen's Mute: the opposite of the call's own state, so two presses before the screen hears back build on each other. */
  Q_INVOKABLE void toggleMuted() { setMuted( !m_muted ); }
  /** @brief The screen's Hold, as toggleMuted(). */
  Q_INVOKABLE void toggleOnHold() { setOnHold( !m_onHold ); }
  /** @brief Hangs up: the session ends for both. */
  Q_INVOKABLE void hangUp();
  /**
   * @brief Reads the person's microphone and speaker again from BeeBEEP and moves the call to them: the screen's word after a choice.
   *
   * **Deliberately asked, never watched**: BeeBEEP tells a plugin of no
   * setting's change, and the call's screen is where the choice is made
   * during a call (its menu, or Settings while it is open).
   */
  Q_INVOKABLE void reopenDevices();

signals:
  void changed();

private slots:
  void onStatsReady( const QVariantMap& stats );
  void onEngineFailed( CallMediaEngine::Failure failure, const QString& reason );
  void onDeviceLost( const QString& device, const QString& reason );
  /** @brief The engine grew a device's buffer: remembered for that device, in the plugin's own settings. */
  void onDeviceBufferLearned( bool microphone, const QByteArray& device_id, int buffer_msecs );
  void onNoPathTooLong();
  /** @brief Nothing heard of the far end's burst for pttBurstIdleMsecs: its end was lost, the floor is free. */
  void onFarEndBurstIdle();
  /** @brief Push-to-talk over the live channel: the engine heard no far-end frame for pttBurstIdleMsecs -- the floor is free. */
  void onLiveVoiceStopped();
  void sendStats();

private:
  void startMedia();
  /** @brief The session's numbers, each device's buffer raised to what worked on it before (the devices the call opens, a real call only). */
  [[nodiscard]] CallConfig configWithRememberedBuffers() const;
  /** @brief Ends the session on the next turn of the event loop: never inside a call into this object, which the host deletes at the end. */
  void endLater( PluginSessionControlPayload::Reason reason );
  void stopMedia();
  /** @brief Sends this side's current state of kind (a Hello, a Mute, a Hold, a Floor), Bounded; the sequence remembered for onDeliveryFailed(). */
  void sendState( CallControlPayload::Kind kind );
  /** @brief The far end's Stats echoed what it heard of this side: what disagrees with the current state is sent again. */
  void checkEcho( const CallControlPayload& stats );
  /** @brief True when the call's voice has a way to the far end on \p path (SmartCallTalkMode::decide() is not None). */
  [[nodiscard]] bool carriesAudio( const PluginParticipantPath& path ) const noexcept;
  /** @brief Decides the way of talking for \p path: the no-path timer, the way, the sentence of a change. */
  void updateTalkWay( const PluginParticipantPath& path );
  /** @brief The far end's burst \p burst_id claims the floor (a Floor message, a voice message): false when it is not heard -- the inviter's own burst won. */
  [[nodiscard]] bool farEndClaimsFloor( quint16 burst_id );
  /** @brief The far end let go of burst \p burst_id (its Floor message, its last voice message): the floor is free, unless another burst holds it already. */
  void farEndReleasesFloor( quint16 burst_id );
  /** @brief The far end holds the floor no longer, whatever its burst. */
  void clearFarEndFloor();
  /** @brief True when this side invited: its burst wins a collision. */
  [[nodiscard]] bool isInviter() const;
  /** @brief Hands the way of talking to the media thread's engine. */
  void applyTalkWay();
  /** @brief Hands SmartCallBitrate's bitrate and protected loss to the media thread's encoder. */
  void applyEncoderTargets();
  void applyPacketTime();

  PluginHostInterface* mp_host;
  CallConfig m_config;
  QUuid m_farEnd;
  std::unique_ptr<QThread> mp_mediaThread; ///< made at startMedia(); released, never destroyed, if it outlives c_mediaStopMsecs
  CallMediaEngine* mp_engine = nullptr;
  QTimer* mp_noPathTimer;
  QTimer* mp_statsTimer;
  QTimer* mp_farEndBurstTimer; ///< Over Bluetooth: re-armed at each voice message of the far end's burst, its timeout frees the floor
  bool m_started = false;
  bool m_ended = false;
  bool m_muted = false;
  bool m_onHold = false;
  bool m_farEndMuted = false;
  bool m_farEndOnHold = false;
  QString m_farEndProcessor;
  qint64 m_startedAtMsecs = 0;
  qint64 m_endedAtMsecs = 0;
  int m_farEndFrameMsecs = 0;
  int m_channelPath = 0;
  QVariantMap m_engineStats;
  int m_framesBeforeReceiver = 0; ///< Frames the channel handed to this thread before the engine was its receiver: dropped, counted
  QVariantMap m_farEndStats;
  LiveChannel* mp_channel = nullptr; ///< The host's channel while the media runs: the engine sends on it and is its frame receiver
  QTimer* mp_coreLagTimer = nullptr; ///< A measured call only: re-armed at each timeout, how late it fires is the host thread's lag
  double m_coreLagDueMsecs = 0.0;
  QList<double> m_coreLagMsecs;
  QHash<CallControlPayload::Kind, quint32> m_stateSequences; ///< The last sequence each state kind went out with: a failure of an older one is moot
  QString m_deviceLost;
  int m_deviceLosses = 0;
  SmartCallQuality m_quality; ///< Fed with what this side hears (the engine's statistics) and what the far end hears (its Stats)
  SmartCallBitrate m_bitrate; ///< Fed with the far end's Stats and the path: the encoder's bitrate and protected loss
  SmartCallPacketTime m_packetTime; ///< Fed with the far end's Stats and its Hello: the voice packet's duration, before the bitrate answers a queue
  bool m_farEndHelloReceived = false; ///< The far end's first Hello arrived: a Bluetooth path may carry the voice
  bool m_pushToTalkChosen = false;    ///< Push-to-talk chosen by hand on a direct path
  bool m_talking = false;             ///< Push-to-talk: the button held
  quint16 m_burstId = 0;              ///< This side's latest burst: its Floor messages and voice messages carry it
  bool m_farEndTalking = false;       ///< The far end holds the floor
  quint16 m_farEndBurstId = 0;        ///< The far end's burst holding the floor, while m_farEndTalking
  int m_lostFarEndBurstId = -1;       ///< The far end's burst that lost a collision to this side's: never heard, never a claim
  int m_endedFarEndBurstId = -1;      ///< The far end's burst it let go last: what still comes of it is no claim
  SmartCallTalkMode::Way m_talkWay = SmartCallTalkMode::Way::None;
  SmartCallTalkMode::Notice m_talkNotice = SmartCallTalkMode::Notice::None; ///< The latest change's sentence, for the window
  int m_talkNotices = 0;              ///< How many sentences so far: the window says the same one again
  CallMediaEngine::CaptureFactory m_captureFactory;
  CallMediaEngine::PlaybackFactory m_playbackFactory;
  CallMediaEngine::DevicePicker m_devicePicker = CallMediaEngine::systemDevicePicker();
};

#endif // MM_CALLSESSION_H
