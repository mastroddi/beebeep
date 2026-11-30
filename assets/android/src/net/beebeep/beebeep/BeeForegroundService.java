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

import android.Manifest;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Person;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.graphics.drawable.Icon;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.util.Log;

/**
 * BeeBEEP's one foreground service: it keeps the process and its network
 * while BeeBEEP is not in front (another app, the screen off, Doze) --
 * "Run in the background" -- and the microphone too while a session that
 * needs it runs. Shown, changed and stopped from C++
 * (AndroidForegroundService), which decides when and with which notice
 * and passes every word already translated: nothing here chooses or knows
 * what runs.
 *
 * Two notices: BeeBEEP's own (type connectedDevice, a plain ongoing
 * notification with a Quit action) and a session's (connectedDevice and
 * microphone, a CallStyle notification from API 31 with the system's own
 * Hang up, a plain one with a Hang up action below). A press on either
 * button goes back to C++ through nativeQuit() or nativeHangUp().
 *
 * **Sticky, and it says so when it comes back alone**: should the system
 * end BeeBEEP's process while the service runs (memory, a maker's battery
 * saver, a crash), it restarts the service, which only posts the words
 * C++ left with the last notice ("BeeBEEP closed - tap to open it again",
 * the tap opening BeeBEEP) and stops: Qt starts only from BeeActivity, and
 * nothing may open it from the background. Before, the person was left
 * unreachable with nothing said.
 *
 * Deliberately started only while BeeBEEP is in front: a foreground
 * service started from the background is refused. Once it runs, a new
 * notice goes straight to the running service, never through
 * startForegroundService(), so it changes from the background too.
 *
 * **Deliberately started with startService(), not
 * startForegroundService()**, whenever the system allows it (BeeBEEP in
 * front): after startForegroundService() the service must reach
 * startForeground() within seconds, and a refusal there is fatal -- the
 * system ends the process (ForegroundServiceDidNotStartInTimeException)
 * whatever the service does next. Started with startService(), a refused
 * startForeground() is only an exception caught in present(): the service
 * stops, BeeBEEP keeps running without it, and show()'s caller tries again
 * next time in front. startForegroundService() remains only for a start
 * the system refuses to startService() (BeeBEEP no longer in front), and
 * only once missingPrerequisite() finds nothing missing.
 */
public class BeeForegroundService extends Service
{
  private static final String TAG = "BeeForegroundService";
  private static final String SESSION_CHANNEL_ID = "sessions";
  private static final String RUNNING_CHANNEL_ID = "running";
  private static final int NOTIFICATION_ID = 6475;
  private static final int STOPPED_NOTIFICATION_ID = 6474;
  private static final String PREFERENCES = "BeeForegroundService";
  private static final String PREFERENCE_STOPPED_TEXT = "stoppedText";
  private static final String PREFERENCE_RUNNING_CHANNEL_NAME = "runningChannelName";
  private static final String ACTION_SHOW = "net.beebeep.beebeep.action.SESSION_SHOW";
  private static final String ACTION_HANG_UP = "net.beebeep.beebeep.action.SESSION_HANG_UP";
  private static final String ACTION_QUIT = "net.beebeep.beebeep.action.QUIT";
  private static final String EXTRA_WITH_MICROPHONE = "withMicrophone";
  private static final String EXTRA_TITLE = "title";
  private static final String EXTRA_TEXT = "text";
  private static final String EXTRA_ACTION_TEXT = "actionText";
  private static final String EXTRA_CHANNEL_NAME = "channelName";
  private static final String EXTRA_STARTED_AT = "startedAt";
  private static final String EXTRA_STOPPED_TEXT = "stoppedText";

  /** The service running now, on the main thread; null when none. */
  private static volatile BeeForegroundService sRunning = null;

  /** Whether a startForeground() of this service succeeded: a later refusal leaves the notice shown before. */
  private boolean mForeground = false;

  /** The notification's Hang up, to C++ (registered by AndroidForegroundService). */
  private static native void nativeHangUp();
  /** The notification's Quit, to C++ (registered by AndroidForegroundService). */
  private static native void nativeQuit();

