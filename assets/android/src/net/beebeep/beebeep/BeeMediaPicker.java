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
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.os.ext.SdkExtensions;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.ImageDecoder;
import android.media.MediaMetadataRetriever;
import android.net.Uri;
import android.os.Build;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.util.Log;
import android.util.Size;
import android.webkit.MimeTypeMap;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;

/**
 * The system's photo picker for C++'s AndroidMediaPickerBackend: photos
 * and videos, several at once, or one photo alone, and no permission
 * asked -- the app receives only what was picked.
 *
 * pick() opens, from BeeActivity, the first of: Android's own
 * ACTION_PICK_IMAGES (Android 13, or 11 and 12 with the SDK extension that
 * carries it), Google Play's backport of it, the documents' picker
 * (ACTION_OPEN_DOCUMENT) -- the order AndroidX's PickVisualMedia follows,
 * without its library. BeeActivity hands the answer to onResult(), which
 * copies each item on a thread of its own into C++'s folder, named by C++
 * (nativeFreePath()): a photo decoded by ImageDecoder, which turns it
 * upright, scaled to PHOTO_LONG_SIDE_PIXELS on its long side and written
 * as a JPEG, its metadata left behind; a video copied as it is, with a
 * small JPEG of a frame near its start. nativeFinished() then hands C++
 * the copies in the order picked, none for a cancel, and why some failed.
 */
public final class BeeMediaPicker
{
  /** BeeActivity's request code for the picker's answer. */
  static final int REQUEST_CODE = 0x4250;

  private static final String TAG = "BeeBEEP";
  // A photo's long side once scaled, and its JPEG quality: WhatsApp's own
  // "standard quality", as on iOS.
  private static final int PHOTO_LONG_SIDE_PIXELS = 1600;
  private static final int PHOTO_JPEG_QUALITY = 80;
  // A video's picture in the composer's strip.
  private static final int THUMBNAIL_LONG_SIDE_PIXELS = 300;
  private static final int THUMBNAIL_JPEG_QUALITY = 70;
  // Google Play's backport of the photo picker, for Android 9 and 10 (and 11
  // or 12 without the SDK extension): the names AndroidX uses for it.
  private static final String GMS_ACTION_PICK_IMAGES = "com.google.android.gms.provider.action.PICK_IMAGES";
  private static final String GMS_EXTRA_PICK_IMAGES_MAX = "com.google.android.gms.provider.extra.PICK_IMAGES_MAX";

  // The pick waiting for its answer; only Android's main thread touches them.
  private static boolean s_picking = false;
  private static String s_folder = "";
  private static boolean s_photosOnly = false;

  private BeeMediaPicker() {}

  private static native String nativeFreePath(String folder, String fileName);
  private static native void nativeFinished(String[] paths, String[] thumbnails, boolean[] videos, String error);

  /** From C++, on Qt's thread: opens the picker on Android's main thread; nativeFinished() follows, once. */
  static void pick(Context context, boolean photosOnly, int maxItems, String folder)
  {
    if (!(context instanceof Activity))
    {
      finishWith(new ArrayList<>(), "no activity to open the picker from");
      return;
    }
    final Activity activity = (Activity) context;
    activity.runOnUiThread(() ->
    {
      Intent intent = intentFor(activity, photosOnly, maxItems);
      s_picking = true;
      s_folder = folder;
      s_photosOnly = photosOnly;
      try
      {
        activity.startActivityForResult(intent, REQUEST_CODE);
      }
      catch (ActivityNotFoundException e)
      {
        s_picking = false;
        finishWith(new ArrayList<>(), "no picker: " + e.getMessage());
      }
    });
  }

  /** From BeeActivity.onActivityResult(), on Android's main thread: the copies are made on a thread of their own. */
  static void onResult(Context context, int resultCode, Intent data)
  {
    if (!s_picking)
      return;
    s_picking = false;
    final List<Uri> uris = new ArrayList<>();
    if (resultCode == Activity.RESULT_OK && data != null)
    {
      ClipData clip = data.getClipData();
      if (clip != null)
      {
        for (int index = 0; index < clip.getItemCount(); ++index)
          uris.add(clip.getItemAt(index).getUri());
      }
      else if (data.getData() != null)
        uris.add(data.getData());
    }
    if (uris.isEmpty())
    {
      finishWith(new ArrayList<>(), ""); // cancelled
      return;
    }
    final Context application = context.getApplicationContext();
    final String folder = s_folder;
    final boolean photosOnly = s_photosOnly;
    new Thread(() -> copyAll(application, uris, folder, photosOnly), "BeeMediaPicker").start();
  }

