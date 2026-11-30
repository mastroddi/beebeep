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
import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Person;
import android.content.Context;
import android.content.Intent;
import android.graphics.drawable.Icon;
import android.net.Uri;
import android.os.Build;
import android.service.notification.StatusBarNotification;
import android.util.Log;

/**
 * BeeBEEP's chat notifications in Android's shade, drawn as C++
 * (AndroidNotificationShade, for AndroidNotifier) says: one notification
 * per chat with its unread lines (MessagingStyle), a summary that bundles
 * them, a few loose notices (a plugin's, a reaction, a ring). C++ decides
 * what shows and passes every word already translated; nothing here
 * chooses.
 *
 * Four channels: "Private chats" and "Groups" at high importance with the
 * system's sound, "Other" at default, "Incoming calls" at high and silent
 * (BeeBEEP's own ring sounds). The foreground service's two channels are
 * BeeForegroundService's.
 *
 * A tap opens BeeActivity itself with the chat and the message as extras:
 * **deliberately no trampoline** (a receiver or a service that starts the
 * activity), forbidden from a notification since Android 12. "Mark as
 * read" goes to BeeNotificationReceiver, which opens nothing. Both reach
 * C++ through this class's native methods, once C++ said it is ready
 * (flushPendingTap()); a tap that arrives before -- BeeBEEP started by it
 * -- waits here until then.
 */
public class BeeNotifications
{
  private static final String TAG = "BeeNotifications";
  private static final String PRIVATE_CHANNEL_ID = "private_chats";
  private static final String GROUP_CHANNEL_ID = "groups";
  private static final String OTHER_CHANNEL_ID = "other";
  private static final String CALL_CHANNEL_ID = "incoming_calls";
  private static final String GROUP_KEY = "net.beebeep.beebeep.CHATS";
  private static final int CHAT_ID = 1; // with the chat's id as its tag
  private static final int NOTICE_ID = 2; // with the notice's uuid as its tag
  private static final int SUMMARY_ID = 3;
  private static final int PERMISSION_REQUEST_CODE = 6476; // Qt's own requests use theirs; this answer is read through areEnabled()
  public static final String ACTION_OPEN = "net.beebeep.beebeep.action.OPEN_NOTIFICATION";
  public static final String ACTION_MARK_AS_READ = "net.beebeep.beebeep.action.MARK_AS_READ";
  public static final String EXTRA_CHAT_ID = "net.beebeep.beebeep.extra.CHAT_ID";
  public static final String EXTRA_MESSAGE_UUID = "net.beebeep.beebeep.extra.MESSAGE_UUID";

  private static final Object s_lock = new Object();
  private static boolean s_ready; // guarded by s_lock: C++ takes taps and presses
  private static boolean s_tapPending; // guarded by s_lock
  private static long s_pendingChatId; // guarded by s_lock
  private static String s_pendingMessageUuid; // guarded by s_lock

  // The words set up from C++, already translated.
  private static String s_selfName = "";
  private static String s_publicText = "";
  private static String s_markAsReadText = "";

  /** A notification was tapped, to C++ (registered by AndroidNotificationShade); called under s_lock, so in order. */
  private static native void nativeTapped(long chatId, String messageUuid);
  /** A chat's "Mark as read" was pressed, to C++ (registered by AndroidNotificationShade). */
  private static native void nativeMarkAsRead(long chatId);

  /**
   * Creates the four channels with their translated names (a second call
   * only renames them: the person's own choices stay) and keeps the other
   * words: the local user's name for MessagingStyle, what a locked screen
   * shows in place of the messages, the "Mark as read" button.
   */
  public static void setUp(Context context, String privateChatsName, String groupsName, String otherName, String callsName,
                           String selfName, String publicText, String markAsReadText)
  {
    s_selfName = selfName;
    s_publicText = publicText;
    s_markAsReadText = markAsReadText;
    NotificationManager manager = context.getSystemService(NotificationManager.class);
    manager.createNotificationChannel(new NotificationChannel(PRIVATE_CHANNEL_ID, privateChatsName, NotificationManager.IMPORTANCE_HIGH));
    manager.createNotificationChannel(new NotificationChannel(GROUP_CHANNEL_ID, groupsName, NotificationManager.IMPORTANCE_HIGH));
    manager.createNotificationChannel(new NotificationChannel(OTHER_CHANNEL_ID, otherName, NotificationManager.IMPORTANCE_DEFAULT));
    NotificationChannel calls = new NotificationChannel(CALL_CHANNEL_ID, callsName, NotificationManager.IMPORTANCE_HIGH);
    calls.setSound(null, null);
    calls.enableVibration(false);
    manager.createNotificationChannel(calls);
  }