  /**
   * Starts the service with this notice, or shows it on the one running.
   * False when the system refuses it: no microphone permission for a
   * notice with the microphone (that service needs it granted), or
   * BeeBEEP in the background for a start.
   */
  public static boolean show(Context context, boolean withMicrophone, String title, String text, String actionText, String channelName,
                             long startedAtMsecs, String stoppedText)
  {
    if (withMicrophone && context.checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED)
    {
      Log.w(TAG, "not shown: the microphone permission is not granted");
      return false;
    }
    final Intent intent = new Intent(context, BeeForegroundService.class)
      .setAction(ACTION_SHOW)
      .putExtra(EXTRA_WITH_MICROPHONE, withMicrophone)
      .putExtra(EXTRA_TITLE, title)
      .putExtra(EXTRA_TEXT, text)
      .putExtra(EXTRA_ACTION_TEXT, actionText)
      .putExtra(EXTRA_CHANNEL_NAME, channelName)
      .putExtra(EXTRA_STARTED_AT, startedAtMsecs)
      .putExtra(EXTRA_STOPPED_TEXT, stoppedText);
    if (sRunning != null)
    {
      new Handler(Looper.getMainLooper()).post(() -> {
        BeeForegroundService running = sRunning;
        if (running != null)
          running.present(intent);
      });
      return true;
    }
    try
    {
      context.startService(intent); // a refusal inside it is caught, never fatal
      return true;
    }
    catch (IllegalStateException e) // BeeBEEP not in front: only startForegroundService() may start it
    {
      Log.w(TAG, "startService() refused in the background -- trying startForegroundService()", e);
    }
    final String missing = missingPrerequisite(context, withMicrophone);
    if (missing != null)
    {
      Log.w(TAG, "not started: " + missing + " -- a refusal after startForegroundService() would end the process");
      return false;
    }
    try
    {
      context.startForegroundService(intent);
      return true;
    }
    catch (RuntimeException e) // ForegroundServiceStartNotAllowedException (API 31+), SecurityException
    {
      Log.w(TAG, "not started", e);
      return false;
    }
  }

