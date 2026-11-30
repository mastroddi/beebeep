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

package net.beebeep.beebeep;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/**
 * A chat notification's "Mark as read": handed to
 * BeeNotifications.deliverMarkAsRead(), and from there to C++, which marks
 * the chat read as opening it would and takes the notification back. Opens
 * nothing. Not exported: only BeeBEEP's own PendingIntents reach it.
 */
public class BeeNotificationReceiver extends BroadcastReceiver
{
  @Override
  public void onReceive(Context context, Intent intent)
  {
    if (BeeNotifications.ACTION_MARK_AS_READ.equals(intent.getAction()))
      BeeNotifications.deliverMarkAsRead(intent.getLongExtra(BeeNotifications.EXTRA_CHAT_ID, 0));
  }
}
