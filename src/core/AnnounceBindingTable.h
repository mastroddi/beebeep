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


#ifndef MM_ANNOUNCEBINDINGTABLE_H
#define MM_ANNOUNCEBINDINGTABLE_H

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QUuid>

/**
 * @class AnnounceBindingTable
 * @brief Core's answer to "whose is this anonymous Announce id": what each linked peer told of its own ids (AnnounceBindingPayload).
 *
 * An Announce names nobody; a peer tells its ids only on an authenticated
 * link, so an id here is that peer's for certain. A peer's latest binding
 * replaces what it told before, with the profile and avatar stamps that
 * came with it -- the versions the connect-time requests skip on.
 *
 * **Kept a while after the link**: an id's claim outlives the link that
 * bound it, so its Announces and its Bye still name the peer until
 * release() lets go of it, validityMaxSecs after the last link closed;
 * a new link binds again.
 *
 * **Bounded**: at most AnnounceBindingPayload::c_maxEntries ids per peer,
 * for the peers linked now and those whose last link closed less than a
 * claim ago. A plain container: Core decides when to bind and release.
 */
class AnnounceBindingTable
{
public:
  AnnounceBindingTable() = default;

  /**
   * @brief What uuid told on its link now: its ids replace the ones it told before, and its stamps are kept.
   * @return True when the id -> uuid map changed (the network thread is told again).
   */
  bool bind( const QUuid& uuid, const QList<QByteArray>& ids, const QDateTime& profile_version, const QDateTime& avatar_version );

  /** @brief uuid's last link closed: its ids are let go at until_msecs (monotonic), unless it binds again before. */
  void release( const QUuid& uuid, qint64 until_msecs );

  /** @brief Forgets uuid at once -- its user row was removed, or it was blocked. @return True when the map changed. */
  bool forget( const QUuid& uuid );

  /** @brief Lets go of every peer whose release time passed. @return True when the map changed. */
  bool expire( qint64 now_msecs );

  /** @brief Whose id is; null when no link told. */
  [[nodiscard]] QUuid uuidOf( const QByteArray& id ) const;

  /** @brief The ids uuid told, in its order; empty for a peer that told none. */
  [[nodiscard]] QList<QByteArray> idsOf( const QUuid& uuid ) const;

  /** @brief Whether uuid told its stamps (a binding came from it and is kept). */
  [[nodiscard]] bool hasStamps( const QUuid& uuid ) const;

  /** @brief The profile version uuid's last binding told; invalid for none. */
  [[nodiscard]] QDateTime profileVersion( const QUuid& uuid ) const;

  /** @brief The avatar version uuid's last binding told; invalid for none, or no avatar. */
  [[nodiscard]] QDateTime avatarVersion( const QUuid& uuid ) const;

  /** @brief The whole id -> uuid map, as the network thread takes it (PresenceAnnouncer::setBindings()). */
  [[nodiscard]] QHash<QByteArray, QUuid> bindings() const;

  /** @brief How many peers it holds. */
  [[nodiscard]] int size() const noexcept;

private:
  /**
   * @struct Peer
   * @brief What one peer told.
   */
  struct Peer
  {
    QList<QByteArray> ids;
    QDateTime profileVersion;
    QDateTime avatarVersion;
    qint64 releaseAtMsecs{ 0 }; /**< 0 while linked. */
  };

  QHash<QUuid, Peer> m_peers;
  QHash<QByteArray, QUuid> m_uuidOfId; /**< Derived from m_peers, kept in step by every change. */
};

#endif // MM_ANNOUNCEBINDINGTABLE_H
