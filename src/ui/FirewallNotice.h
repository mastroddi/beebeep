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

#ifndef MM_FIREWALLNOTICE_H
#define MM_FIREWALLNOTICE_H

#include <QObject>
#include <QString>

class CoreClient;
class QSettings;

/**
 * @class FirewallNotice
 * @brief Whether the firewall's banner is on top: while the firewall keeps other devices out, until the person closes it for this run or hides it for that verdict.
 *
 * `verdict`: SmartFirewallJudge's word for what the firewall does to
 * BeeBEEP ("blocked", "thirdParty", "policy", ...; empty where nothing
 * is read, every system but Windows). `blocking`: one of the three that
 * keep other devices out -- Settings > Network then keeps a row with the
 * whole explanation, the window that fixes it and the switch
 * `shownOnTop`. `due`: the banner is to be shown -- blocking, not closed
 * in this run for this verdict, and not hidden for it.
 *
 * **The choices are per verdict**: close() holds while the verdict lasts
 * in this run (a firewall not read for a while does not end it), "Don't show this again" (`shownOnTop` false,
 * `Network/FirewallNoticeHiddenFor` holding the verdict's word) while it
 * lasts across starts. Another verdict is another fact, said again; a
 * firewall read as letting BeeBEEP through forgets the hiding, so a block
 * that comes back later is news.
 *
 * **Deliberately its own close, not SmartTopBars::close()**: the banner
 * steps aside under the first-contact panel, which says the same, and
 * comes back when the panel goes -- a wish that flickers without the
 * verdict changing, which SmartTopBars would take for a new occurrence.
 *
 * **The problem never leaves the application**: hidden or closed, the
 * Settings row says it as long as the verdict lasts.
 *
 * **A verdict a peer disproved is not blocking** (`disproved`,
 * FirewallWatcher::isDisproved()): a peer of this network came in, so the
 * banner goes, and the Settings card says only that the rules read say
 * otherwise -- factual, never on top.
 */
class FirewallNotice : public QObject
{
  Q_OBJECT
  /** @brief SmartFirewallJudge::verdictName() of the verdict in force; empty while nothing is read. */
  Q_PROPERTY( QString verdict READ verdict NOTIFY verdictChanged )
  /** @brief The firewall keeps other devices out, certainly or maybe ("blocked", "thirdParty" or "policy"), and no peer that came in disproved it. */
  Q_PROPERTY( bool blocking READ isBlocking NOTIFY verdictChanged )
  /** @brief The verdict keeps other devices out, yet a peer of this network came in: set aside until the networks or the rules change. */
  Q_PROPERTY( bool disproved READ isDisproved NOTIFY verdictChanged )
  /** @brief The banner is to be shown: blocking, not closed in this run for this verdict, not hidden for it. */
  Q_PROPERTY( bool due READ isDue NOTIFY dueChanged )
  /** @brief The banner is shown while this verdict lasts: false once hidden with "Don't show this again", Settings > Network's switch. */
  Q_PROPERTY( bool shownOnTop READ isShownOnTop WRITE setShownOnTop NOTIFY shownOnTopChanged )

public:
  /**
   * @param client The door to Core's state; must outlive this object.
   * @param settings Where "Don't show this again" is kept; must outlive this object.
   * @param parent Optional QObject parent.
   */
  FirewallNotice( CoreClient& client, QSettings& settings, QObject* parent = nullptr );

  [[nodiscard]] QString verdict() const { return m_verdict; }
  [[nodiscard]] bool isBlocking() const;
  [[nodiscard]] bool isDisproved() const noexcept { return m_disproved; }
  [[nodiscard]] bool isDue() const noexcept { return m_due; }
  [[nodiscard]] bool isShownOnTop() const;
  /** @brief False hides the banner for the verdict in force, across starts (only while blocking); true brings it back. */
  void setShownOnTop( bool shown );

  /** @brief The person closed the banner: not again in this run while the verdict lasts. */
  Q_INVOKABLE void close();

signals:
  void verdictChanged();
  void dueChanged();
  void shownOnTopChanged();

private:
  /** @brief The verdict keeps other devices out, disproved or not. */
  [[nodiscard]] bool keepsOut() const;
  /** @brief Reads the verdict; a firewall letting BeeBEEP through forgets the hiding. */
  void refresh();
  void updateDue();

  CoreClient& m_client;
  QSettings& m_settings;
  QString m_verdict;
  bool m_disproved{ false };
  QString m_closedVerdict; /**< The verdict the banner was closed for in this run; empty: not closed. */
  bool m_due{ false };
};

#endif // MM_FIREWALLNOTICE_H
