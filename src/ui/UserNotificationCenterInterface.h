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


#ifndef MM_USERNOTIFICATIONCENTERINTERFACE_H
#define MM_USERNOTIFICATIONCENTERINTERFACE_H

#include "CoreTypes.h"

#include <QObject>
#include <QString>
#include <QUuid>

/**
 * @class UserNotificationCenterInterface
 * @brief The system's notification center as MacUserNotifier sees it: its answer, what it shows, a click on it.
 *
 * AppleUserNotificationCenter is the one that talks to Apple's
 * UserNotifications framework; a test hands MacUserNotifier a fake. The
 * system answers asynchronously: authorization() is the last answer read,
 * statusChanged() says a new one arrived (refresh()).
 */
class UserNotificationCenterInterface : public QObject
{
  Q_OBJECT

public:
  /** @brief What the system said of BeeBEEP's notifications. */
  enum class Authorization
  {
    Unknown,       /**< Not read yet: never taken for an answer. */
    NotDetermined, /**< Never asked: the question can be put. */
    Denied,        /**< Refused, or turned off in the system's settings. */
    Allowed        /**< Allowed (provisionally too). */
  };

  explicit UserNotificationCenterInterface( QObject* parent = nullptr ) : QObject( parent ) {}
  ~UserNotificationCenterInterface() override = default;

  /** @brief The last answer read. */
  [[nodiscard]] virtual Authorization authorization() const = 0;
  /** @brief Allowed, and its notifications shown as alerts or banners (the person may keep only the badge or the list). */
  [[nodiscard]] virtual bool showsAlerts() const = 0;
  /** @brief Reads the system's answer again; statusChanged() when it arrives. */
  virtual void refresh() = 0;
  /** @brief Puts the system's question (alerts, sounds, badges); statusChanged() with the answer. */
  virtual void requestAuthorization() = 0;
  /** @brief Shows one notification: a click on it is activated( chat_id, message_uuid ). */
  virtual void post( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid, bool with_sound ) = 0;
  /** @brief Takes back the notification of message_uuid. */
  virtual void remove( const QUuid& message_uuid ) = 0;
  /** @brief Takes back every notification of chat_id. */
  virtual void removeChat( VNumber chat_id ) = 0;
  /** @brief Opens the system's notification settings at BeeBEEP; false when it could not. */
  virtual bool openSystemSettings() = 0;

signals:
  /** @brief A new answer was read: authorization() or showsAlerts() may have changed. */
  void statusChanged();
  /** @brief The person clicked a notification post() showed. */
  void activated( VNumber chat_id, const QUuid& message_uuid );
};

#endif // MM_USERNOTIFICATIONCENTERINTERFACE_H
