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

#ifndef MM_CALLMEDIAENGINE_H
#define MM_CALLMEDIAENGINE_H

#include "AudioFrameChannelInterface.h"
#include "CallConfig.h"
#include "CallFrameRing.h"
#include "LiveChannelFrameReceiver.h"
#include "SmartDeviceBuffer.h"

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QVariantMap>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

class AudioCaptureBackendInterface;
class AudioPlaybackBackendInterface;
class AudioPlayout;
class AudioProcessorInterface;
class AudioReceivePipeline;
class AudioSendPipeline;
class LiveChannel;
class SyntheticAudioSink;
class SyntheticAudioSource;
class QTimer;

/**
 * @class CallMediaEngine
 * @brief Everything audio of one call, on a thread of its own: the microphone, the speaker, the processor, the two pipelines.
 *
 * Lives on CallSession's media thread ("CallMediaThread"): every slot is
 * reached by a queued call from Core's thread, every signal crosses back
 * queued. Nothing audio runs on the main thread, which renders the
 * interface -- and no frame goes through it either: **encoded frames leave
 * by LiveChannel::send() from the media thread**, and **the far end's frames
 * come in on the live channel's own thread** (this object is the channel's
 * LiveChannelFrameReceiver): onLiveFrame() only pushes them into a
 * lock-free CallFrameRing and wakes the media thread, which drains it into
 * the jitter buffer at once, each frame counted from the socket's read
 * time. The jitter buffer stays the media thread's alone.
 *
 * **The playout keeps its own steady clock** (AudioPlayout): a tick on the
 * media thread asks the receive pipeline for the next samples and puts them
 * in a ring the speaker drains at its own pace, whatever batch its sound
 * server pulls -- a jitter buffer pulled by a 170 ms quantum would see its
 * frames come and go in bursts.
 *
 * **The backend is a parameter**: Qt Multimedia's devices, or -- in a Debug
 * build only -- the synthetic microphone and speaker, which measure mouth
 * to ear by their marks; the figures are in the statistics.
 *
 * **A device that stops by itself** (a microphone or headphones unplugged)
 * is started again: the backends open the system's default device at each
 * start, so the call goes on there and deviceLost() tells the screen. When
 * no device of that kind starts, or one keeps stopping (more than
 * deviceRestartMax restarts within deviceRestartWindowMsecs: a broken
 * driver, a flapping headset), failed() ends the call with the reason --
 * a call that reads "active" while nothing is heard is worse than one that
 * ends.
 *
 * **The microphone's deliveries are taken 10 ms at a time**, one piece per
 * turn of this thread's event loop: a sound server's quantum can deliver
 * 170 ms at once, and processed in one go it held the far end's frames and
 * the playout's tick behind it for its whole length.
 *
 * **A device whose stream is underfed** (its buffer below the sound
 * server's quantum: a speaker playing, a microphone delivering, a fraction
 * of real time) is started again with twice the buffer, up to
 * CallConfig::c_maxDeviceBufferMsecs: SmartDeviceBuffer judges each from
 * its rate, every statistics turn.
 */
class CallMediaEngine : public QObject, public AudioFrameChannelInterface, public LiveChannelFrameReceiver
{
  Q_OBJECT
public:
  /** @brief What failed(): the microphone, which the call says to both people, or anything else. */
  enum class Failure : quint8
  {
    Microphone = 0, /**< The microphone did not start, or was lost and none other starts. */
    Other = 1       /**< The speaker, the codec. */
  };
  Q_ENUM( Failure )

  /** @brief How often statsReady() reports, in milliseconds: a test aid's and a screen's pace. */
  static constexpr int c_statsIntervalMsecs = 500;

  /** @brief How many hop delays the statistics keep, the oldest dropped. */
  static constexpr int c_maxHopSamples = 1000;
  /** @brief The live channel's stream the voice rides. */
  static constexpr quint8 c_mediaStream = 0;
  /** @brief How often a measured call samples the media thread's lag: a timer that should fire this often. */
  static constexpr int c_mediaLagSampleMsecs = 10;
  /** @brief Frames the ring from the channel's thread holds: 5 s of one sender at 20 ms, far more than one pull ever leaves. */
  static constexpr int c_inboxFrames = 256;

