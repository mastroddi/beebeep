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

#ifndef MM_BETANOTICE_H
#define MM_BETANOTICE_H

#include <QObject>
#include <QString>

class QSettings;

/**
 * @class BetaNotice
 * @brief The notice at start that this is a beta, to be kept updated: at every start of a beta until hidden for that version.
 *
 * `due`: this build is a beta (SmartUpdateNotice::isBeta(), its second
 * number odd) and its version is not the one hidden. OK closes it for the
 * run; with "Don't show this again" ticked it is hidden for this version
 * (`Updates/BetaNoticeHiddenFor`, the version without its build number):
 * a rebuild of the same beta stays quiet, the next beta speaks again. A
 * stable version never shows it.
 *
 * **Deliberately a notice, never a dialog**: it asks for nothing, and the
 * update's own bar, ranked before it, says what to do when there is
 * something to do.
 */
class BetaNotice : public QObject
{
  Q_OBJECT
  /** @brief The notice is to be shown: until close(). */
  Q_PROPERTY( bool due READ isDue NOTIFY dueChanged )
  /** @brief The notice's words. */
  Q_PROPERTY( QString text READ text CONSTANT )

public:
  /**
   * @param settings Where "Don't show this again" is kept; must outlive this object.
   * @param own_version This build's version, with its build number ("5.99.2-5160").
   * @param parent Optional QObject parent.
   */
  BetaNotice( QSettings& settings, const QString& own_version, QObject* parent = nullptr );

  [[nodiscard]] bool isDue() const noexcept { return m_due; }
  [[nodiscard]] QString text() const;

  /**
   * @brief The person closed the notice: not again this run, and not for this version either when dont_show_again.
   * @param dont_show_again The checkbox "Don't show this again" was ticked.
   */
  Q_INVOKABLE void close( bool dont_show_again );

signals:
  void dueChanged();

private:
  QSettings& m_settings;
  const QString m_release; /**< This beta's version without its build number; empty for a stable version or none. */
  bool m_due{ false };
};

#endif // MM_BETANOTICE_H
