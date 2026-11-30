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

import android.content.Intent;
import android.os.Bundle;

import org.qtproject.qt.android.bindings.QtActivity;

/**
 * BeeBEEP's one activity: Qt's own, plus the hand-over of a tapped
 * notification and of the photo picker's answer (BeeMediaPicker), and a
 * web view's insets clipped to the view (BeeWebViewInsets). BeeNotifications' PendingIntents open this activity with
 * the chat and the message as extras -- the way since Android 12 forbids a
 * trampoline (a receiver or a service starting the activity) -- and they
 * arrive in onCreate() when the tap starts BeeBEEP, in onNewIntent() when
 * its window exists; both go to BeeNotifications.deliverTap(). Named in
 * the manifest; nothing of Qt's beyond the public QtActivity.
 */
public class BeeActivity extends QtActivity
{
  @Override
  public void onCreate(Bundle savedInstanceState)
  {
    super.onCreate(savedInstanceState);
    BeeWebViewInsets.install(this); // a game's page told only the bars it really reaches
    if (savedInstanceState == null) // recreated: the tap was handed over the first time
      deliverTap(getIntent());
  }

  @Override
  protected void onNewIntent(Intent intent)
  {
    super.onNewIntent(intent);
    setIntent(intent);
    deliverTap(intent);
  }

  @Override
  protected void onActivityResult(int requestCode, int resultCode, Intent data)
  {
    super.onActivityResult(requestCode, resultCode, data); // Qt's own pickers
    if (requestCode == BeeMediaPicker.REQUEST_CODE)
      BeeMediaPicker.onResult(this, resultCode, data);
  }

  /** A notification's tap in intent, once: anything else (the launcher's) is left to Qt. */
  private static void deliverTap(Intent intent)
  {
    if (intent == null || !BeeNotifications.ACTION_OPEN.equals(intent.getAction()))
      return;
    long chatId = intent.getLongExtra(BeeNotifications.EXTRA_CHAT_ID, 0);
    String messageUuid = intent.getStringExtra(BeeNotifications.EXTRA_MESSAGE_UUID);
    intent.setAction(null); // handed over: a later look at the intent finds nothing
    BeeNotifications.deliverTap(chatId, messageUuid != null ? messageUuid : "");
  }
}
