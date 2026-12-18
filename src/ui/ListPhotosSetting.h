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
#ifndef MM_LISTPHOTOSSETTING_H
#define MM_LISTPHOTOSSETTING_H

#include <QObject>

#include <optional>

class QSettings;

/**
 * @class ListPhotosSetting
 * @brief "Show profile photos in the lists": off, the Users and Chats lists show each person's generated avatar (colour and initials), never the photo they set.
 *
 * On by default. Persisted as `Users/ShowPhotos`, written only when it
 * changes. A person's own page keeps the photo, and a group's picture is
 * no profile photo: the lists keep it (AvatarImage's initialsOnly, read by
 * UserAvatarImageProvider). **The administrator's rc** (`[Users]
 * ShowPhotos`) sets it and locks it: the Settings row shows the mark, the
 * person's own value stays in the file for the day the rc drops the key.
 */
class ListPhotosSetting : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool shown READ isShown WRITE setShown NOTIFY shownChanged )
  Q_PROPERTY( bool locked READ isLocked CONSTANT )

public:
  /**
   * @param settings Where the preference is kept; must outlive this object.
   * @param rc_policy The administrator's `[Users] ShowPhotos` (RcPolicy::listPhotosShown()), nullopt when it leaves the choice to the person.
   * @param parent Optional QObject parent.
   */
  ListPhotosSetting( QSettings& settings, std::optional<bool> rc_policy = std::nullopt, QObject* parent = nullptr );

  /** @brief Whether the lists show the photos: the rc's value while it sets one, else the person's. */
  [[nodiscard]] bool isShown() const noexcept;

  /** @brief True while the rc sets it: shown with the administrator's mark, not editable. */
  [[nodiscard]] bool isLocked() const noexcept;

  /** @brief Sets the person's choice, persisted; nothing while the rc locks it. */
  void setShown( bool shown );

signals:
  void shownChanged();

private:
  QSettings& m_settings;
  const std::optional<bool> m_rcPolicy;
  bool m_shown;
};

#endif // MM_LISTPHOTOSSETTING_H