  /**
   * Shows, or replaces, a chat's one notification: its lines oldest first
   * (senders, texts and times side by side), the newest giving the time and
   * the message a tap opens. number: the chat's unread messages, which a
   * launcher's badge sums (left at 0 a notification counts as 1). silent:
   * shown or replaced without a sound or a heads-up of its own.
   */
  public static void postChat(Context context, long chatId, String conversationTitle, boolean isGroup, String[] senders, String[] texts,
                              long[] sentAtMsecs, String newestMessageUuid, int number, boolean silent)
  {
    Notification.MessagingStyle style = new Notification.MessagingStyle(new Person.Builder().setName(s_selfName).build());
    style.setGroupConversation(isGroup);
    if (isGroup)
      style.setConversationTitle(conversationTitle);
    for (int i = 0; i < texts.length; ++i)
      style.addMessage(new Notification.MessagingStyle.Message(texts[i], sentAtMsecs[i], new Person.Builder().setName(senders[i]).build()));

    String channelId = isGroup ? GROUP_CHANNEL_ID : PRIVATE_CHANNEL_ID;
    PendingIntent markAsRead = PendingIntent.getBroadcast(context, 0,
      new Intent(context, BeeNotificationReceiver.class)
        .setAction(ACTION_MARK_AS_READ)
        .setData(Uri.parse("beebeep-notification:chat/" + chatId))
        .putExtra(EXTRA_CHAT_ID, chatId),
      PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    Notification.Builder builder = new Notification.Builder(context, channelId)
      .setSmallIcon(smallIcon(context))
      .setStyle(style)
      .setContentIntent(open(context, "chat/" + chatId, chatId, newestMessageUuid))
      .setAutoCancel(true)
      .setCategory(Notification.CATEGORY_MESSAGE)
      .setNumber(number)
      .setGroup(GROUP_KEY)
      .setWhen(sentAtMsecs.length > 0 ? sentAtMsecs[sentAtMsecs.length - 1] : System.currentTimeMillis())
      .setShowWhen(true)
      .setVisibility(Notification.VISIBILITY_PRIVATE)
      .setPublicVersion(publicVersion(context, channelId))
      .addAction(new Notification.Action.Builder(Icon.createWithResource(context, android.R.drawable.ic_menu_view), s_markAsReadText, markAsRead)
                   .setSemanticAction(Notification.Action.SEMANTIC_ACTION_MARK_AS_READ)
                   .build());
    if (silent) // a child that leaves the alert to its summary, which never alerts: AndroidX's own setSilent()
      builder.setGroupAlertBehavior(Notification.GROUP_ALERT_SUMMARY).setOnlyAlertOnce(true);
    notify(context, Long.toString(chatId), CHAT_ID, builder.build());
  }

  /** Takes back a chat's notification. */
  public static void cancelChat(Context context, long chatId)
  {
    context.getSystemService(NotificationManager.class).cancel(Long.toString(chatId), CHAT_ID);
  }

  /** Shows, or replaces, the summary that bundles the chats' notifications: never a sound of its own, the chats alert. */
  public static void postSummary(Context context, String text)
  {
    Notification summary = new Notification.Builder(context, PRIVATE_CHANNEL_ID)
      .setSmallIcon(smallIcon(context))
      .setContentText(text)
      .setStyle(new Notification.InboxStyle().setSummaryText(text))
      .setContentIntent(open(context, "summary", 0, ""))
      .setAutoCancel(true)
      .setCategory(Notification.CATEGORY_MESSAGE)
      .setGroup(GROUP_KEY)
      .setGroupSummary(true)
      .setNumber(0) // the chats carry the counts: the summary adds none
      .setGroupAlertBehavior(Notification.GROUP_ALERT_CHILDREN)
      .setVisibility(Notification.VISIBILITY_PRIVATE)
      .setPublicVersion(publicVersion(context, PRIVATE_CHANNEL_ID))
      .build();
    notify(context, null, SUMMARY_ID, summary);
  }

  /** Takes back the summary. */
  public static void cancelSummary(Context context)
  {
    context.getSystemService(NotificationManager.class).cancel(SUMMARY_ID);
  }

  /** Shows a notification that is not a chat's; a ring goes on the silent calls' channel. chatId 0: of no chat. */
  public static void postNotice(Context context, String noticeId, String title, String text, long chatId, boolean isRing)
  {
    String channelId = isRing ? CALL_CHANNEL_ID : OTHER_CHANNEL_ID;
    Notification notice = new Notification.Builder(context, channelId)
      .setSmallIcon(smallIcon(context))
      .setContentTitle(title)
      .setContentText(text)
      .setContentIntent(open(context, "notice/" + noticeId, chatId, noticeId))
      .setAutoCancel(true)
      .setCategory(isRing ? Notification.CATEGORY_CALL : Notification.CATEGORY_SOCIAL)
      .setVisibility(Notification.VISIBILITY_PRIVATE)
      .setPublicVersion(publicVersion(context, channelId))
      .build();
    notify(context, noticeId, NOTICE_ID, notice);
  }

  /** Takes back a notice. */
  public static void cancelNotice(Context context, String noticeId)
  {
    context.getSystemService(NotificationManager.class).cancel(noticeId, NOTICE_ID);
  }

  /** Takes back the chats, the summary and the notices: never the foreground service's notification, its service owns it. */
  public static void cancelAll(Context context)
  {
    NotificationManager manager = context.getSystemService(NotificationManager.class);
    for (StatusBarNotification shown : manager.getActiveNotifications())
    {
      if (shown.getId() == CHAT_ID || shown.getId() == NOTICE_ID || shown.getId() == SUMMARY_ID)
        manager.cancel(shown.getTag(), shown.getId());
    }
  }

  /** Whether BeeBEEP may show notifications now: the permission (Android 13 and later) and the person's own switch for it. */
  public static boolean areEnabled(Context context)
  {
    return context.getSystemService(NotificationManager.class).areNotificationsEnabled();
  }

  /**
   * Asks the person to allow notifications (Android 13 and later; below,
   * they are allowed from the install). The answer is not awaited: C++
   * reads areEnabled() when BeeBEEP is active again.
   */
  public static void requestPermission(Context context)
  {
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU)
      return;
    if (!(context instanceof Activity))
    {
      Log.w(TAG, "notifications not asked: no activity to ask from");
      return;
    }
    ((Activity) context).requestPermissions(new String[] { Manifest.permission.POST_NOTIFICATIONS }, PERMISSION_REQUEST_CODE);
  }

