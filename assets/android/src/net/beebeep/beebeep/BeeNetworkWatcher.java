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

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.Network;
import android.util.Log;

/**
 * Whether Android has a default network, for NetworkMonitor in C++: every
 * change between "a default network" and "none" goes to nativeDefaultNetworkChanged().
 *
 * Deliberately the default network, through registerDefaultNetworkCallback(),
 * and not Qt's QNetworkInformation: that one watches every network with
 * internet and keeps a single state, so the loss of any of them reads as
 * offline -- the mobile data left in the background once Wi-Fi is back
 * after airplane mode said "offline" with Wi-Fi up, and nothing after it
 * said otherwise. The default network is lost only when no other takes its
 * place. Validated or not: a Wi-Fi with no internet is a LAN BeeBEEP uses.
 *
 * Started once per process by start(), never stopped: one callback, cheap.
 */
public class BeeNetworkWatcher
{
  private static final String TAG = "BeeNetworkWatcher";
  private static final Object s_lock = new Object();
  private static Network s_defaultNetwork; // guarded by s_lock
  private static boolean s_started; // guarded by s_lock

  /** A default network appeared or the last one went, to C++ (registered by NetworkMonitor); called under s_lock, so in order. */
  private static native void nativeDefaultNetworkChanged(boolean hasDefaultNetwork);

  /**
   * Starts watching, once; the current state goes to nativeDefaultNetworkChanged()
   * before this returns. False when the system gives no ConnectivityManager or
   * refuses the callback.
   */
  public static boolean start(Context context)
  {
    synchronized (s_lock)
    {
      if (s_started)
        return true;

      ConnectivityManager manager = context.getSystemService(ConnectivityManager.class);
      if (manager == null)
      {
        Log.w(TAG, "not started: no ConnectivityManager");
        return false;
      }

      s_defaultNetwork = manager.getActiveNetwork();
      nativeDefaultNetworkChanged(s_defaultNetwork != null);
      try
      {
        manager.registerDefaultNetworkCallback(new ConnectivityManager.NetworkCallback()
        {
          @Override
          public void onAvailable(Network network)
          {
            setDefaultNetwork(network); // also a switch from one default to the next: no change to tell
          }

          @Override
          public void onLost(Network network)
          {
            synchronized (s_lock)
            {
              if (network.equals(s_defaultNetwork))
                setDefaultNetwork(null);
            }
          }
        });
      }
      catch (RuntimeException e) // SecurityException without ACCESS_NETWORK_STATE, TooManyRequestsException
      {
        Log.w(TAG, "not started", e);
        return false;
      }
      s_started = true;
      return true;
    }
  }

  private static void setDefaultNetwork(Network network)
  {
    synchronized (s_lock)
    {
      boolean had_default = s_defaultNetwork != null;
      s_defaultNetwork = network;
      if (had_default != (network != null))
        nativeDefaultNetworkChanged(network != null);
    }
  }
}
