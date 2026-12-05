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


#ifndef MM_ANNOUNCEBINDINGPAYLOAD_H
#define MM_ANNOUNCEBINDINGPAYLOAD_H

#include "AnnounceBindingEntry.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QUuid>

class SigningIdentity;

/**
 * @class AnnounceBindingPayload
 * @brief Network payload of a Message::Type::AnnounceBinding: the anonymous Announce ids that are the sender's, told inside the link.
 *
 * An Announce names nobody: its id is a key made for it alone. A peer we
 * are linked to learns here which ids are ours, so that it recognises our
 * Announces and our Bye as ours; the stamps of what a link would fetch
 * travel with them, out of the Announce, where they were a fingerprint.
 *
 * **What it carries is the sender's to choose** by whom it tells: every
 * current id and the next ones to a person of its circle, only the
 * current id of the link's own network to a stranger.
 *
 * **Read entry by entry**: an id or a proof of another size is skipped, never the
 * payload refused; a count above c_maxEntries is a corrupt or hostile
 * frame, refused before anything is allocated. The writer sends at most
 * c_maxEntries.
 */
class AnnounceBindingPayload
{
public:
  /** @brief The most ids a payload carries: a current and a next id for each of eight networks at once and for the unicast runs. */
  static constexpr int c_maxEntries = 18;

  /** @brief The bytes of an id. */
  static constexpr int c_idSize = 32;

  /** @brief The bytes of a proof: one Ed25519 signature. */
  static constexpr int c_proofSize = 64;

  /** @brief The proof an entry carries: id_key's signature over owner's uuid; empty when id_key cannot sign. */
  [[nodiscard]] static QByteArray proofOf( const SigningIdentity& id_key, const QUuid& owner );

  /** @brief Whether entry's proof is its id's signature over owner's uuid: the id is owner's. */
  [[nodiscard]] static bool provesOwner( const AnnounceBindingEntry& entry, const QUuid& owner );

  AnnounceBindingPayload() = default;

  [[nodiscard]] inline const QList<AnnounceBindingEntry>& entries() const noexcept;
  /** @brief Sets the ids; past c_maxEntries the rest is not written. */
  inline void setEntries( const QList<AnnounceBindingEntry>& entries );

  /** @brief The sender's UserProfile::lastModified(); invalid when it has none. */
  [[nodiscard]] inline const QDateTime& profileVersion() const noexcept;
  inline void setProfileVersion( const QDateTime& profile_version );
  /** @brief The sender's UserAvatar::lastModified(); invalid when it has no avatar. */
  [[nodiscard]] inline const QDateTime& avatarVersion() const noexcept;
  inline void setAvatarVersion( const QDateTime& avatar_version );

  /** @brief Serializes this payload into its binary network format, for Message::setData(). */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload produced by toByteArray(), by this or a newer build.
   * @param bytes Binary buffer, typically from Message::data() (untrusted).
   * @param ok Set to false only for a truncated stream, a version below the oldest readable or more than c_maxEntries entries.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static AnnounceBindingPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<AnnounceBindingEntry> m_entries;
  QDateTime m_profileVersion;
  QDateTime m_avatarVersion;
};

// Inline Functions
inline const QList<AnnounceBindingEntry>& AnnounceBindingPayload::entries() const noexcept { return m_entries; }
inline void AnnounceBindingPayload::setEntries( const QList<AnnounceBindingEntry>& entries ) { m_entries = entries; }
inline const QDateTime& AnnounceBindingPayload::profileVersion() const noexcept { return m_profileVersion; }
inline void AnnounceBindingPayload::setProfileVersion( const QDateTime& profile_version ) { m_profileVersion = profile_version; }
inline const QDateTime& AnnounceBindingPayload::avatarVersion() const noexcept { return m_avatarVersion; }
inline void AnnounceBindingPayload::setAvatarVersion( const QDateTime& avatar_version ) { m_avatarVersion = avatar_version; }

#endif // MM_ANNOUNCEBINDINGPAYLOAD_H
