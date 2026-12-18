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

#ifndef MM_NETWORKCONTROLLER_H
#define MM_NETWORKCONTROLLER_H

#include <QObject>

class CoreClient;
class QSettings;

/**
 * @class NetworkController
 * @brief What the system will ask before BeeBEEP reaches the network: the firewall's prompt and macOS's local-network one, for the welcome and the first-contact panel.
 *
 * A thin QML face over the published firewall verdict. Nothing about a
 * network is asked, kept or shown: BeeBEEP judges no network.
 */
class NetworkController : public QObject
{
  Q_OBJECT
  /** Whether the firewall will ask to allow BeeBEEP once it listens (FirewallWatcher's PromptComes). */
  Q_PROPERTY( bool firewallPromptComes READ firewallPromptComes NOTIFY firewallPromptComesChanged )
  /** See localNetworkPromptComes(). */
  Q_PROPERTY( bool localNetworkPromptComes READ localNetworkPromptComes CONSTANT )

public:
  /**
   * @brief Constructs the controller and subscribes to the firewall's verdict.
   * @param core_client The published state to read and the door to act through; must outlive this controller.
   * @param settings Where earlier builds kept the networks put off by their fingerprints, a key removed here; may be null.
   * @param parent Optional QObject parent.
   */
  explicit NetworkController( CoreClient& core_client, QSettings* settings = nullptr, QObject* parent = nullptr );

  [[nodiscard]] bool firewallPromptComes() const;
  /**
   * @brief Whether this system asks the person before an app reaches the local network: macOS 15 and later.
   *
   * **Deliberately not whether it will ask this time**: an app already
   * answered is never asked again, and no call tells the answer without
   * making the system ask -- so the welcome's line says "if".
   */
  [[nodiscard]] static bool localNetworkPromptComes() noexcept;

  /** @brief Reads the firewall once though nothing listens yet (CoreClient::readFirewallBeforeListening()), for firewallPromptComes. */
  Q_INVOKABLE void readFirewallBeforeListening();

signals:
  void firewallPromptComesChanged();

private:
  CoreClient& m_coreClient;
};

#endif // MM_NETWORKCONTROLLER_H
