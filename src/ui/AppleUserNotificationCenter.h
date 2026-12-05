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


#ifndef MM_APPLEUSERNOTIFICATIONCENTER_H
#define MM_APPLEUSERNOTIFICATIONCENTER_H

#include "UserNotificationCenterInterface.h"

#include <memory>

/**
 * @class AppleUserNotificationCenter
 * @brief Apple's UserNotifications framework: the system's question, its answer, a notification per message, a click.
 *
 * Each notification's identifier is its message's uuid, its thread the
 * chat (the system groups by it), its userInfo the chat and the message: a
 * click is activated() with that pair. Posted without a sound. The answer
 * is read asynchronously (refresh()) and kept; every result of the system,
 * whatever queue it arrives on, is taken on the main thread.
 *
 * **Only inside an app bundle**: outside one the framework throws and ends
 * the process, so isUsableHere() is asked before one is built (a test
 * runner, a bare binary keep the tray's balloon). One per process: it is
 * the framework's delegate.
 */
class AppleUserNotificationCenter : public UserNotificationCenterInterface
{
public:
  /** @brief True when this process is an app bundle with a bundle identifier: the framework works only there. */
  [[nodiscard]] static bool isUsableHere();

  explicit AppleUserNotificationCenter( QObject* parent = nullptr );
  ~AppleUserNotificationCenter() override;

  AppleUserNotificationCenter( const AppleUserNotificationCenter& ) = delete;
  AppleUserNotificationCenter& operator=( const AppleUserNotificationCenter& ) = delete;

  [[nodiscard]] Authorization authorization() const override;
  [[nodiscard]] bool showsAlerts() const override;
  void refresh() override;
  void requestAuthorization() override;
  void post( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid, bool with_sound ) override;
  void remove( const QUuid& message_uuid ) override;
  void removeChat( VNumber chat_id ) override;
  bool openSystemSettings() override;

private:
  /** @brief Keeps an answer read on the main thread; statusChanged() when it differs, and always for the first. */
  void takeStatus( Authorization authorization, bool shows_alerts );

  struct Private;
  std::unique_ptr<Private> mp;
};

#endif // MM_APPLEUSERNOTIFICATIONCENTER_H
