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

#ifndef MM_SMARTFOREGROUNDSERVICE_H
#define MM_SMARTFOREGROUNDSERVICE_H

#include "ForegroundServiceNotice.h"
#include "PluginSessionControlPayload.h"

#include <QObject>
#include <QTimer>
#include <QUuid>

class CoreClient;
class ForegroundServiceInterface;
struct PluginSession;

/**
 * @class SmartForegroundService
 * @brief Decides whether a phone's foreground service runs, when it starts and stops, and which notice it shows.
 *
 * **Two reasons to run it, one service**: "Run in the background"
 * (setRunInBackground(), the person's preference) and a session whose
 * mode needs the microphone (PluginHost::sessionStarted, the mode's
 * `needsMicrophone`, never what the mode is). While either holds, it
 * runs; once neither does, it stops. **The session wins the
 * notification**: the in-call bar's own words (LiveSessionBar::describe():
 * who, and "Voice call in progress") with Hang up and the microphone kept;
 * its end gives back BeeBEEP's own notice ("3 people online", Quit), or
 * stops the service when the preference is off. Two sessions needing the
 * microphone at once (two plugins, each live) keep it for the first.
 * The notice names its session (ForegroundServiceNotice::sessionId):
 * the notification's Hang up ends that one, posted by the service straight
 * to Core's side (AndroidForegroundService::setHangUpReceiver()).
 *
 * **Deliberately started only while BeeBEEP is in front** (setInFront()):
 * a phone refuses to start a foreground service from the background, so a
 * wanted service that is not running starts at the next return to front.
 * A session's notice is tried at once: a session starts from Call or
 * Answer, both pressed in BeeBEEP's own window. Once running, the service
 * changes its notice from the background too.
 *
 * **The count of people online is coalesced** (c_onlineCountUpdateMsecs):
 * a phone drops a notification's updates beyond a few a second, and a
 * network joined brings dozens of changes at once.
 *
 * Facts in, verdicts out: Main.cpp tells it the preference, whether
 * BeeBEEP is in front and the count, and it calls the
 * ForegroundServiceInterface -- nothing here knows the platform.
 */
class SmartForegroundService : public QObject
{
  Q_OBJECT
public:
  SmartForegroundService( CoreClient& client, ForegroundServiceInterface& service, QObject* parent = nullptr );
  /** @brief Stops the service if one still runs: BeeBEEP closing ends what it kept. */
  ~SmartForegroundService() override;

  /** @brief "Run in the background", the person's preference: on, the service runs while BeeBEEP does. */
  void setRunInBackground( bool run_in_background );
  /** @brief Whether BeeBEEP's window is in front: the only time a service may start. */
  void setInFront( bool in_front );
  /** @brief The people reachable now, for BeeBEEP's own notice. */
  void setOnlineCount( int online_count );

  /** @brief Whether the service was started and not stopped since. */
  [[nodiscard]] bool isRunning() const noexcept;
  /** @brief The notice shown now; meaningful only while isRunning(). */
  [[nodiscard]] ForegroundServiceNotice shownNotice() const;
  /** @brief The session the service keeps the microphone for; null when none. */
  [[nodiscard]] QUuid keptSessionId() const noexcept;

signals:
  /** @brief The service started (true) or stopped (false): what keeps BeeBEEP alive in the background, for SmartBackgroundHeartbeat. */
  void runningChanged( bool running );

private:
  void onSessionStarted( const PluginSession& session );
  void onSessionEnded( const QUuid& session_id, PluginSessionControlPayload::Reason reason );
  /** @brief BeeBEEP's own notice: its name, the people online, Quit. */
  [[nodiscard]] ForegroundServiceNotice runningNotice() const;
  /** @brief ForegroundServiceNotice::stoppedText, the same on every notice. */
  [[nodiscard]] static QString stoppedText();
  /** @brief Brings the service in line with the facts: started, its notice changed, or stopped. */
  void reconsider();
  /** @brief Records a start or a stop, and tells it once. */
  void setRunning( bool running );

  CoreClient& m_client;
  ForegroundServiceInterface& m_service;
  bool m_runInBackground = false;
  bool m_inFront = false;
  int m_onlineCount = 0;
  QUuid m_sessionId;
  ForegroundServiceNotice m_sessionNotice;
  bool m_running = false;
  ForegroundServiceNotice m_shownNotice;
  QTimer m_onlineCountTimer;
};

#endif // MM_SMARTFOREGROUNDSERVICE_H
