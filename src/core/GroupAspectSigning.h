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


#ifndef MM_GROUPASPECTSIGNING_H
#define MM_GROUPASPECTSIGNING_H

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QUuid>

class SigningIdentity;

/**
 * @class GroupAspectSigning
 * @brief The signature of one aspect of a CustomGroup -- name and color, members, admins, avatar, and the trailing ones after them -- by the admin who set it.
 *
 * **One signature per aspect, never one per snapshot**. Two facts of the
 * group sync rule it out: whoever holds a group re-sends it (every
 * member at every connect, the resync), and a non-admin can only forward
 * an admin's signature; and the state a node holds is a per-aspect
 * last-writer-wins merge of several admins' snapshots, a whole nobody
 * signed. With one signature per aspect a node forwards the four it
 * holds unchanged, and any merge of signed aspects is again a set of
 * signed aspects.
 *
 * The signed bytes are canonical, rebuilt by signer and verifier from the
 * values alone -- never stream offsets, never a set's iteration order:
 *
 *     SigningLabels::c_groupAspect || NUL || group uuid (16) || aspect (quint8)
 *     || the aspect's timestamp (qint64 ms, 0 = none) || the aspect's value
 *
 * A trailing aspect's value is the one exception: its bytes as carried
 * (trailingAspectBytes()), since it holds no set to put in order.
 *
 * **The members aspect signs each member's keys**: what the signer holds
 * for her, empty when nothing. That is what lets a card a non-admin
 * forwards count as the admin's introduction: its keys must be the ones
 * the admin signed.
 */
class GroupAspectSigning
{
public:
  /**
   * @brief The four independently versioned aspects signed in the middle of a group's snapshot. **Signed on the wire and persisted**: explicit values.
   *
   * **Four for ever**: their signatures sit in the middle of the snapshot,
   * where a fifth would make every older reader take it for what follows.
   * A group field added later is a TrailingAspect.
   */
  enum class Aspect : quint8
  {
    Name = 0,    /**< Name and color, nameLastModified(). */
    Members = 1, /**< The member set and each member's keys, membersLastModified(). */
    Admins = 2,  /**< The admin set, adminsLastModified(). */
    Avatar = 3,  /**< The thumbnail's SHA-256 and who set it, avatarLastModified(). */
    NumAspects
  };

  /** @brief The first id a trailing aspect may take: the ids below are the four Aspect values. */
  static constexpr quint8 c_firstTrailingAspect = 4;

  /**
   * @brief The trailing aspects this build reads: group fields carried after the cards, each one a GroupTrailingAspect.
   *
   * **One numbering with Aspect**: the aspect byte heads every aspect's
   * signed bytes, so one aspect's signature never stands for another's.
   * **Signed on the wire and persisted**: explicit values, append-only,
   * never below c_firstTrailingAspect. An id past these is one a newer
   * build added: held and forwarded as it came, never applied.
   */
  enum class TrailingAspect : quint8
  {
    Rules = 4, /**< The group's own rules: GroupRules' value bytes. */
    MemberNames = 5, /**< The names of the members who have no identity card: GroupMemberNames' value bytes. */
    NumTrailingAspects
  };

  /** @brief Who signed one aspect, and the signature; both empty when the aspect is unsigned (a 5.x admin's, a pre-step-7 copy). */
  struct Signature
  {
    QUuid signerUuid;     /**< The signer's network uuid; null when unsigned. */
    QByteArray signature; /**< The 64-byte Ed25519 signature; empty when unsigned. */

    [[nodiscard]] bool isSigned() const noexcept { return !signerUuid.isNull() && !signature.isEmpty(); }
    [[nodiscard]] bool operator==( const Signature& other ) const = default;
  };

  /** @brief One member's keys as the members aspect's signer held them; empty keys for a member it held none for. */
  struct MemberKeys
  {
    QUuid uuid;
    QByteArray e2ePublicKey;
    QByteArray signingPublicKey;

    [[nodiscard]] bool operator==( const MemberKeys& other ) const = default;
  };

  GroupAspectSigning() = delete;

  // Canonical values
  /** @brief The bytes of the name aspect. */
  [[nodiscard]] static QByteArray nameBytes( const QUuid& group_uuid, const QDateTime& last_modified, const QString& name, const QString& color );
  /** @brief The bytes of the members aspect: members sorted by uuid, each with its keys (member_keys looked up by uuid, empty when absent). */
  [[nodiscard]] static QByteArray membersBytes( const QUuid& group_uuid, const QDateTime& last_modified, const QList<QUuid>& member_uuids,
                                                const QList<MemberKeys>& member_keys );
  /** @brief The bytes of the admins aspect: admins sorted by uuid. */
  [[nodiscard]] static QByteArray adminsBytes( const QUuid& group_uuid, const QDateTime& last_modified, const QList<QUuid>& admin_uuids );
  /** @brief The bytes of the avatar aspect: the thumbnail's SHA-256 (none for no avatar) -- never the thumbnail itself. */
  [[nodiscard]] static QByteArray avatarBytes( const QUuid& group_uuid, const QDateTime& last_modified, const QByteArray& thumbnail_png );
  /**
   * @brief The bytes of a trailing aspect: its value as carried, never rebuilt from what it says.
   *
   * **Deliberately the carried bytes**: a node verifies the signature of a
   * trailing aspect it cannot read, and a value grown by a later version
   * still verifies where only its older fields are understood.
   */
  [[nodiscard]] static QByteArray trailingAspectBytes( const QUuid& group_uuid, quint8 aspect, const QDateTime& last_modified, const QByteArray& value );

  // Signing
  /** @brief Signs aspect_bytes with signing_identity; an unsigned Signature when it cannot. */
  [[nodiscard]] static Signature sign( const SigningIdentity& signing_identity, const QUuid& signer_uuid, const QByteArray& aspect_bytes );
  /** @brief True only when signature is signing_public_key's over aspect_bytes. */
  [[nodiscard]] static bool verify( const QByteArray& signing_public_key, const QByteArray& aspect_bytes, const Signature& signature );

  /** @brief The keys member_keys holds for uuid; a MemberKeys with empty keys when none. */
  [[nodiscard]] static MemberKeys keysOf( const QList<MemberKeys>& member_keys, const QUuid& uuid );
};

#endif // MM_GROUPASPECTSIGNING_H