  /** @brief Makes the microphone backend; the test seam (a device that stops on demand). */
  using CaptureFactory = std::function<std::unique_ptr<AudioCaptureBackendInterface>()>;
  /** @brief Makes the speaker backend; the test seam. */
  using PlaybackFactory = std::function<std::unique_ptr<AudioPlaybackBackendInterface>()>;
  /**
   * @brief The id of the device to open for a direction, given the person's choice (empty: none); empty for the system's default.
   *
   * Asked at every start of a device, a restart after a loss included: the
   * test seam over the system's list of devices (systemDevicePicker()).
   */
  using DevicePicker = std::function<QByteArray( bool microphone, const QByteArray& chosen_id )>;

  /** @brief The chosen device if connected, else the system's default for a voice: AudioDeviceChoice over Qt Multimedia's list. */
  [[nodiscard]] static DevicePicker systemDevicePicker();

  explicit CallMediaEngine( const CallConfig& config, QObject* parent = nullptr );
  ~CallMediaEngine() override;

  /** @brief Replaces the devices the configuration names (before start()); empty factories keep them. */
  void setDeviceFactories( CaptureFactory capture, PlaybackFactory playback );
  /** @brief Replaces the picker (before start()); an empty one keeps the system's. */
  void setDevicePicker( DevicePicker picker );

  /** @brief Whose frames count: set before start(), before the receiver is set, never after (read on the channel's thread). */
  void setFarEnd( const QUuid& far_end );

  // AudioFrameChannelInterface: the send pipeline's channel is this object.
  void sendFrame( const QByteArray& frame ) override;
  void setFrameReceiver( FrameReceiver receiver ) override;