  /** C++ takes taps and presses from now on: a tap that started BeeBEEP is handed over now. */
  public static void flushPendingTap()
  {
    synchronized (s_lock)
    {
      s_ready = true;
      if (!s_tapPending)
        return;
      s_tapPending = false;
      Log.i(TAG, "a tap that started BeeBEEP handed over now: chat " + s_pendingChatId);
      nativeTapped(s_pendingChatId, s_pendingMessageUuid);
      s_pendingMessageUuid = null;
    }
  }

  /** A notification's tap, from BeeActivity: to C++, or kept until it is ready. */
  static void deliverTap(long chatId, String messageUuid)
  {
    synchronized (s_lock)
    {
      if (s_ready)
      {
        Log.i(TAG, "a tap handed over: chat " + chatId);
        nativeTapped(chatId, messageUuid);
        return;
      }
      Log.i(TAG, "a tap kept until BeeBEEP is ready: chat " + chatId);
      s_tapPending = true; // only the newest: one chat opens
      s_pendingChatId = chatId;
      s_pendingMessageUuid = messageUuid;
    }
  }

  /** A chat's "Mark as read", from BeeNotificationReceiver: to C++, or nothing when BeeBEEP is not running. */
  static void deliverMarkAsRead(long chatId)
  {
    synchronized (s_lock)
    {
      if (s_ready)
        nativeMarkAsRead(chatId);
      else
        Log.w(TAG, "\"Mark as read\" with no BeeBEEP running: the chat stays unread");
    }
  }

  /**
   * Opens BeeActivity itself on chatId at messageUuid. Its existing window
   * receives it in onNewIntent(): **deliberately CLEAR_TOP**, so a system
   * screen opened over BeeBEEP (a file picker) closes rather than a second
   * BeeBEEP window opening above it. key tells the PendingIntents apart:
   * two that differ only in their extras would be one.
   */
  private static PendingIntent open(Context context, String key, long chatId, String messageUuid)
  {
    Intent intent = new Intent(context, BeeActivity.class)
      .setAction(ACTION_OPEN)
      .setData(Uri.parse("beebeep-notification:" + key))
      .putExtra(EXTRA_CHAT_ID, chatId)
      .putExtra(EXTRA_MESSAGE_UUID, messageUuid)
      .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
    return PendingIntent.getActivity(context, 0, intent, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
  }

  /** What a locked screen shows when the system hides sensitive content: BeeBEEP and "New messages", no name, no text. */
  private static Notification publicVersion(Context context, String channelId)
  {
    return new Notification.Builder(context, channelId)
      .setSmallIcon(smallIcon(context))
      .setContentTitle(context.getApplicationInfo().loadLabel(context.getPackageManager()))
      .setContentText(s_publicText)
      .build();
  }

  /** Posts it, or says why not: the permission refused shows nothing and throws nothing. */
  private static void notify(Context context, String tag, int id, Notification notification)
  {
    NotificationManager manager = context.getSystemService(NotificationManager.class);
    if (!manager.areNotificationsEnabled())
      Log.w(TAG, "not shown: notifications are off for BeeBEEP");
    manager.notify(tag, id, notification);
  }

  /** The bee in one tint (the launcher's monochrome layer), the system's own icon if it is missing. */
  private static Icon smallIcon(Context context)
  {
    int id = context.getResources().getIdentifier("ic_launcher_monochrome", "mipmap", context.getPackageName());
    return Icon.createWithResource(context, id != 0 ? id : context.getApplicationInfo().icon);
  }
}
