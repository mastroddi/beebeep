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

#ifndef MM_LISTSEARCHSETTING_H
#define MM_LISTSEARCHSETTING_H

#include <QObject>

#include <optional>

class QSettings;

/**
 * @class ListSearchSetting
 * @brief "Always show the search field": on, the Chats and Users lists keep their search field in sight over the list, on a computer.
 *
 * **On by default**: an office's people look for a name all day, and a field
 * that comes only when a list is long is not found by who does not know it.
 * Off, the field appears when a list needs it (ListSearchHeader.qml). Persisted as `Appearance/AlwaysShowSearch`,
 * written only when the person chooses: until then the administrator's
 * default (`beebeep.rc`, the same key), never a lock, is in effect. **The device is not judged here**: on a
 * phone or a tablet the field is pulled whatever this says, and the screens,
 * which know the device, ask for both.
 */
class ListSearchSetting : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool alwaysShown READ isAlwaysShown WRITE setAlwaysShown NOTIFY alwaysShownChanged )

public:
  /**
   * @param settings Where the preference is kept; must outlive this object.
   * @param rc_default The administrator's `[Appearance] AlwaysShowSearch`, nullopt when the rc does not say.
   * @param parent Optional QObject parent.
   */
  explicit ListSearchSetting( QSettings& settings, const std::optional<bool>& rc_default = std::nullopt, QObject* parent = nullptr );

  /** @brief Whether the field stays in sight on a computer. */
  [[nodiscard]] bool isAlwaysShown() const noexcept;

  /** @brief Sets the person's choice, persisted: the value in effect too, theirs from then on. */
  void setAlwaysShown( bool always_shown );

signals:
  void alwaysShownChanged();

private:
  QSettings& m_settings;
  std::optional<bool> m_ownChoice; /**< The person's; nullopt until they make one. */
  bool m_default;                  /**< In effect until then: the administrator's, else on. */
};

#endif // MM_LISTSEARCHSETTING_H