  /** @brief LiveChannelFrameReceiver, on the channel's thread only (the ring's one producer): the far end's voice into the ring, nothing else. */
  void onLiveFrame( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes,
                    qint64 received_at_nsecs ) override;

public slots:
  /** @brief Opens the devices and starts both directions, then becomes the channel's frame receiver; failed() if a device cannot start. */
  void start();
  /** @brief Stops being the channel's frame receiver (waiting for a callback in progress), then stops both directions and closes the devices. */
  void stop();
  /** @brief Where encoded frames go and whose receiver this is, before start(); nullptr after stop() (CallSession clears it, waiting, before the channel closes). */
  void setChannel( LiveChannel* channel );
  /**
   * @brief From any thread: the channel is never touched again, as if setChannel( nullptr ) had run.
   *
   * For a session that gave up waiting for this thread (a device that never answered) and leaves it running: the channel
   * closes with the session, and this engine, still alive, must not reach it once the device answers. **Once it returns,
   * no use of the channel is in flight and none starts**: every use runs under m_channelMutex, which this takes too.
   * **Deliberately cannot block on a stuck engine**: the engine holds the lock only around a call into the channel, never
   * around a device's -- the one place an engine gets stuck.
   */
  void abandonChannel();
  void setMuted( bool muted );
  void setOnHold( bool on_hold );
  /** @brief The encoder's bitrate and protected loss, as SmartCallBitrate decided on Core's thread; from the next frame on. */
  void setEncoderTargets( int bitrate_bps, int loss_percent );
  /** @brief The voice packet's duration, as SmartCallPacketTime decided on Core's thread: from the next frame boundary on, the same encoder. Push-to-talk over Bluetooth keeps its own. */
  void setPacketMsecs( int packet_msecs );
  /**
   * @brief The way of talking (SmartCallTalkMode::Way as an int): over Bluetooth the encoder and the jitter buffer change to the push-to-talk ones.
   *
   * A burst under way ends first. In both push-to-talk ways nothing leaves unless setTalking( true ).
   */
  void setTalkWay( int way );
  /** @brief Push-to-talk: the button held (burst \p burst_id begins: CallSession numbers them) or let go (the burst's last message). */
  void setTalking( bool talking, quint16 burst_id );
  /** @brief Push-to-talk: the burst under way stops and what it holds is dropped, no last message -- a collision lost to the far end. */
  void dropBurst();
  /** @brief A CallVoicePayload of the far end (push-to-talk over Bluetooth), into the jitter buffer: a new burst starts it afresh. */
  void acceptVoiceMessage( const QByteArray& bytes );
  /** @brief The far end's frames last frame_msecs (its Hello): the receiving side counts in them from now on. */
  void setFarEndFrameMsecs( int frame_msecs );
  /** @brief The far end's frames now come another way: what the ring holds goes in first, then the jitter buffer's statistics start again. */
  void restartJitterStatistics();
  /**
   * @brief The person's microphone and speaker (their ids; empty: the system's default), before start() or during the call.
   *
   * During the call a direction whose pick changed is started again on the
   * new device at once, as a loss is; failed() if it does not start.
   */
  void setChosenDevices( const QByteArray& microphone_id, const QByteArray& speaker_id );

signals:
  /** @brief The counters and figures, every c_statsIntervalMsecs and once at the stop. */
  void statsReady( const QVariantMap& stats );
  /** @brief A CallVoicePayload to send to the far end as the plugin's data, Fresh (push-to-talk over Bluetooth). */
  void voiceMessageReady( const QByteArray& bytes );
  /** @brief The call cannot go on: failure says whether the microphone is what failed, reason the log's words. */
  void failed( CallMediaEngine::Failure failure, const QString& reason );
  /** @brief A device found underfed runs with a larger buffer now, on this device (its id): to remember for the next call. */
  void deviceBufferLearned( bool microphone, const QByteArray& device_id, int buffer_msecs );
  /** @brief A device stopped by itself and was started again on the system's default: "microphone" or "speaker", and why it stopped. */
  void deviceLost( const QString& device, const QString& reason );
  /** @brief Push-to-talk over the live channel: no far-end frame for pttBurstIdleMsecs after some came -- the far end's burst is over, whatever its Floor says. */
  void liveVoiceStopped();

private slots:
  void reportStats();
  /** @brief The channel's thread posted a drain: the ring into the jitter buffer now. */
  void onDrainPosted();
  /** @brief Each device's rate judged; an underfed one started again with a larger buffer. */
  void adaptDeviceBuffers();
  /** @brief A measured call's lag sample: how late this thread's timer fired, re-armed. */
  void sampleMediaLag();
  /** @brief The next 10 ms of the microphone's last delivery through the send pipeline, posted from the one before. */
  void onCapturePiecePosted();

private:
  [[nodiscard]] QVariantMap stats() const;
  /** @brief A device stopped by itself (queued from its stopped handler): started again, else the call fails. */
  void onDeviceStopped( bool microphone, const QString& reason );
  /** @brief The device of a direction now, by the picker: what start() opens. */
  [[nodiscard]] QByteArray pickedDeviceId( bool microphone ) const;
  [[nodiscard]] bool startCapture();
  [[nodiscard]] bool startPlayback();
  /** @brief The device started again with buffer_msecs, found moving rate_percent of real time; failed() if it does not start. */
  void growDeviceBuffer( bool microphone, int buffer_msecs, double rate_percent );
  /** @brief The ring into the jitter buffer, each frame at its socket's arrival, a frame older than the buffer's maximum skipped: as frames arrive, and at every playout tick. */
  /** @brief Runs use with the channel under m_channelMutex, unless there is none or it was abandoned; whether use ran. */
  bool withChannel( const std::function<void( LiveChannel& )>& use );
  void drainInbox();
  /** @brief Tells the processor the echo's delay as far as it is measured: the playout ring's fill (one tick before any) and half of each device's batch (of its buffer before any). */
  void updateStreamDelay();
  /** @brief One 10 ms piece of what the microphone delivered through the send pipeline; the next one posted while any is left. */
  void processCapturePiece();
  static void noteSample( QList<double>& samples, double value );

