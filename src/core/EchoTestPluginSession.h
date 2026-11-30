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


#ifndef MM_ECHOTESTPLUGINSESSION_H
#define MM_ECHOTESTPLUGINSESSION_H

#include "PluginSessionInterface.h"

#include <QSet>
#include <QString>

#include <memory>

class EchoTestLiveProbe;

class PluginHostInterface;

/**
 * @class EchoTestPluginSession
 * @brief One session of EchoTestPlugin: echoes what it receives to its sender, Fresh, and logs the rest.
 */
class EchoTestPluginSession : public PluginSessionInterface
{
public:
  /**
   * @param host Owned by the host, valid for the session's life.
   * @param with_probe The mode has the live channel: the session carries an EchoTestLiveProbe (its stateObject()).
   * @param can_mute The mode stands for a call: canMute() true, a flag only (nothing is captured to silence).
   */
  EchoTestPluginSession( PluginHostInterface* host, bool with_probe, bool can_mute = false );
  ~EchoTestPluginSession() override;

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
  /** @brief The live probe (EchoTestLiveProbe) of a live-channel mode, what the console's `live_channel_probe` drives; nullptr otherwise. */
  [[nodiscard]] QObject* stateObject() override;
  [[nodiscard]] bool canMute() const override { return m_canMute; }
  [[nodiscard]] bool isMuted() const override { return m_muted; }
  void setMuted( bool muted ) override;
  [[nodiscard]] bool isSessionOptionOn( const QString& option_id ) const override { return m_optionsOn.contains( option_id ); }
  /** @brief Remembers the option's state, nothing else. */
  void setSessionOption( const QString& option_id, bool on ) override;

  static const QByteArray c_echoPrefix;

private:
  PluginHostInterface* mp_host; /**< Owned by the host, valid for the session's life. */
  std::unique_ptr<EchoTestLiveProbe> mp_probe; /**< Only for a mode with the live channel. */
  bool m_canMute{ false };
  bool m_muted{ false };
  QSet<QString> m_optionsOn;
};

#endif // MM_ECHOTESTPLUGINSESSION_H
