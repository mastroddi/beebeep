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


#ifndef MM_PLUGINHOSTSESSIONENDPOINT_H
#define MM_PLUGINHOSTSESSIONENDPOINT_H

#include "PluginHostInterface.h"

#include <QUuid>

class PluginHost;

/**
 * @class PluginHostSessionEndpoint
 * @brief The PluginHostInterface one session talks to: every call carries the session's own uuid to PluginHost.
 *
 * One per session, owned by the host's PluginSessionRuntime; it holds
 * nothing but the session uuid and the host, so a session can never
 * name another session or a user outside its own.
 *
 * **Every call hands over a copy of the uuid** (sessionId()), never the
 * member: the host may destroy this endpoint inside the call and go on
 * with the uuid.
 */
class PluginHostSessionEndpoint : public PluginHostInterface
{
public:
  PluginHostSessionEndpoint( PluginHost& host, const QUuid& session_id );

  [[nodiscard]] QUuid sessionId() const override;
  [[nodiscard]] QUuid localUserId() const override;
  [[nodiscard]] QList<PluginParticipant> participants() const override;
  quint32 send( const QByteArray& bytes, DeliveryClass delivery_class, quint32 deadline_msecs, SendPriority priority ) override;
  quint32 sendTo( const QUuid& participant, const QByteArray& bytes, DeliveryClass delivery_class, quint32 deadline_msecs, SendPriority priority ) override;
  [[nodiscard]] PluginParticipantPath pathTo( const QUuid& participant ) const override;
  [[nodiscard]] LiveChannel* liveChannel() const override;
  void notify( const QString& title, const QString& text ) override;
  void end( PluginSessionControlPayload::Reason reason ) override;
  void suspend() override;
  void setDataHeld( bool held ) override;
  [[nodiscard]] QString settingsGroup() const override;
  [[nodiscard]] QVariant setting( const QString& key, const QVariant& default_value ) const override;
  void setSetting( const QString& key, const QVariant& value ) override;
  [[nodiscard]] const QLoggingCategory& logCategory() const override;
  void notifyMutedChanged() override;
  [[nodiscard]] QUuid inviterId() const override;
  void sendToGuiPart( const QVariant& value ) override;
  [[nodiscard]] bool makesGuiParts() const override;
  [[nodiscard]] QByteArray chosenAudioDeviceId( bool input ) const override;
  void noteThreadLeftRunning() override;

private:
  PluginHost& m_host;
  QUuid m_sessionId;
};

#endif // MM_PLUGINHOSTSESSIONENDPOINT_H