  CallConfig m_config;
  std::unique_ptr<AudioProcessorInterface> mp_processor;
  std::unique_ptr<AudioSendPipeline> mp_sender;
  std::unique_ptr<AudioReceivePipeline> mp_receiver;
  /** @brief The encoder and jitter config of the way of talking now. */
  [[nodiscard]] OpusEncoderConfig encoderConfigForWay() const;
  [[nodiscard]] JitterBufferConfig jitterConfigForWay() const;
  /** @brief Sends what a push-to-talk burst holds, \p last for its end. */
  void flushVoice( bool last );
  int m_talkWay = 0;                       ///< SmartCallTalkMode::Way, as an int
  int m_packetMsecs = 0;                   ///< SmartCallPacketTime's duration on the live channel; 0: the configured frameMsecs
  bool m_talking = false;                  ///< Push-to-talk: the button is held
  bool m_muted = false;                    ///< Kept across a rebuilt sender
  bool m_onHold = false;
  quint16 m_burstId = 0;                   ///< This side's latest burst
  quint16 m_burstSequence = 0;             ///< Frames of it sent so far
  QList<QByteArray> m_pendingVoice;        ///< Codec packets waiting for their message
  quint8 m_pendingPrefix = 0;              ///< The latest pending frame's AudioMediaFrame prefix: the message's
  quint32 m_pendingTimestamp = 0;          ///< The first pending frame's sender time
  int m_heardBurst = -1;                   ///< The far end's burst the jitter buffer holds, -1 before any
  int m_voiceMessagesRefused = 0;          ///< Unreadable voice payloads
  std::unique_ptr<AudioCaptureBackendInterface> mp_capture;
  std::unique_ptr<AudioPlaybackBackendInterface> mp_playback;
  std::unique_ptr<AudioPlayout> mp_playout;
  SyntheticAudioSource* mp_syntheticSource = nullptr; ///< mp_capture when synthetic: its marks
  SyntheticAudioSink* mp_syntheticSink = nullptr;     ///< mp_playback when synthetic: its hearings
  QTimer* mp_statsTimer = nullptr;
  CaptureFactory m_captureFactory;
  PlaybackFactory m_playbackFactory;
  DevicePicker m_devicePicker;
  QByteArray m_chosenMicrophoneId; ///< The person's choice, this thread's: setChosenDevices() is posted here
  QByteArray m_chosenSpeakerId;
  CallFrameRing m_inbox{ c_inboxFrames }; ///< The channel's thread pushes, this thread drains: the state the two share, with m_drainPosted
  std::atomic<bool> m_drainPosted{ false }; ///< A drain is queued on this thread: the channel's thread posts one, not one per frame
  QUuid m_farEnd;                          ///< Immutable once the receiver is set
  mutable QMutex m_channelMutex;           ///< Held around every use of mp_channel and by abandonChannel(): never around a device call
  LiveChannel* mp_channel = nullptr;       ///< Under m_channelMutex
  bool m_channelAbandoned = false;         ///< Under m_channelMutex: abandonChannel() was called, the channel is never used again
  int m_inboxStale = 0;                    ///< Frames drained older than the jitter buffer's maximum, skipped: this thread's only
  QList<double> m_outboundHopMsecs;        ///< Time spent in LiveChannel::send() on this thread: the handoff to the channel's thread
  QList<double> m_inboundHopMsecs;         ///< The socket's read to the jitter buffer: the ring's wait and this thread's queue
  QList<double> m_oneWayMsecs; ///< The far end's seal to the socket's read here, on the monotonic clock: meaningful when both ends share it (one machine)
  bool m_measureLag = false;            ///< A Debug build with measureMediaLag (or the synthetic devices): the spans below are kept
  QTimer* mp_lagTimer = nullptr;
  QTimer* mp_liveVoiceIdleTimer = nullptr; ///< Push-to-talk over the live channel: re-armed at each far-end frame, its timeout is liveVoiceStopped()
  double m_lagDueMsecs = 0.0;
  QList<double> m_mediaLagMsecs;        ///< How late a 10 ms timer of this thread fired: the longest a posted drain could wait
  QList<double> m_playoutBusyMsecs;     ///< Each playout tick's work here (the drain and the receive pipeline)
  QList<double> m_captureBusyMsecs;     ///< Each 10 ms piece's work here (the send pipeline, the encode, the send)
  std::atomic<int> m_speakerPullsHere{ -1 }; ///< 1 if the speaker's pulls run on this thread, 0 if on another, -1 before the first
  SmartDeviceBuffer m_speakerBuffer;    ///< Judges the speaker's rate: this thread's
  SmartDeviceBuffer m_microphoneBuffer; ///< Judges the microphone's rate: this thread's
  qint64 m_capturedFrames = 0;          ///< What the microphone delivered since its start
  QByteArray m_captureDeviceId;         ///< The microphone opened last, to tell another one from a restart of the same
  bool m_captureDeviceOpened = false;   ///< A microphone was opened before: the first start is no change
  int m_largestCaptureFrames = 0;       ///< The most it delivered at once: its batch
  QList<double> m_captureBatchFrames;   ///< What it delivered at each call, the last thousand: its batch as it runs
  std::vector<float> m_capturePending;  ///< What the microphone delivered and the send pipeline has not taken yet
  size_t m_capturePendingRead = 0;      ///< Where the next piece starts in m_capturePending
  bool m_capturePiecePosted = false;    ///< The next piece is queued on this thread
  QHash<bool, QList<qint64>> m_deviceRestartsMsecs; ///< Per device (true: the microphone), when it was started again within the window
  bool m_running = false;
};

#endif // MM_CALLMEDIAENGINE_H
