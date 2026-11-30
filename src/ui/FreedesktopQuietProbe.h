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

#ifndef MM_FREEDESKTOPQUIETPROBE_H
#define MM_FREEDESKTOPQUIETPROBE_H

#include "SystemQuietProbe.h"

#include <QDBusConnection>
#include <QDBusVariant>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <memory>

class GioSettingsReader;

/**
 * @class FreedesktopQuietProbe
 * @brief The Linux desktop's do-not-disturb, read where the desktop lets it be read.
 *
 * There is no one Linux answer, so each desktop's own is read, and the
 * system is quiet when any of them says so:
 * - **the notification daemon's `Inhibited` property** on
 *   `org.freedesktop.Notifications` (KDE Plasma's do-not-disturb, and any
 *   other daemon that offers it), read once and followed through
 *   `PropertiesChanged`;
 * - **Xfce's** `/do-not-disturb` in xfconf's `xfce4-notifyd` channel, over
 *   xfconf's own bus service, read once and followed through its
 *   `PropertyChanged`/`PropertyRemoved` (the property is absent until the
 *   person first turns do-not-disturb on);
 * - **GNOME's** `show-banners` in `org.gnome.desktop.notifications`, false
 *   while do-not-disturb is on, read at each question through
 *   GioSettingsReader: the desktop portal does not expose that key.
 *
 * **Each desktop's setting only on that desktop** (`XDG_CURRENT_DESKTOP`):
 * the Xfce and GNOME values stay stored in the person's account after a
 * switch to another desktop, and a stale one must not silence BeeBEEP
 * there. **Never a blocking call**: the bus is only read asynchronously,
 * so isQuiet() answers from what was last heard. **No auto-start**: a
 * desktop's service that is not running is not started to be asked.
 * Where nothing can be read the answer is "not quiet", and the desktop's
 * own do-not-disturb still hides the notification itself.
 */
class FreedesktopQuietProbe : public QObject, public SystemQuietProbe
{
  Q_OBJECT

public:
  /**
   * @brief Reads what this desktop offers and follows its changes on bus.
   * @param bus The session bus (a test hands one that never connects).
   * @param current_desktop `XDG_CURRENT_DESKTOP`, a colon-separated list such as "ubuntu:GNOME".
   * @param parent Optional QObject parent.
   */
  FreedesktopQuietProbe( const QDBusConnection& bus, const QString& current_desktop, QObject* parent = nullptr );
  ~FreedesktopQuietProbe() override;

  /** @brief True while the daemon is inhibited, Xfce's do-not-disturb is on, or GNOME hides its banners. */
  [[nodiscard]] bool isQuiet() override;

private slots:
  /**
   * @brief The notification daemon's properties changed: picks `Inhibited` up.
   *
   * A slot, not only a lambda, so the tests can play the daemon's side.
   */
  void onDaemonPropertiesChanged( const QString& interface_name, const QVariantMap& changed_properties, const QStringList& invalidated_properties );

  /** @brief An xfconf property changed: picks `xfce4-notifyd`'s `/do-not-disturb` up. */
  void onXfconfPropertyChanged( const QString& channel, const QString& property, const QDBusVariant& value );

  /** @brief An xfconf property was removed: `/do-not-disturb` gone means off. */
  void onXfconfPropertyRemoved( const QString& channel, const QString& property );

private:
  /** @brief Asks the daemon for `Inhibited` once and follows its changes. */
  void followDaemon();

  /** @brief Asks xfconf for `/do-not-disturb` once and follows its changes. */
  void followXfconf();

  QDBusConnection m_bus;
  bool m_daemonInhibited{ false };
  bool m_xfceDoNotDisturb{ false };
  std::unique_ptr<GioSettingsReader> mp_gnomeNotificationSettings; // null off GNOME
};

#endif // MM_FREEDESKTOPQUIETPROBE_H
