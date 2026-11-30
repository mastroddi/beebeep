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

import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.os.PowerManager;
import android.os.SystemClock;
import android.util.Log;

/**
 * BeeBEEP's periodic wake while its foreground service runs, for C++'s
 * AndroidBackgroundWake: a sleeping phone sends nothing, so a desktop alone
 * never finds it again, and a link that died while it slept is not seen.
 * Every interval an alarm wakes it; the wake holds the CPU a few seconds
 * while C++ asks every link and dials whoever has none, then lets it sleep.
 *
 * **setAndAllowWhileIdle(), inexact, one at a time**: no exact-alarm
 * permission, and Doze lets one through about every 9 minutes -- a wake
 * minutes late costs nothing here. Each wake arms the next, and the
 * service's start and stop arm and cancel it, so no wake comes once
 * "Run in the background" is off.
 *
 * **The CPU held until C++ says the wake's work settled** (release()),
 * at most the hold (acquire with a timeout): the alarm holds it only while
 * BeeWakeReceiver.onReceive() runs, milliseconds, while the wake's work is
 * network round trips on Qt's threads. Held the whole hold every time, the
 * lock was most of what a wake cost; the timeout still releases it
 * whatever happens, so it can never leak.
 */
public final class BeeWake
{
  private static final String TAG = "BeeBEEP";
  private static final String ACTION_WAKE = "net.beebeep.beebeep.action.BACKGROUND_WAKE";
  private static final String WAKE_LOCK_TAG = "BeeBEEP:backgroundWake";

  // The numbers C++ gave (configure()); 0: no wake.
  private static volatile long sIntervalMs = 0;
  private static volatile long sHoldMs = 0;

  // The open wake's lock and when it was taken; null between wakes.
  private static PowerManager.WakeLock sLock = null;
  private static long sLockTakenAt = 0;

  private BeeWake() {}

  private static native void nativeWake();

  /** From C++, at its start and whenever the numbers change: armed or cancelled at once while the service runs. */
  static void configure(Context context, long intervalMs, long holdMs)
  {
    sIntervalMs = intervalMs;
    sHoldMs = holdMs;
    if (!BeeForegroundService.isRunning())
      return; // armed by the service when it starts
    if (intervalMs > 0)
      arm(context);
    else
      cancel(context);
  }

  /** The next wake, an interval from now; the service's start and every wake. */
  static void arm(Context context)
  {
    if (sIntervalMs <= 0)
      return;
    AlarmManager alarms = context.getSystemService(AlarmManager.class);
    alarms.setAndAllowWhileIdle(AlarmManager.ELAPSED_REALTIME_WAKEUP, SystemClock.elapsedRealtime() + sIntervalMs, pendingIntent(context));
  }

  /** No more wakes: the service stopped, or the interval is 0. */
  static void cancel(Context context)
  {
    context.getSystemService(AlarmManager.class).cancel(pendingIntent(context));
  }

  /** From BeeWakeReceiver: the CPU held, the next wake armed, C++ told. */
  static void onAlarm(Context context)
  {
    if (!BeeForegroundService.isRunning())
      return; // stopped meanwhile: no more wakes
    PowerManager.WakeLock lock = context.getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, WAKE_LOCK_TAG);
    lock.setReferenceCounted(false);
    lock.acquire(Math.max(1000, sHoldMs)); // released by release(), or by its own timeout
    synchronized (BeeWake.class)
    {
      sLock = lock;
      sLockTakenAt = SystemClock.elapsedRealtime();
    }
    arm(context);
    Log.i(TAG, "BeeWake: a background wake, the CPU held until its work settles, at most " + sHoldMs + " ms");
    try
    {
      nativeWake();
    }
    catch (UnsatisfiedLinkError e)
    {
      Log.w(TAG, "BeeWake: a wake with no BeeBEEP to tell", e);
    }
  }

  /** From C++: the wake's work settled, the CPU may sleep. */
  static void release()
  {
    PowerManager.WakeLock lock;
    long heldMs;
    synchronized (BeeWake.class)
    {
      lock = sLock;
      heldMs = SystemClock.elapsedRealtime() - sLockTakenAt;
      sLock = null;
    }
    if (lock == null)
      return; // no wake open
    if (!lock.isHeld())
    {
      Log.i(TAG, "BeeWake: the wake settled after " + heldMs + " ms, its lock already released by its " + sHoldMs + " ms timeout");
      return;
    }
    lock.release();
    Log.i(TAG, "BeeWake: the wake settled, the CPU held " + heldMs + " ms of at most " + sHoldMs);
  }

  private static PendingIntent pendingIntent(Context context)
  {
    Intent intent = new Intent(context, BeeWakeReceiver.class).setAction(ACTION_WAKE);
    return PendingIntent.getBroadcast(context, 0, intent, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
  }
}