  /**
   * What the system would refuse at startForeground(), checked before a
   * startForegroundService() makes that refusal fatal; null when nothing
   * is missing.
   *
   * The connectedDevice type's own prerequisite always holds: the manifest
   * declares CHANGE_WIFI_STATE and CHANGE_WIFI_MULTICAST_STATE, either of
   * which satisfies it whatever runtime permission is granted (a phone with
   * every runtime permission revoked still starts it). What can still be
   * missing is the service permission itself, its type's or the
   * microphone's for a session, which a phone in a broken permission state
   * has shown denied. **Deliberately not the start_foreground app-op**: set
   * to ignore, the system does not throw, it leaves the service out of the
   * foreground, which ends nothing.
   */
  private static String missingPrerequisite(Context context, boolean withMicrophone)
  {
    if (context.checkSelfPermission(Manifest.permission.FOREGROUND_SERVICE) != PackageManager.PERMISSION_GRANTED)
      return "FOREGROUND_SERVICE is not granted";
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE
        && context.checkSelfPermission(Manifest.permission.FOREGROUND_SERVICE_CONNECTED_DEVICE) != PackageManager.PERMISSION_GRANTED)
      return "FOREGROUND_SERVICE_CONNECTED_DEVICE is not granted";
    if (withMicrophone && Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE
        && context.checkSelfPermission(Manifest.permission.FOREGROUND_SERVICE_MICROPHONE) != PackageManager.PERMISSION_GRANTED)
      return "FOREGROUND_SERVICE_MICROPHONE is not granted";
    return null;
  }

  /** Stops the service and withdraws its notification; nothing when none runs. */
  public static void stop(Context context)
  {
    context.stopService(new Intent(context, BeeForegroundService.class));
  }

  /** Whether the service is up: BeeWake arms its wakes only then. */
  static boolean isRunning()
  {
    return sRunning != null;
  }

  @Override
  public void onCreate()
  {
    super.onCreate();
    sRunning = this;
    BeeWake.arm(this); // wakes while BeeBEEP runs in the background
  }

  @Override
  public void onDestroy()
  {
    sRunning = null;
    BeeWake.cancel(this);
    super.onDestroy();
  }

  @Override
  public int onStartCommand(Intent intent, int flags, int startId)
  {
    if (intent == null) // restarted by the system after its process died: BeeBEEP is gone with it
    {
      Log.w(TAG, "restarted after BeeBEEP's process died: says so and stops");
      postStopped();
      stopSelf();
      return START_NOT_STICKY;
    }
    if (ACTION_HANG_UP.equals(intent.getAction()) || ACTION_QUIT.equals(intent.getAction()))
    {
      try
      {
        if (ACTION_HANG_UP.equals(intent.getAction()))
          nativeHangUp(); // the session's end changes or stops this service
        else
          nativeQuit(); // BeeBEEP closing stops this service
      }
      catch (UnsatisfiedLinkError e)
      {
        Log.w(TAG, "a press with no BeeBEEP to tell", e);
        stopSelf();
      }
      return START_NOT_STICKY;
    }
    present(intent);
    return START_STICKY; // a death while it runs brings it back to say so
  }

  @Override
  public IBinder onBind(Intent intent)
  {
    return null;
  }

  /** The notice in the intent, on the main thread: its channel, its notification, its types. */
  private void present(Intent intent)
  {
    boolean withMicrophone = intent.getBooleanExtra(EXTRA_WITH_MICROPHONE, false);
    String channelId = withMicrophone ? SESSION_CHANNEL_ID : RUNNING_CHANNEL_ID;
    ensureChannel(channelId, intent.getStringExtra(EXTRA_CHANNEL_NAME));
    Notification notification = withMicrophone ? buildSessionNotification(intent) : buildRunningNotification(intent);
    keepStoppedWords(intent);
    try
    {
      if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q)
      {
        int types = ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE;
        if (withMicrophone)
          types |= ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE;
        startForeground(NOTIFICATION_ID, notification, types);
      }
      else
        startForeground(NOTIFICATION_ID, notification);
      mForeground = true;
    }
    catch (RuntimeException e) // the system refused the types (the microphone revoked meanwhile, or added from the background)
    {
      Log.w(TAG, "startForeground refused", e);
      if (!mForeground)
        stopSelf(); // never started: nothing to keep
    }
  }

  /** The words the restart after a death says, kept where a process with no Qt finds them; BeeBEEP running again withdraws that notice. */
  private void keepStoppedWords(Intent intent)
  {
    SharedPreferences.Editor editor = getSharedPreferences(PREFERENCES, Context.MODE_PRIVATE).edit();
    editor.putString(PREFERENCE_STOPPED_TEXT, intent.getStringExtra(EXTRA_STOPPED_TEXT));
    if (!intent.getBooleanExtra(EXTRA_WITH_MICROPHONE, false))
      editor.putString(PREFERENCE_RUNNING_CHANNEL_NAME, intent.getStringExtra(EXTRA_CHANNEL_NAME));
    editor.apply();
    getSystemService(NotificationManager.class).cancel(STOPPED_NOTIFICATION_ID);
  }

  /** After a death: BeeBEEP's channel, the kept words (English when none were kept), a tap that opens BeeBEEP. */
  private void postStopped()
  {
    SharedPreferences preferences = getSharedPreferences(PREFERENCES, Context.MODE_PRIVATE);
    String text = preferences.getString(PREFERENCE_STOPPED_TEXT, null);
    if (text == null || text.isEmpty())
      text = "BeeBEEP closed - tap to open it again";
    String channelName = preferences.getString(PREFERENCE_RUNNING_CHANNEL_NAME, null);
    ensureChannel(RUNNING_CHANNEL_ID, channelName == null || channelName.isEmpty() ? "BeeBEEP" : channelName);
    Notification notification = new Notification.Builder(this, RUNNING_CHANNEL_ID)
      .setSmallIcon(smallIcon())
      .setContentTitle(getApplicationInfo().loadLabel(getPackageManager()))
      .setContentText(text)
      .setContentIntent(openBeeBeep())
      .setAutoCancel(true)
      .build();
    getSystemService(NotificationManager.class).notify(STOPPED_NOTIFICATION_ID, notification);
  }

  /** Low importance: always there, never a sound or a heads-up -- what it says already runs. */
  private void ensureChannel(String channelId, String channelName)
  {
    NotificationManager manager = getSystemService(NotificationManager.class);
    NotificationChannel channel = new NotificationChannel(channelId, channelName, NotificationManager.IMPORTANCE_LOW);
    channel.setSound(null, null);
    channel.enableVibration(false);
    channel.setShowBadge(false);
    manager.createNotificationChannel(channel); // a second call only renames it: the user's own choices stay
  }

  /** BeeBEEP's own notice: its name, who is online, Quit. */
  private Notification buildRunningNotification(Intent intent)
  {
    PendingIntent quit = PendingIntent.getService(this, 2, new Intent(this, BeeForegroundService.class).setAction(ACTION_QUIT),
                                                  PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    return new Notification.Builder(this, RUNNING_CHANNEL_ID)
      .setSmallIcon(smallIcon())
      .setContentTitle(intent.getStringExtra(EXTRA_TITLE))
      .setContentText(intent.getStringExtra(EXTRA_TEXT))
      .setContentIntent(openBeeBeep())
      .setOngoing(true)
      .setCategory(Notification.CATEGORY_SERVICE)
      .setShowWhen(false)
      .addAction(new Notification.Action.Builder(Icon.createWithResource(this, android.R.drawable.ic_menu_close_clear_cancel),
                                                 intent.getStringExtra(EXTRA_ACTION_TEXT), quit).build())
      .build();
  }

  /** A session's notice: who, what runs, its timer, Hang up. */
  private Notification buildSessionNotification(Intent intent)
  {
    String title = intent.getStringExtra(EXTRA_TITLE);
    String text = intent.getStringExtra(EXTRA_TEXT);
    PendingIntent hangUp = PendingIntent.getService(this, 1, new Intent(this, BeeForegroundService.class).setAction(ACTION_HANG_UP),
                                                    PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    Notification.Builder builder = new Notification.Builder(this, SESSION_CHANNEL_ID)
      .setSmallIcon(smallIcon())
      .setContentText(text)
      .setContentIntent(openBeeBeep())
      .setOngoing(true)
      .setCategory(Notification.CATEGORY_CALL)
      .setVisibility(Notification.VISIBILITY_PUBLIC)
      .setWhen(intent.getLongExtra(EXTRA_STARTED_AT, System.currentTimeMillis()))
      .setShowWhen(true)
      .setUsesChronometer(true);
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
    {
      Person person = new Person.Builder().setName(title).setImportant(true).build();
      builder.setStyle(Notification.CallStyle.forOngoingCall(person, hangUp));
    }
    else
    {
      builder.setContentTitle(title)
        .addAction(new Notification.Action.Builder(Icon.createWithResource(this, android.R.drawable.ic_menu_close_clear_cancel),
                                                   intent.getStringExtra(EXTRA_ACTION_TEXT), hangUp).build());
    }
    return builder.build();
  }

  /** A tap on the notification brings BeeBEEP's window back where it was. */
  private PendingIntent openBeeBeep()
  {
    Intent open = getPackageManager().getLaunchIntentForPackage(getPackageName());
    if (open == null)
      open = new Intent();
    open.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED);
    return PendingIntent.getActivity(this, 0, open, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
  }

  /** The bee in one tint (the launcher's monochrome layer), the system's own icon if it is missing. */
  private Icon smallIcon()
  {
    int id = getResources().getIdentifier("ic_launcher_monochrome", "mipmap", getPackageName());
    return Icon.createWithResource(this, id != 0 ? id : getApplicationInfo().icon);
  }
}
