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

#ifndef MM_CHATARCHIVE_H
#define MM_CHATARCHIVE_H

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct ChatArchive
 * @brief One archived chat, as `beecache.db` lists it: what it is and where it came from, never its content.
 *
 * An archive is read only and has no message behind it: today it is the
 * history of a BeeBEEP 5.x installation, rendered by the old client and
 * imported. Its content (ChatArchiveContent) is loaded only when it is
 * opened.
 *
 * **Linked by uuid, never by VNumber or name**: a private chat is its
 * user's, a group chat its group's, both across installations and
 * versions; the chat with everyone has no uuid of its own. A VNumber is
 * local to one run, and an old name may belong to nobody one day.
 */
struct ChatArchive
{
  /** @brief What the archive is linked to. Persisted: explicit values, append-only. */
  enum class LinkKind : int
  {
    None = 0,     ///< Linked to no chat: shown only in the Archive list.
    User = 1,     ///< The private chat with the user linkedUuid names.
    Group = 2,    ///< The chat of the group linkedUuid names.
    Everyone = 3, ///< The chat with everyone.
    NumLinkKinds
  };

  QUuid id;
  QString title;         ///< The chat's name where it came from (for a 5.x history, its key in `beebeep.dat`).
  QString originFolder;  ///< The installation's data folder it was imported from.
  QDateTime importedAt;  ///< UTC.
  QDateTime firstAt;     ///< Its first entry's local time; invalid when no entry had a readable date.
  QDateTime lastAt;      ///< Its last entry's local time; invalid likewise.
  int entryCount = 0;
  LinkKind linkKind = LinkKind::None;
  QUuid linkedUuid;      ///< The user's or group's uuid; null for None and Everyone.

  [[nodiscard]] inline bool isValid() const noexcept { return !id.isNull(); }
};

Q_DECLARE_METATYPE( ChatArchive )

#endif // MM_CHATARCHIVE_H
