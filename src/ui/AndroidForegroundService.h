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

#ifndef MM_ANDROIDFOREGROUNDSERVICE_H
#define MM_ANDROIDFOREGROUNDSERVICE_H

#include "ForegroundServiceInterface.h"

#include <QObject>
#include <QPointer>
#include <QUuid>

#include <functional>

/**
 * @class AndroidForegroundService
 * @brief ForegroundServiceInterface on Android: BeeBEEP's foreground service (the Java class BeeForegroundService), through JNI.
 *
 * show() and stop() call the Java class's static methods; the
 * notification's Hang up and Quit come back through native methods
 * registered at construction, on Android's own thread: Quit is queued to
 * this object's thread as quitRequested(), Hang up is posted to the
 * hang-up's receiver with the session the notice was shown for
 * (setHangUpReceiver()). One instance in the application (Main.cpp),
 * since a native method has no object to call but a static one.
 *
 * **Deliberately the hang-up straight to Core's side**, with the id this
 * service keeps: a stalled GUI thread must not keep a call going. A tap
 * that comes late -- the call ended meanwhile -- names a session Core has
 * ended already, and ending it again does nothing.
 */
class AndroidForegroundService : public QObject, public ForegroundServiceInterface
{
  Q_OBJECT
public:
  explicit AndroidForegroundService( QObject* parent = nullptr );
  ~AndroidForegroundService() override;

  [[nodiscard]] bool show( const ForegroundServiceNotice& notice ) override;
  void stop() override;

  /**
   * @brief What the notification's Hang up runs, and on whose thread: posted there from Android's with the session shown.
   *
   * **The context is CoreServices**, built on Core's thread with the services.
   * A Hang up while no call is shown, or before this is set, is dropped
   * (logged): there is no session it could end.
   * @param context Clear it (nullptr) before context ends; the destructor clears it too.
   * @param hang_up Run on context's thread with the uuid of the session the notification showed; ignored when context is null.
   */
  void setHangUpReceiver( QObject* context, std::function<void( const QUuid& session_id )> hang_up );

signals:
  /** @brief The notification's Quit was pressed. */
  void quitRequested();

private:
  /** @brief Points the native Hang up at the receiver with the session shown, or at nothing. */
  void routeHangUp();

  QPointer<QObject> mp_hangUpContext;
  std::function<void( const QUuid& session_id )> m_hangUp;
  QUuid m_shownSessionId; /**< The call the shown notice's Hang up ends; null while none is shown. */
};

#endif // MM_ANDROIDFOREGROUNDSERVICE_H
