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


#ifndef MM_MACUSERNOTIFIER_H
#define MM_MACUSERNOTIFIER_H

#include "DesktopNotifier.h"
#include "NotificationPermission.h"
#include "UserNotificationCenterInterface.h"

/**
 * @class MacUserNotifier
 * @brief macOS' own notifications (UserNotifications), through UserNotificationCenterInterface.
 *
 * Each notification carries its chat and message: a click on an older one
 * opens its own chat, not the last one shown. It makes no sound of its own
 * (BeeBEEP's beep is the one), and says when the system will not show it
 * (reachesThePerson()), so a notice is said another way.
 *
 * **Deliberately the system's question is not asked here**: NotificationPermission
 * asks it, once, with permissionStatus() and isRead() reading the answer.
 */
class MacUserNotifier : public DesktopNotifier
{
  Q_OBJECT

public:
  /**
   * @param center The system's notification center; must outlive this object.
   * @param parent The QObject parent.
   */
  explicit MacUserNotifier( UserNotificationCenterInterface& center, QObject* parent = nullptr );

  void show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid ) override;
  [[nodiscard]] bool playsItsOwnSound() const noexcept override;

  /** @brief True: a posted notification may carry macOS's default sound. */
  [[nodiscard]] bool canPlaySystemSound() const noexcept override;
  /** @brief False only when the system said no, or shows nothing but the badge and the list: an answer not read yet hands the notice over. */
  [[nodiscard]] bool reachesThePerson() override;
  void withdraw( const QUuid& message_uuid ) override;
  void withdrawChat( VNumber chat_id ) override;

  /** @brief The system's answer as NotificationPermission reads it: one not read yet counts as allowed, so nothing is said refused before it. */
  [[nodiscard]] static NotificationPermission::Status permissionStatus( UserNotificationCenterInterface::Authorization authorization ) noexcept;
  /** @brief Whether the system's answer has been read at all: the question waits for it. */
  [[nodiscard]] static bool isRead( UserNotificationCenterInterface::Authorization authorization ) noexcept;

private:
  UserNotificationCenterInterface& m_center;
};

#endif // MM_MACUSERNOTIFIER_H
