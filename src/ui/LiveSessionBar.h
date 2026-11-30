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



#ifndef MM_LIVESESSIONBAR_H
#define MM_LIVESESSIONBAR_H

#include "CoreTypes.h"
#include "PluginSessionControlPayload.h"

#include <QObject>
#include <QTimer>
#include <QUuid>
#include <QVariantMap>

class CoreClient;
class CoreState;
struct PluginSession;

/**
 * @class LiveSessionBar
 * @brief The bar on top of every page while a session of a mode that rings runs here (context property `liveSessionBar`): who, how long, Mute and Hang up.
 *
 * **Generic**: it reads the mode's `rings` and `needsMicrophone`, never
 * what the mode is. One bar: one live session per plugin (PluginHost's
 * rule) makes two ringing sessions at once rare -- the first keeps it;
 * `session` is empty when none runs. Every word is decided here --
 * the name ("Unknown" when the other side is not known here), the state
 * line "Voice call in progress" under it, the sentence a screen reader
 * hears ("Voice call with Laura") -- and the length ticks once a second
 * from the published PluginHost::sessionElapsedMsecs(), the monotonic base
 * the record's close takes, so the bar and the chat's badge agree whatever
 * the wall clock does.
 *
 * **Mute is the plugin's, through its interface**: BeeBEEP owns no audio.
 * PluginSessionInterface::canMute() says whether the bar offers Mute,
 * isMuted() what it shows, setMuted() what a press asks; a mute made from
 * the plugin's own screen comes back through
 * PluginHostInterface::notifyMutedChanged() as
 * PluginHost::sessionMutedChanged(). Nothing is looked up by name; a press
 * is CoreClient::toggleSessionMuted(), judged on Core's own state.
 * **Hang up is BeeBEEP's**: PluginHost::endSession(), as the session
 * list's End.
 */
class LiveSessionBar : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantMap session READ session NOTIFY sessionChanged )
public:
  explicit LiveSessionBar( CoreClient& client, QObject* parent = nullptr );
  ~LiveSessionBar() override;

  /** @brief {sessionId, pluginId, modeId, modeName, iconName, otherId, otherName, colorHex, avatarVersion, stateText, text, duration, canMute, muted, canOpen -- its screen shown again through PluginController::requestOpenSession()}; empty while no session of a mode that rings runs here. */
  [[nodiscard]] QVariantMap session() const;
  /**
   * @brief The same map for any session of the host, a mode that rings or not; empty when its plugin is gone.
   *
   * What else shows a running session in BeeBEEP's words -- the phone's
   * ongoing notification (SmartForegroundService) -- reads them here, so the
   * bar and the notification never word it differently.
   */
  [[nodiscard]] static QVariantMap describe( const CoreState& state, const QUuid& session_id );

  /** @brief Ends the session for everybody. */
  Q_INVOKABLE void hangUp();
  /** @brief Mutes or unmutes through the plugin (PluginHost::setSessionMuted()); nothing when it offers no Mute. */
  Q_INVOKABLE void toggleMute();

signals:
  void sessionChanged();

private:
  void onSessionStarted( const PluginSession& session );
  void onSessionEnded( const QUuid& session_id, PluginSessionControlPayload::Reason reason );

  CoreClient& m_client;
  QUuid m_sessionId;
  QTimer m_tickTimer;
};

#endif // MM_LIVESESSIONBAR_H
