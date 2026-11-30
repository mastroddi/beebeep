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

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.util.Log;

import java.io.File;

/**
 * BeeBEEP started again once its process has ended: after "Use a separate
 * identity", the next start is the new identity.
 *
 * **A trampoline in a process of its own** (":restart" in the manifest):
 * BeeBEEP's own process quits as it always does -- the database closed,
 * the Bye said -- and Qt cannot run twice in one process, so the restart
 * cannot live there. This activity, started in front just before the quit,
 * waits for that process to be gone (so the data folder is free), starts
 * BeeBEEP's launcher activity and ends. **Deliberately an activity, never
 * an alarm or a receiver**: since Android 10 only an app in front may start
 * an activity, and this one is in front. If the old process is still there
 * after the wait, it is ended (the same app may end its own process).
 */
public class BeeRestart extends Activity
{
  private static final String TAG = "BeeRestart";
  private static final String EXTRA_PID = "net.beebeep.beebeep.RESTART_PID";
  private static final long POLL_MS = 100;
  private static final long WAIT_MS = 10000;

  /** Called from C++ just before BeeBEEP quits: the restart waits for this process to end. */
  public static void schedule(Context context)
  {
    Intent intent = new Intent(context, BeeRestart.class);
    intent.putExtra(EXTRA_PID, Process.myPid());
    if (!(context instanceof Activity))
      intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
    context.startActivity(intent);
    Log.i(TAG, "BeeBEEP starts again once process " + Process.myPid() + " has ended");
  }

  private final Handler m_handler = new Handler(Looper.getMainLooper());
  private int m_oldPid = 0;
  private long m_deadline = 0;

  @Override
  protected void onCreate(Bundle savedInstanceState)
  {
    super.onCreate(savedInstanceState);
    m_oldPid = getIntent().getIntExtra(EXTRA_PID, 0);
    m_deadline = System.currentTimeMillis() + WAIT_MS;
    m_handler.post(this::waitThenStart);
  }

  private void waitThenStart()
  {
    final boolean gone = m_oldPid == 0 || !new File("/proc/" + m_oldPid).exists();
    if (!gone && System.currentTimeMillis() < m_deadline)
    {
      m_handler.postDelayed(this::waitThenStart, POLL_MS);
      return;
    }
    if (!gone)
    {
      Log.w(TAG, "process " + m_oldPid + " still there after " + WAIT_MS + " ms -- ended");
      Process.killProcess(m_oldPid);
    }
    Intent launch = getPackageManager().getLaunchIntentForPackage(getPackageName());
    if (launch != null)
    {
      launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
      startActivity(launch);
    }
    else
      Log.w(TAG, "no launcher activity -- BeeBEEP is to be opened by hand");
    finish();
    Process.killProcess(Process.myPid()); // the ":restart" process has nothing more to do
  }
}
