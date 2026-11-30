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
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.net.RouteInfo;
import android.net.TransportInfo;
import android.net.wifi.WifiInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.util.Log;

import java.net.Inet4Address;
import java.net.InetAddress;

/**
 * The Wi-Fi the phone is on, as BeeBEEP recognises a network there: its name
 * (SSID), its gateway's IPv4 address and its subnet. Read by the network
 * probe through current(), on Core's thread; kept up to date by one network
 * callback for the Wi-Fi transport.
 *
 * The name needs the precise location permission granted and the location
 * setting on (Android 10 and later); without them it reads "<unknown ssid>",
 * returned here as an empty name. The gateway and the subnet need nothing.
 * From Android 12 the name comes from the callback itself, registered with
 * FLAG_INCLUDE_LOCATION_INFO -- the active network's capabilities stay
 * redacted --, so a callback registered before the permission was granted is
 * registered again by restart(). Before Android 12 WifiManager's connection
 * info gives it.
 */
public class BeeWifiName
{
  private static final String TAG = "BeeWifiName";
  private static final String UNKNOWN_SSID = "<unknown ssid>";

  private static final Object s_lock = new Object();
  private static ConnectivityManager.NetworkCallback s_callback; // guarded by s_lock
  private static String s_ssid = "";    // guarded by s_lock
  private static String s_gateway = ""; // guarded by s_lock
  private static String s_subnet = "";  // guarded by s_lock

  /**
   * The Wi-Fi now: { name, gateway, subnet } ("192.168.1.0/24"), each empty
   * when unknown; null when the phone is on no Wi-Fi. Starts the callback
   * the first time.
   */
  public static String[] current(Context context)
  {
    synchronized (s_lock)
    {
      if (s_callback == null)
        register(context);
      if (s_subnet.isEmpty())
        return null;
      String ssid = s_ssid;
      if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S)
        ssid = connectionInfoSsid(context);
      return new String[] { ssid, s_gateway, s_subnet };
    }
  }

  /** Registers the callback again: the location permission was just granted, and a callback keeps what it was registered with. */
  public static void restart(Context context)
  {
    synchronized (s_lock)
    {
      ConnectivityManager manager = context.getSystemService(ConnectivityManager.class);
      if (manager != null && s_callback != null)
      {
        try
        {
          manager.unregisterNetworkCallback(s_callback);
        }
        catch (RuntimeException e)
        {
          Log.w(TAG, "unregister", e);
        }
      }
      s_callback = null;
      s_ssid = "";
      s_gateway = "";
      s_subnet = "";
      register(context);
    }
  }

  /** Under s_lock. */
  private static void register(Context context)
  {
    ConnectivityManager manager = context.getSystemService(ConnectivityManager.class);
    if (manager == null)
    {
      Log.w(TAG, "not started: no ConnectivityManager");
      return;
    }
    ConnectivityManager.NetworkCallback callback;
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
      callback = new Callback(ConnectivityManager.NetworkCallback.FLAG_INCLUDE_LOCATION_INFO);
    else
      callback = new Callback();
    NetworkRequest request = new NetworkRequest.Builder().addTransportType(NetworkCapabilities.TRANSPORT_WIFI).build();
    try
    {
      manager.registerNetworkCallback(request, callback);
      s_callback = callback;
    }
    catch (RuntimeException e) // SecurityException, TooManyRequestsException
    {
      Log.w(TAG, "not started", e);
    }
  }

  /** Before Android 12: the name from WifiManager, "" while it cannot be read. */
  @SuppressWarnings("deprecation")
  private static String connectionInfoSsid(Context context)
  {
    WifiManager wifi = context.getApplicationContext().getSystemService(WifiManager.class);
    if (wifi == null)
      return "";
    WifiInfo info = wifi.getConnectionInfo();
    return info == null ? "" : plainSsid(info.getSSID());
  }

  /** The SSID without the quotes Android puts around a UTF-8 name; "" for none or "<unknown ssid>". */
  private static String plainSsid(String ssid)
  {
    if (ssid == null || ssid.isEmpty() || ssid.equals(UNKNOWN_SSID))
      return "";
    if (ssid.length() >= 2 && ssid.startsWith("\"") && ssid.endsWith("\""))
      return ssid.substring(1, ssid.length() - 1);
    return ssid;
  }

  /** "192.168.1.0/24" for 192.168.1.23/24. */
  private static String subnetOf(LinkAddress address)
  {
    byte[] bytes = address.getAddress().getAddress();
    int prefix = address.getPrefixLength();
    for (int bit = prefix; bit < bytes.length * 8; bit++)
      bytes[bit / 8] &= (byte)~(0x80 >> (bit % 8));
    try
    {
      return InetAddress.getByAddress(bytes).getHostAddress() + "/" + prefix;
    }
    catch (java.net.UnknownHostException e)
    {
      return "";
    }
  }

  private static class Callback extends ConnectivityManager.NetworkCallback
  {
    Callback()
    {
      super();
    }

    Callback(int flags)
    {
      super(flags);
    }

    @Override
    public void onCapabilitiesChanged(Network network, NetworkCapabilities capabilities)
    {
      if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q)
        return;
      TransportInfo info = capabilities.getTransportInfo();
      if (!(info instanceof WifiInfo))
        return;
      synchronized (s_lock)
      {
        s_ssid = plainSsid(((WifiInfo)info).getSSID());
      }
    }

    @Override
    public void onLinkPropertiesChanged(Network network, LinkProperties properties)
    {
      String gateway = "";
      String subnet = "";
      for (RouteInfo route : properties.getRoutes())
      {
        if (route.isDefaultRoute() && route.getGateway() instanceof Inet4Address)
        {
          gateway = route.getGateway().getHostAddress();
          break;
        }
      }
      for (LinkAddress address : properties.getLinkAddresses())
      {
        if (address.getAddress() instanceof Inet4Address)
        {
          subnet = subnetOf(address);
          break;
        }
      }
      synchronized (s_lock)
      {
        s_gateway = gateway;
        s_subnet = subnet;
      }
    }

    @Override
    public void onLost(Network network)
    {
      synchronized (s_lock)
      {
        s_ssid = "";
        s_gateway = "";
        s_subnet = "";
      }
    }
  }
}
