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

#ifndef MM_SAMPLEPLUGINSESSION_H
#define MM_SAMPLEPLUGINSESSION_H

#include "PluginSessionInterface.h"

#include <QObject>
#include <QStringList>

class PluginHostInterface;

/**
 * @class SamplePluginSession
 * @brief One session of SamplePlugin: echoes what it receives to its sender, Fresh, and keeps a log its screen shows.
 *
 * The session object is also what its QML screen binds to (stateObject()
 * returns this): `log`, the lines of what was sent and received, and
 * `send()`, a Durable line to everybody. A plugin with a screen of its
 * own repeats exactly this: a QObject with the properties and invokables
 * its screen needs, handed to the QML as `session` by BeeBEEP.
 */
class SamplePluginSession : public QObject, public PluginSessionInterface
{
  Q_OBJECT
  Q_PROPERTY( QStringList log READ log NOTIFY logChanged )
  Q_PROPERTY( QStringList participantNames READ participantNames NOTIFY participantNamesChanged )
public:
  explicit SamplePluginSession( PluginHostInterface* host );
  ~SamplePluginSession() override = default;

  void onStarted( const QList<PluginParticipant>& participants ) override;
  void onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes ) override;
  void onParticipantPresenceChanged( const QUuid& participant, bool online ) override;
  void onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path ) override;
  void onDeliveryFailed( quint32 sequence ) override;
  void onLiveChannelReady() override;
  void onLiveChannelClosed() override;
  void onSuspended() override;
  void onEnded( PluginSessionControlPayload::Reason reason ) override;
  [[nodiscard]] QObject* stateObject() override { return this; }

  /** @brief What happened in this session so far, one line each, oldest first: what the screen lists. */
  [[nodiscard]] const QStringList& log() const noexcept { return m_log; }
  /** @brief The display names of everybody in the session, the local user included. */
  [[nodiscard]] const QStringList& participantNames() const noexcept { return m_participantNames; }

  /** @brief The screen's Send: text to everybody, Durable (delivered whenever they are back). */
  Q_INVOKABLE void send( const QString& text );

signals:
  void logChanged();
  void participantNamesChanged();

private:
  /** @brief Appends a line to log() and announces it. */
  void addLine( const QString& line );
  /** @brief The display name of participant, or its uuid when unknown. */
  [[nodiscard]] QString nameOf( const QUuid& participant ) const;

  PluginHostInterface* mp_host; /**< Owned by the host, valid for the session's life. */
  QStringList m_log;
  QStringList m_participantNames;
  QList<PluginParticipant> m_participants;
};

#endif // MM_SAMPLEPLUGINSESSION_H
