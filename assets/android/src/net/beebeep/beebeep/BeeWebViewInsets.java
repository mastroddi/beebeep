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
import android.graphics.Insets;
import android.graphics.Rect;
import android.os.Build;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.webkit.WebView;

import java.util.WeakHashMap;

/**
 * A web view is given only the part of the window's insets it really
 * overlaps, so a page's env(safe-area-inset-*) is the system bars, the
 * cutout or the keyboard over the page itself, and 0 where the view stops
 * short of them.
 *
 * Deliberately clipped here, in the view's own listener: Android hands
 * every child the window's insets wherever the child sits, and the system
 * WebView turns what it is given into env(). A game's view sits under
 * BeeBEEP's header and above its notice band, touching neither bar, yet
 * its page was told 36 px at the top and 48 px at the bottom (the status
 * bar and a 3-button navigation bar) and padded itself by both. Qt's own
 * web view does nothing with insets, so the views are found in the
 * window's tree after each layout, and told again whenever one moves or
 * is resized.
 *
 * Since Android 11 (WindowInsets.Builder); below, the view keeps the
 * window's insets as before.
 */
final class BeeWebViewInsets
{
  private static final String TAG = "BeeWebViewInsets";
  /** Each web view followed, and where it was in the window when last told; weak, so a closed game's view goes. */
  private static final WeakHashMap<WebView, Rect> s_places = new WeakHashMap<>();

  private BeeWebViewInsets()
  {
  }

  /** Follows every web view of the activity's window from now on; once, from BeeActivity.onCreate(). */
  static void install(Activity activity)
  {
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R)
      return;
    final View root = activity.getWindow().getDecorView();
    root.getViewTreeObserver().addOnGlobalLayoutListener(() -> follow(root));
  }

  private static void follow(View view)
  {
    if (view instanceof WebView)
    {
      followWebView((WebView) view);
      return;
    }
    if (view instanceof ViewGroup)
    {
      ViewGroup group = (ViewGroup) view;
      for (int i = 0; i < group.getChildCount(); ++i)
        follow(group.getChildAt(i));
    }
  }

  private static void followWebView(WebView web_view)
  {
    Rect place = placeInWindow(web_view);
    Rect told = s_places.get(web_view);
    if (told == null)
      web_view.setOnApplyWindowInsetsListener((view, insets) -> view.onApplyWindowInsets(overlapOnly(view, insets)));
    else if (told.equals(place))
      return;
    s_places.put(web_view, place);
    web_view.requestApplyInsets();
  }

  private static Rect placeInWindow(View view)
  {
    int[] origin = new int[2];
    view.getLocationInWindow(origin);
    return new Rect(origin[0], origin[1], origin[0] + view.getWidth(), origin[1] + view.getHeight());
  }

  /** insets less what lies outside view: each side's inset minus the distance from the window's edge to the view's, at least 0. */
  private static WindowInsets overlapOnly(View view, WindowInsets insets)
  {
    View root = view.getRootView();
    Rect place = placeInWindow(view);
    // A view partly past an edge (sliding in) reaches that whole edge: its gap is 0, never negative.
    int left_gap = Math.max(0, place.left);
    int top_gap = Math.max(0, place.top);
    int right_gap = Math.max(0, root.getWidth() - place.right);
    int bottom_gap = Math.max(0, root.getHeight() - place.bottom);
    int[] types = { WindowInsets.Type.statusBars(), WindowInsets.Type.navigationBars(), WindowInsets.Type.captionBar(),
                    WindowInsets.Type.displayCutout(), WindowInsets.Type.ime(), WindowInsets.Type.systemGestures(),
                    WindowInsets.Type.mandatorySystemGestures(), WindowInsets.Type.tappableElement() };
    WindowInsets.Builder builder = new WindowInsets.Builder(insets);
    for (int type : types)
    {
      Insets whole = insets.getInsets(type);
      builder.setInsets(type, Insets.of(Math.max(0, whole.left - left_gap), Math.max(0, whole.top - top_gap),
                                        Math.max(0, whole.right - right_gap), Math.max(0, whole.bottom - bottom_gap)));
    }
    if (!insets.getInsets(WindowInsets.Type.displayCutout()).equals(Insets.NONE))
    {
      Insets cutout = builder.build().getInsets(WindowInsets.Type.displayCutout());
      if (cutout.equals(Insets.NONE))
        builder.setDisplayCutout(null); // a cutout the view does not reach is not the page's
    }
    WindowInsets clipped = builder.build();
    Log.d(TAG, "web view at " + place.toShortString() + " in " + root.getWidth() + "x" + root.getHeight() + ": bars "
               + insets.getInsets(WindowInsets.Type.systemBars()) + " -> " + clipped.getInsets(WindowInsets.Type.systemBars()));
    return clipped;
  }
}
