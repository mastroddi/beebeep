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
#ifndef MM_STARTWINDOWSETTING_H
#define MM_STARTWINDOWSETTING_H

#include <QObject>
#include <QString>

#include <optional>

class QSettings;

/**
 * @class StartWindowSetting
 * @brief Desktop-only. "At start": how the window comes up at every start -- "normal" (open), "minimized" or "tray" -- independent of the close button.
 *
 * Persisted as `Window/Start`, "normal" by default, written only when it
 * changes; an unknown word reads as "normal". SmartStartWindow decides
 * with it (StartAtLogin::windowAtStart()): a new build's first start and a
 * question only the person can answer still open the window. **The
 * administrator's rc** (`[Window] Start`) sets it and locks it: the
 * Settings row shows the mark, the person's own word stays in the file.
 */
class StartWindowSetting : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QString start READ start WRITE setStart NOTIFY startChanged )
  Q_PROPERTY( bool locked READ isLocked CONSTANT )

public:
  /**
   * @param settings This installation's settings; must outlive this object.
   * @param rc_policy The administrator's word (RcPolicy::windowStart()), nullopt when it leaves the choice to the person.
   * @param parent Optional QObject parent.
   */
  StartWindowSetting( QSettings& settings, std::optional<QString> rc_policy = std::nullopt, QObject* parent = nullptr );

  /** @brief The word in force: the rc's while it sets one, else the person's. */
  [[nodiscard]] QString start() const;

  /** @brief True while the rc sets it: shown with the administrator's mark, not editable. */
  [[nodiscard]] bool isLocked() const noexcept;

  /** @brief Sets the person's word, persisted; an unknown word, or any while the rc locks it, is refused. */
  void setStart( const QString& start );

  /** @brief Whether word is one of "normal", "minimized", "tray". */
  [[nodiscard]] static bool isKnown( const QString& word );

signals:
  void startChanged();

private:
  QSettings& m_settings;
  const std::optional<QString> m_rcPolicy;
  QString m_start;
};

#endif // MM_STARTWINDOWSETTING_H
