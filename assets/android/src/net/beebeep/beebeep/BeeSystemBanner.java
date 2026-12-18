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
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.os.Handler;
import android.os.Looper;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.animation.DecelerateInterpolator;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.ImageButton;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;

/**
 * SystemBanner's drawing on Android: a card under the status bar, over
 * every view of the activity -- a Mini App's web view too, which is above
 * the whole Qt scene. The application's icon, the text, the button if any,
 * and a cross.
 *
 * Deliberately a view of the activity's window and never a window of its
 * own: that would want the permission to draw over other apps. C++ keeps
 * the time and the words; here only the views, on Android's main thread.
 */
final class BeeSystemBanner
{
  private static final int TAPPED_CLOSE = 0;
  private static final int TAPPED_TEXT = 1;
  private static final int TAPPED_ACTION = 2;
  private static final int MAXIMUM_LINES = 4;
  private static final int MAXIMUM_WIDTH_DP = 480;

  private static final Handler s_mainThread = new Handler(Looper.getMainLooper());
  private static View s_card = null; // on the main thread only

  private BeeSystemBanner()
  {
  }

  private static native void nativeTapped(int what);

  /** From C++, on Qt's thread. An empty actionText: no button. */
  static void show(Context context, String text, String actionText, String closeName, int background, int ink)
  {
    if (context instanceof Activity)
      s_mainThread.post(() -> showNow((Activity) context, text, actionText, closeName, background, ink));
  }

  static void hide()
  {
    s_mainThread.post(BeeSystemBanner::removeNow);
  }

  private static void removeNow()
  {
    if (s_card != null && s_card.getParent() instanceof ViewGroup)
      ((ViewGroup) s_card.getParent()).removeView(s_card);
    s_card = null;
  }

  private static int dp(Context context, float value)
  {
    return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value, context.getResources().getDisplayMetrics()));
  }

  private static void showNow(Activity activity, String text, String actionText, String closeName, int background, int ink)
  {
    removeNow();
    if (activity.isFinishing())
      return;
    ViewGroup window = (ViewGroup) activity.getWindow().getDecorView();
    int margin = dp(activity, 8);
    int padding = dp(activity, 12);
    int touch = dp(activity, 48);
    ColorStateList ripple = ColorStateList.valueOf((ink & 0x00FFFFFF) | 0x33000000);

    LinearLayout card = new LinearLayout(activity);
    card.setGravity(Gravity.CENTER_VERTICAL);
    card.setPadding(padding, dp(activity, 6), dp(activity, 2), dp(activity, 6));
    GradientDrawable shape = new GradientDrawable();
    shape.setColor(background);
    shape.setCornerRadius(dp(activity, 16));
    card.setBackground(shape);
    card.setElevation(dp(activity, 8));
    card.setClickable(true); // a tap beside the words never reaches the page under it

    ImageView icon = new ImageView(activity);
    icon.setImageDrawable(activity.getApplicationInfo().loadIcon(activity.getPackageManager()));
    icon.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
    card.addView(icon, new LinearLayout.LayoutParams(dp(activity, 32), dp(activity, 32)));

    LinearLayout words = new LinearLayout(activity);
    words.setOrientation(LinearLayout.VERTICAL);
    LinearLayout.LayoutParams words_place = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1);
    words_place.setMarginStart(padding);
    card.addView(words, words_place);

    TextView label = new TextView(activity);
    label.setText(text);
    label.setTextColor(ink);
    label.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16); // sp: the person's own text size
    label.setMaxLines(MAXIMUM_LINES);
    label.setEllipsize(TextUtils.TruncateAt.END);
    label.setPadding(0, dp(activity, 6), 0, dp(activity, 6));
    label.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE); // said, the focus left where it is
    label.setOnClickListener(view -> nativeTapped(TAPPED_TEXT));
    words.addView(label);

    if (!actionText.isEmpty())
    {
      Button action = new Button(activity);
      action.setText(actionText);
      action.setAllCaps(false);
      action.setTextColor(ink);
      action.setTypeface(Typeface.DEFAULT_BOLD);
      action.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
      action.setMinHeight(touch);
      action.setPadding(0, 0, padding, 0);
      action.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
      action.setBackground(new RippleDrawable(ripple, null, null));
      action.setOnClickListener(view -> nativeTapped(TAPPED_ACTION));
      words.addView(action, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));
    }

    ImageButton close = new ImageButton(activity);
    close.setImageResource(R.drawable.ic_banner_close);
    close.setImageTintList(ColorStateList.valueOf(ink));
    close.setBackground(new RippleDrawable(ripple, null, null));
    close.setContentDescription(closeName);
    close.setOnClickListener(view -> nativeTapped(TAPPED_CLOSE));
    card.addView(close, new LinearLayout.LayoutParams(touch, touch));

    WindowInsets insets = window.getRootWindowInsets();
    int top = insets != null ? insets.getSystemWindowInsetTop() : 0;
    int left = insets != null ? insets.getSystemWindowInsetLeft() : 0;
    int right = insets != null ? insets.getSystemWindowInsetRight() : 0;
    int width = Math.min(window.getWidth() - left - right - 2 * margin, dp(activity, MAXIMUM_WIDTH_DP));
    FrameLayout.LayoutParams place = new FrameLayout.LayoutParams(width, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.CENTER_HORIZONTAL);
    place.topMargin = top + margin;
    window.addView(card, place); // last, so drawn over Qt's views and the web view
    s_card = card;

    card.setTranslationY(-(top + margin + 2 * touch));
    card.animate().translationY(0).setDuration(250).setInterpolator(new DecelerateInterpolator()); // no time at all where animations are off
  }
}
