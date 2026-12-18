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
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.util.Log;

import androidx.core.content.FileProvider;

import java.io.File;

/**
 * "Share..." for C++'s AndroidSystemShare: Android's Sharesheet opened on
 * one file, Quick Share, a mail or another app among its targets.
 *
 * The file goes out as a content URI of the app's file provider, the
 * authority Qt's own "Open" asks for (AndroidManifest.xml, its paths in
 * res/xml/beebeep_provider_paths.xml): another app cannot read a path
 * inside BeeBEEP's folders, only a URI it was granted. The grant rides on
 * the intent's ClipData too, which is what reaches the app chosen in the
 * chooser (the extra alone reaches the chooser only), and gives the
 * Sharesheet its preview. A file the person chose with Android's picker and
 * sent is a content URI already: shared as it is, the read permission kept
 * at the choice passed on.
 */
public final class BeeShare
{
  private static final String TAG = "BeeBEEP";

  private BeeShare() {}

  /**
   * From C++, on Qt's thread: opens the chooser on path, of type mimeType.
   * An empty string once it is started, else why not, in English for the
   * log. Starting an activity needs no particular thread, as Qt's own
   * "Open" does it from Qt's.
   */
  static String share(Context context, String path, String mimeType)
  {
    if (context == null)
      return "no context to share from";
    final boolean isContentUri = path.startsWith("content://");
    final File file = new File(path);
    final Uri uri;
    try
    {
      uri = isContentUri ? Uri.parse(path) : FileProvider.getUriForFile(context, context.getPackageName() + ".qtprovider", file);
    }
    catch (IllegalArgumentException e)
    {
      // A folder the provider does not serve.
      Log.w(TAG, "BeeShare: no content URI for " + path + ": " + e.getMessage());
      return "outside the provider's folders: " + e.getMessage();
    }
    final Intent send = new Intent(Intent.ACTION_SEND);
    send.setType(mimeType);
    send.putExtra(Intent.EXTRA_STREAM, uri);
    send.setClipData(ClipData.newUri(context.getContentResolver(), isContentUri ? null : file.getName(), uri));
    send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
    // Deliberately no title: Android 10's Sharesheet and later show none.
    final Intent chooser = Intent.createChooser(send, null);
    if (!(context instanceof Activity))
      chooser.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
    try
    {
      context.startActivity(chooser);
    }
    catch (ActivityNotFoundException | SecurityException e)
    {
      Log.w(TAG, "BeeShare: chooser not started for " + path + ": " + e.getMessage());
      return "chooser not started: " + e.getMessage();
    }
    return "";
  }
}
