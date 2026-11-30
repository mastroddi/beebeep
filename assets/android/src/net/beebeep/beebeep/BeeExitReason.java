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

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.Context;
import android.os.Build;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.TimeZone;

/**
 * How BeeBEEP's previous process ended, for C++'s AndroidExitReason: the
 * system's own record (ApplicationExitInfo, Android 11+). Nothing restarts
 * BeeBEEP after its process dies, so a kill while it ran in the background
 * left the person unreachable until they opened it again; this line says
 * at the next start whether, and why, that happened.
 */
public final class BeeExitReason
{
  private BeeExitReason() {}

  /** One English line -- the reason, its status, how important the process was, when -- or "" when the system keeps no record. */
  static String previous(Context context)
  {
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R)
      return ""; // no record before Android 11
    ActivityManager manager = context.getSystemService(ActivityManager.class);
    List<ApplicationExitInfo> exits = manager.getHistoricalProcessExitReasons(context.getPackageName(), 0, 1);
    if (exits.isEmpty())
      return "";
    ApplicationExitInfo exit = exits.get(0);
    SimpleDateFormat utc = new SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", Locale.ROOT);
    utc.setTimeZone(TimeZone.getTimeZone("UTC"));
    String line = reasonName(exit.getReason()) + " (status " + exit.getStatus() + "), importance " + importanceName(exit.getImportance())
                  + ", at " + utc.format(new Date(exit.getTimestamp()));
    String description = exit.getDescription();
    return description == null || description.isEmpty() ? line : line + ": " + description;
  }

  private static String reasonName(int reason)
  {
    switch (reason)
    {
      case ApplicationExitInfo.REASON_EXIT_SELF: return "exitSelf";
      case ApplicationExitInfo.REASON_SIGNALED: return "signaled";
      case ApplicationExitInfo.REASON_LOW_MEMORY: return "lowMemory";
      case ApplicationExitInfo.REASON_CRASH: return "crash";
      case ApplicationExitInfo.REASON_CRASH_NATIVE: return "crashNative";
      case ApplicationExitInfo.REASON_ANR: return "anr";
      case ApplicationExitInfo.REASON_INITIALIZATION_FAILURE: return "initializationFailure";
      case ApplicationExitInfo.REASON_PERMISSION_CHANGE: return "permissionChange";
      case ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE: return "excessiveResourceUsage";
      case ApplicationExitInfo.REASON_USER_REQUESTED: return "userRequested";
      case ApplicationExitInfo.REASON_USER_STOPPED: return "userStopped";
      case ApplicationExitInfo.REASON_DEPENDENCY_DIED: return "dependencyDied";
      case ApplicationExitInfo.REASON_OTHER: return "other";
      case ApplicationExitInfo.REASON_FREEZER: return "freezer";
      case ApplicationExitInfo.REASON_PACKAGE_STATE_CHANGE: return "packageStateChange";
      case ApplicationExitInfo.REASON_PACKAGE_UPDATED: return "packageUpdated";
      default: return "unknown " + reason;
    }
  }

  private static String importanceName(int importance)
  {
    if (importance <= ActivityManager.RunningAppProcessInfo.IMPORTANCE_FOREGROUND)
      return "foreground";
    if (importance <= ActivityManager.RunningAppProcessInfo.IMPORTANCE_FOREGROUND_SERVICE)
      return "foregroundService";
    if (importance <= ActivityManager.RunningAppProcessInfo.IMPORTANCE_VISIBLE)
      return "visible";
    if (importance <= ActivityManager.RunningAppProcessInfo.IMPORTANCE_PERCEPTIBLE)
      return "perceptible";
    if (importance <= ActivityManager.RunningAppProcessInfo.IMPORTANCE_SERVICE)
      return "service";
    if (importance <= ActivityManager.RunningAppProcessInfo.IMPORTANCE_TOP_SLEEPING)
      return "topSleeping";
    if (importance <= ActivityManager.RunningAppProcessInfo.IMPORTANCE_CACHED)
      return "cached";
    return "gone";
  }
}
