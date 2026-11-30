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

#ifndef MM_LEGACYRCNOTICE_H
#define MM_LEGACYRCNOTICE_H

#include <QObject>
#include <QString>

class QSettings;

/**
 * @class LegacyRcNotice
 * @brief Whether the notice "The configuration in beebeep.rc is not up to date" is due: a 5.x beebeep.rc sets an option this version does not use, until the person presses OK, again when the file changes.
 *
 * The question is RcFile::holdsUnusedLegacyOption(): a 5.x file setting
 * an option this version does not use to a value other than its 5.x
 * default. The log and the support file say each key at every start; the
 * notice on top says it **once per file**: OK records the file's
 * SHA-256 in the user's own settings (`LegacyRc/NoticeClosedFor`), and a
 * later start that finds the same bytes says nothing on top. A changed
 * file is said again; a file with nothing unused forgets the record.
 * **Deliberately never in beebeep.rc**, which is never written.
 * Settings > Help says it while the file holds such an option, OK or not
 * (holdsUnusedOption()).
 */
class LegacyRcNotice : public QObject
{
  Q_OBJECT
  /** @brief The notice on top is to be shown: until close(). */
  Q_PROPERTY( bool due READ isDue NOTIFY dueChanged )
  /** @brief The rc holds an option this version does not use: Settings > Help's row, whether or not the notice was closed. */
  Q_PROPERTY( bool holdsUnusedOption READ holdsUnusedOption CONSTANT )

public:
  /**
   * @param settings The user's own settings file, where the closed file's hash is kept. Must outlive this object.
   * @param rc_file_path The beebeep.rc in force; empty when none.
   * @param holds_unused_option RcFile::holdsUnusedLegacyOption() of that file.
   * @param parent Optional QObject parent.
   */
  LegacyRcNotice( QSettings& settings, const QString& rc_file_path, bool holds_unused_option, QObject* parent = nullptr );

  [[nodiscard]] bool isDue() const noexcept { return m_due; }
  [[nodiscard]] bool holdsUnusedOption() const noexcept { return m_holdsUnusedOption; }

  /** @brief The person pressed OK: this file is not said again on top while it stays as it is. */
  Q_INVOKABLE void close();

signals:
  void dueChanged();

private:
  QSettings& m_settings;
  QString m_fileHash; /**< The rc's bytes, SHA-256 in hex; empty when unreadable. */
  bool m_holdsUnusedOption{ false };
  bool m_due{ false };
};

#endif // MM_LEGACYRCNOTICE_H
