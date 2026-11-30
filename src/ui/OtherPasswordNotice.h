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

#ifndef MM_OTHERPASSWORDNOTICE_H
#define MM_OTHERPASSWORDNOTICE_H

#include <QObject>
#include <QString>

class CoreClient;

/**
 * @class OtherPasswordNotice
 * @brief Whether the notice "A computer on this network uses a different network password." is due: while Core hears one, until the person closes it.
 *
 * Two passwords side by side see nobody and nobody tells them why: Core
 * hears, on a private network, computers whose BeeBEEP datagrams or Hellos
 * do not open under ours (CoreStateApp::otherPasswordHosts()). **One notice
 * for the condition, never one per address**: an office running two groups
 * on purpose would otherwise close a notice per computer. It lists what is
 * heard now; it goes away by itself when the last address clears; **its
 * close holds for this run** whatever comes after, and nothing is
 * recorded: a later run says it again only if it still happens. The
 * administrator's `[Network] OtherPasswordNotice=false` in beebeep.rc
 * silences it for good (the offices that run two groups on purpose); the
 * log and the console still say it.
 */
class OtherPasswordNotice : public QObject
{
  Q_OBJECT
  /** @brief The notice is to be shown: something heard, allowed, not closed in this run. */
  Q_PROPERTY( bool due READ isDue NOTIFY changed )
  /** @brief How many computers are heard now; the text's number. */
  Q_PROPERTY( int count READ count NOTIFY changed )
  /** @brief The addresses heard, the newest first, at most three, then an ellipsis: the notice's title, which needs no translation. */
  Q_PROPERTY( QString title READ title NOTIFY changed )

public:
  /**
   * @param client The door to Core's state; must outlive this object.
   * @param allowed False when the administrator turned the notice off (RcPolicy::otherPasswordNoticeAllowed()).
   * @param parent Optional QObject parent.
   */
  OtherPasswordNotice( CoreClient& client, bool allowed, QObject* parent = nullptr );

  [[nodiscard]] bool isDue() const noexcept { return m_due; }
  [[nodiscard]] int count() const;
  [[nodiscard]] QString title() const;

  /** @brief The person closed the notice: not said again in this run. */
  Q_INVOKABLE void close();

signals:
  void changed();

private:
  /** @brief Reads Core's answer. */
  void refresh();

  CoreClient& m_client;
  bool m_allowed{ true };
  bool m_closed{ false };
  bool m_due{ false };
};

#endif // MM_OTHERPASSWORDNOTICE_H
