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

#ifndef MM_LEGACYPEERSNOTICE_H
#define MM_LEGACYPEERSNOTICE_H

#include <QObject>

class CoreClient;
class QSettings;

/**
 * @class LegacyPeersNotice
 * @brief Whether BeeBEEP 5.x users are on the network now, and the one notice that urges updating them to BeeBEEP 6.
 *
 * `peersOnNetwork`: some user is online through the bridge to 5.x
 * (User::isLegacy()), read from the state on every user change. The
 * Settings > Network row says it as long as it lasts. `due`: the notice,
 * **at most once per start**, on the first moment 5.x users appear, and
 * never again once the person closed it with "Don't show this again" ticked
 * (`Network/LegacyUpdateNoticeHidden`, written at that close).
 *
 * **Deliberately never a reason to stop talking to them**: mixed 5.x and 6
 * networks are normal for a while, so the bridge stays as the person set it
 * and the notice only invites the update.
 */
class LegacyPeersNotice : public QObject
{
  Q_OBJECT
  /** @brief Some user is online through the bridge to BeeBEEP 5.x right now. */
  Q_PROPERTY( bool peersOnNetwork READ peersOnNetwork NOTIFY peersOnNetworkChanged )
  /** @brief The notice is to be shown: until close(). */
  Q_PROPERTY( bool due READ isDue NOTIFY dueChanged )

public:
  /**
   * @param client The door to Core's state, to read the users from; must outlive this object.
   * @param settings Where "Don't show this again" is kept; must outlive this object.
   * @param parent Optional QObject parent.
   */
  LegacyPeersNotice( CoreClient& client, QSettings& settings, QObject* parent = nullptr );

  [[nodiscard]] bool peersOnNetwork() const noexcept { return m_peersOnNetwork; }
  [[nodiscard]] bool isDue() const noexcept { return m_due; }

  /**
   * @brief The person closed the notice: not again this run, and never again when dont_show_again.
   * @param dont_show_again The checkbox "Don't show this again" was ticked.
   */
  Q_INVOKABLE void close( bool dont_show_again );

signals:
  void peersOnNetworkChanged();
  void dueChanged();

private:
  /** @brief Reads peersOnNetwork from the state; the first rising edge of a run makes the notice due. */
  void refresh();

  CoreClient& m_client;
  QSettings& m_settings;
  bool m_peersOnNetwork{ false };
  bool m_due{ false };
  bool m_shownThisRun{ false }; /**< Due once already: a later rising edge this run says nothing. */
};

#endif // MM_LEGACYPEERSNOTICE_H
