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


#ifndef MM_ANDROIDNOTIFICATIONSHADE_H
#define MM_ANDROIDNOTIFICATIONSHADE_H

#include "NotificationShadeInterface.h"

/**
 * @class AndroidNotificationShade
 * @brief NotificationShadeInterface on Android: the Java class BeeNotifications and Android's NotificationManager, through JNI.
 *
 * Each call is one static method of BeeNotifications, which draws exactly
 * what it is told; its four channels and their translated names are set up
 * at construction. A tap (BeeActivity) and a "Mark as read"
 * (BeeNotificationReceiver) come back through native methods registered at
 * construction, on Android's own thread, and are queued to this object's
 * thread as tapped() and markAsReadTapped(). One instance in the
 * application (Main.cpp), since a native method has no object to call but
 * a static one.
 */
class AndroidNotificationShade : public NotificationShadeInterface
{
  Q_OBJECT

public:
  explicit AndroidNotificationShade( QObject* parent = nullptr );
  ~AndroidNotificationShade() override;

  void postChat( VNumber chat_id, const QList<ChatNotice>& lines, int number, bool silent ) override;
  void cancelChat( VNumber chat_id ) override;
  void postSummary( const QString& text ) override;
  void cancelSummary() override;
  void postNotice( const QUuid& notice_id, const QString& title, const QString& text, VNumber chat_id, bool is_ring ) override;
  void cancelNotice( const QUuid& notice_id ) override;
  void cancelAll() override;

};

#endif // MM_ANDROIDNOTIFICATIONSHADE_H