  /** Android's own picker: in Android 13, and in 11 and 12 through the SDK extension 2. */
  private static boolean hasSystemPhotoPicker()
  {
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU)
      return true;
    return Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && SdkExtensions.getExtensionVersion(Build.VERSION_CODES.R) >= 2;
  }

  private static Intent intentFor(Context context, boolean photosOnly, int maxItems)
  {
    if (hasSystemPhotoPicker())
    {
      Intent intent = new Intent(MediaStore.ACTION_PICK_IMAGES);
      if (photosOnly)
        intent.setType("image/*");
      if (maxItems > 1) // the picker refuses a limit of 1: one item is its default
        intent.putExtra(MediaStore.EXTRA_PICK_IMAGES_MAX, Math.min(maxItems, MediaStore.getPickImagesMaxLimit()));
      if (maxItems > 1 && Build.VERSION.SDK_INT >= Build.VERSION_CODES.VANILLA_ICE_CREAM)
        intent.putExtra(MediaStore.EXTRA_PICK_IMAGES_IN_ORDER, true);
      return intent;
    }
    Intent backport = new Intent(GMS_ACTION_PICK_IMAGES);
    if (backport.resolveActivity(context.getPackageManager()) != null)
    {
      if (photosOnly)
        backport.setType("image/*");
      if (maxItems > 1)
        backport.putExtra(GMS_EXTRA_PICK_IMAGES_MAX, maxItems);
      return backport;
    }
    Intent documents = new Intent(Intent.ACTION_OPEN_DOCUMENT);
    documents.addCategory(Intent.CATEGORY_OPENABLE);
    if (photosOnly)
      documents.setType("image/*");
    else
    {
      documents.setType("*/*");
      documents.putExtra(Intent.EXTRA_MIME_TYPES, new String[] { "image/*", "video/*" });
    }
    documents.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, maxItems > 1);
    return documents;
  }

  /** Each item into folder, in the order picked; then the answer to C++. */
  private static void copyAll(Context context, List<Uri> uris, String folder, boolean photosOnly)
  {
    ContentResolver resolver = context.getContentResolver();
    List<String[]> copies = new ArrayList<>(); // { path, thumbnail, "video" or "" }
    List<String> errors = new ArrayList<>();
    for (int index = 0; index < uris.size(); ++index)
    {
      Uri uri = uris.get(index);
      String type = resolver.getType(uri);
      boolean video = type != null && type.startsWith("video/");
      boolean photo = type != null && type.startsWith("image/");
      if (video && photosOnly)
        continue; // not offered: a picker that let one through is not an error
      if (!video && !photo)
      {
        errors.add("item " + index + " is neither a photo nor a video (" + type + ")");
        continue;
      }
      String baseName = baseNameOf(resolver, uri, video);
      try
      {
        if (video)
          copies.add(copyVideo(context, resolver, uri, type, baseName, folder));
        else
          copies.add(new String[] { writeScaledPhoto(resolver, uri, baseName, folder), "", "" });
      }
      catch (IOException | RuntimeException e)
      {
        errors.add((video ? "video " : "photo ") + index + " not copied: " + e.getMessage());
      }
    }
    finishWith(copies, String.join("; ", errors));
  }

  /** The photo at uri, upright and at most PHOTO_LONG_SIDE_PIXELS on its long side, as a JPEG in folder. */
  private static String writeScaledPhoto(ContentResolver resolver, Uri uri, String baseName, String folder) throws IOException
  {
    Bitmap bitmap = ImageDecoder.decodeBitmap(ImageDecoder.createSource(resolver, uri), (decoder, info, source) ->
    {
      decoder.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE);
      Size size = info.getSize();
      int longSide = Math.max(size.getWidth(), size.getHeight());
      if (longSide > PHOTO_LONG_SIDE_PIXELS)
      {
        decoder.setTargetSize(Math.max(1, size.getWidth() * PHOTO_LONG_SIDE_PIXELS / longSide),
                              Math.max(1, size.getHeight() * PHOTO_LONG_SIDE_PIXELS / longSide));
      }
    });
    if (bitmap.hasAlpha()) // a JPEG has none: what was transparent turns white, not black
    {
      Bitmap opaque = Bitmap.createBitmap(bitmap.getWidth(), bitmap.getHeight(), Bitmap.Config.ARGB_8888);
      Canvas canvas = new Canvas(opaque);
      canvas.drawColor(Color.WHITE);
      canvas.drawBitmap(bitmap, 0, 0, null);
      bitmap.recycle();
      bitmap = opaque;
    }
    String path = nativeFreePath(folder, baseName + ".jpg");
    try
    {
      writeJpeg(bitmap, path, PHOTO_JPEG_QUALITY);
    }
    finally
    {
      bitmap.recycle();
    }
    return path;
  }

  /** The video at uri copied as it is into folder, with a small picture of it: { path, thumbnail, "video" }. */
  private static String[] copyVideo(Context context, ContentResolver resolver, Uri uri, String type, String baseName, String folder)
    throws IOException
  {
    String extension = MimeTypeMap.getSingleton().getExtensionFromMimeType(type);
    String path = nativeFreePath(folder, baseName + "." + (extension != null && !extension.isEmpty() ? extension : "mp4"));
    try (InputStream in = resolver.openInputStream(uri); OutputStream out = new FileOutputStream(path))
    {
      if (in == null)
        throw new IOException("no stream");
      byte[] buffer = new byte[64 * 1024];
      for (int read; (read = in.read(buffer)) > 0; )
        out.write(buffer, 0, read);
    }
    catch (IOException e)
    {
      new File(path).delete();
      throw e;
    }
    String name = new File(path).getName();
    int dot = name.lastIndexOf('.');
    String thumbnail = nativeFreePath(folder, (dot > 0 ? name.substring(0, dot) : name) + "-thumbnail.jpg");
    if (!writeVideoThumbnail(path, thumbnail))
      thumbnail = "";
    return new String[] { path, thumbnail, "video" };
  }

  /** A frame near the start of the video at path, small, as a JPEG at thumbnail. */
  private static boolean writeVideoThumbnail(String path, String thumbnail)
  {
    MediaMetadataRetriever retriever = new MediaMetadataRetriever();
    try
    {
      retriever.setDataSource(path);
      Bitmap frame = retriever.getScaledFrameAtTime(0, MediaMetadataRetriever.OPTION_CLOSEST_SYNC, THUMBNAIL_LONG_SIDE_PIXELS,
                                                    THUMBNAIL_LONG_SIDE_PIXELS);
      if (frame == null)
        return false;
      writeJpeg(frame, thumbnail, THUMBNAIL_JPEG_QUALITY);
      frame.recycle();
      return true;
    }
    catch (IOException | RuntimeException e)
    {
      Log.w(TAG, "BeeMediaPicker: no picture of " + path + ": " + e.getMessage());
      new File(thumbnail).delete();
      return false;
    }
    finally
    {
      try
      {
        retriever.release();
      }
      catch (IOException e)
      {
        // nothing left to free
      }
    }
  }

  private static void writeJpeg(Bitmap bitmap, String path, int quality) throws IOException
  {
    try (OutputStream out = new FileOutputStream(path))
    {
      if (!bitmap.compress(Bitmap.CompressFormat.JPEG, quality, out))
        throw new IOException("not encoded");
    }
    catch (IOException e)
    {
      new File(path).delete();
      throw e;
    }
  }

  /**
   * The name an item is sent with: the gallery's own, without its extension.
   * Android's photo picker hides it behind the item's number ("1000000020"):
   * then a camera's own name from when it was taken, "IMG_20261023_175300".
   */
  private static String baseNameOf(ContentResolver resolver, Uri uri, boolean video)
  {
    String name = queryString(resolver, uri, OpenableColumns.DISPLAY_NAME);
    if (name != null)
    {
      int dot = name.lastIndexOf('.');
      if (dot > 0)
        name = name.substring(0, dot);
      name = name.replace('/', '_');
    }
    if (name != null && !name.isEmpty() && !name.matches("[0-9]+"))
      return name;
    long takenMsecs = System.currentTimeMillis();
    String taken = queryString(resolver, uri, MediaStore.MediaColumns.DATE_TAKEN);
    if (taken != null && taken.matches("[0-9]+"))
      takenMsecs = Long.parseLong(taken);
    return (video ? "VID_" : "IMG_") + new SimpleDateFormat("yyyyMMdd_HHmmss", Locale.ROOT).format(new Date(takenMsecs));
  }

  /** One column of the item at uri; null where the provider has none. */
  private static String queryString(ContentResolver resolver, Uri uri, String column)
  {
    try (Cursor cursor = resolver.query(uri, new String[] { column }, null, null, null))
    {
      if (cursor != null && cursor.moveToFirst() && !cursor.isNull(0))
        return cursor.getString(0);
    }
    catch (RuntimeException e)
    {
      // a provider without that column: none
    }
    return null;
  }

  private static void finishWith(List<String[]> copies, String error)
  {
    String[] paths = new String[copies.size()];
    String[] thumbnails = new String[copies.size()];
    boolean[] videos = new boolean[copies.size()];
    for (int index = 0; index < copies.size(); ++index)
    {
      paths[index] = copies.get(index)[0];
      thumbnails[index] = copies.get(index)[1];
      videos[index] = !copies.get(index)[2].isEmpty();
    }
    nativeFinished(paths, thumbnails, videos, error);
  }
}
