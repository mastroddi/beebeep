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

#ifndef MM_GROUPPAYLOAD_H
#define MM_GROUPPAYLOAD_H

#include "GroupAspectSigning.h"
#include "GroupTrailingAspect.h"
#include "UserMedia.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @class GroupPayload
 * @brief Network payload carried by a Message::Type::Group message -- an unconditional gossip snapshot of a CustomGroup.
 *
 * **Cannot simply wrap a Group the way UserProfilePayload wraps a
 * UserProfile**: Group::usersId()/adminsId() are
 * local-only VNumbers, meaningless (and unsafe to expose) on the wire --
 * see GroupManager's own class comment. This class instead carries the
 * member and admin identities as QUuids; translating
 * between the two directions (VNumber -> uuid to build one of these,
 * uuid -> VNumber, minting a placeholder User where needed, to apply one)
 * is Core's job (see Core::buildGroupPayload()/translateIncomingGroupPayload()),
 * never this class's.
 *
 * **Deliberately carries no GroupType field.** Only a CustomGroup is ever
 * sent this way: the default group is never gossiped (its membership is
 * live/derived, not synced) and a PrivateGroup is never gossiped either
 * (always exactly {ID_LOCAL_USER, its one other member} by construction,
 * nothing to negotiate) -- so CustomGroup is implied, and the receiving
 * side hardcodes it when reconstructing a local Group.
 *
 * All four of Group's independently-versioned aspects (name, members,
 * admins, avatar) are carried, each with its own timestamp, mirroring
 * Group's own per-field last-writer-wins shape exactly -- there is no
 * partial/conditional variant of this message, unlike UserProfile's
 * request/response pair: GroupManager::applyIncomingGroupUpdate()'s own
 * per-field comparison on receipt already decides what, if anything,
 * actually gets applied.
 *
 * A group field added after those four is a **trailing aspect**
 * (GroupTrailingAspect): one generic entry each, after the
 * cards, carried verbatim -- the ones this build cannot read included, so
 * a node forwards a newer build's aspect with its original signature.
 *
 * The avatar itself is PNG bytes, the same idiom UserAvatarPayload
 * already uses for UserAvatar -- see that class's own comment (bytes passed
 * through undecoded and checked with PngImage::isAcceptableAvatar(), hash
 * carried alongside rather than recomputed on decode, only a Photo
 * UserMedia can ever be sent).
 */
class GroupPayload
{
public:
  /**
   * @brief The most uuids the member and the admin lists, and the most identity cards, one snapshot carries.
   *
   * A bound for the reader of a peer's bytes, far above any group a
   * person runs (a group's add-automatically rule stops at 100): a count
   * above it, or above what the bytes left hold, refuses the snapshot
   * before any list exists (WireList).
   */
  static constexpr int c_maxMembers = 4096;
  /**
   * @brief The most bytes of member cards one snapshot carries: 4 MiB, half the 8 MiB frame.
   *
   * **Deliberately well below the frame**: the frame is refused whole, so
   * a snapshot whose cards outgrew it (a later build's larger cards, kept
   * here at up to 16 KiB each) would make the group unsendable. The other
   * half holds the rest at its largest -- 4096 members' uuids and signed
   * keys, an avatar of about 1 MiB, the trailing aspects. A card left out
   * reaches the receiver as any other: by gossip or a direct link.
   */
  static constexpr qint64 c_maxMemberCardsBytes = 4 * 1024 * 1024;
  /** @brief The most UTF-8 bytes of a signed name kept: a later build's longer one is not carried, and its Name aspect not applied -- GroupTrailingAspect's value cap, the same number on purpose. */
  static constexpr int c_maxSignedNameBytes = GroupTrailingAspect::c_maxValueBytes;

  /** @brief Constructs an empty payload. */
  GroupPayload() = default;

  /** @brief Returns the group's own network uuid. */
  [[nodiscard]] inline const QUuid& uuid() const noexcept;
  /** @brief Sets the group's own network uuid. */
  inline void setUuid( const QUuid& uuid );

  /**
   * @brief Returns the group's display name: signedName() cleaned by this build's rules (TextRules::cleanName()).
   *
   * **Never empty for a group with a uuid**: a name empty, or empty once
   * cleaned, reads as TextRules::groupFallbackName() ("Hive-NNNNNN") --
   * shown only; signedName() still carries the bytes as they travel.
   */
  [[nodiscard]] QString name() const;

  /** @brief The name as set, empty when none -- what a copy into another Group or GroupPayload carries; name() is what is shown. */
  [[nodiscard]] inline const QString& storedName() const noexcept;
  /** @brief Sets the group's display name; signedName() follows it until setSignedName() says otherwise. */
  inline void setName( const QString& name );

  /**
   * @brief The name as its admin signed it, the bytes as they travel: what the Name aspect's signature, the digest and a forward use.
   *
   * **Deliberately kept apart from name()**: a later build may clean a
   * name differently (its own grapheme tables, a longer limit), and a
   * signature over our cleaned copy would fail on every node of ours for
   * ever. Shown is name(); signed, hashed and sent on is this. Empty when
   * setName() was the last word.
   */
  [[nodiscard]] inline const QString& signedName() const noexcept;
  /** @brief Sets signedName(); set after setName(). */
  inline void setSignedName( const QString& signed_name );
  /** @brief Returns the group's own display color as a hex string, or empty if never assigned. Rides nameLastModified() -- see Group::color()'s own comment on why this isn't a fifth independently-versioned aspect. */
  [[nodiscard]] inline const QString& color() const noexcept;
  /** @brief Sets the group's own display color. */
  inline void setColor( const QString& color );
  /** @brief Returns when the name (and color) were last changed, or a null/invalid QDateTime if never recorded. */
  [[nodiscard]] inline const QDateTime& nameLastModified() const noexcept;
  /** @brief Sets when the name (and color) were last changed. */
  inline void setNameLastModified( const QDateTime& dt );

  /** @brief Returns the member set, as each member's own network uuid. */
  [[nodiscard]] inline const QList<QUuid>& memberUuids() const noexcept;
  /** @brief Sets the member set, as each member's own network uuid. */
  inline void setMemberUuids( const QList<QUuid>& uuids );
  /** @brief Returns when the member set was last changed, or a null/invalid QDateTime if never recorded. */
  [[nodiscard]] inline const QDateTime& membersLastModified() const noexcept;
  /** @brief Sets when the member set was last changed. */
  inline void setMembersLastModified( const QDateTime& dt );

  /** @brief Returns the admin set, as each admin's own network uuid. */
  [[nodiscard]] inline const QList<QUuid>& adminUuids() const noexcept;
  /** @brief Sets the admin set, as each admin's own network uuid. */
  inline void setAdminUuids( const QList<QUuid>& uuids );
  /** @brief Returns when the admin set was last changed, or a null/invalid QDateTime if never recorded. */
  [[nodiscard]] inline const QDateTime& adminsLastModified() const noexcept;
  /** @brief Sets when the admin set was last changed. */
  inline void setAdminsLastModified( const QDateTime& dt );

  /** @brief Returns the group's avatar picture; a non-Photo UserMedia is never carried, see class comment. */
  [[nodiscard]] inline const UserMedia& avatar() const noexcept;
  /** @brief Sets the group's avatar picture. */
  inline void setAvatar( const UserMedia& media );
  /** @brief Returns when the avatar was last changed, or a null/invalid QDateTime if never recorded. */
  [[nodiscard]] inline const QDateTime& avatarLastModified() const noexcept;
  /** @brief Sets when the avatar was last changed. */
  inline void setAvatarLastModified( const QDateTime& dt );
  /** @brief Returns the network uuid of whoever last changed the avatar, or a null QUuid if never recorded. */
  /** @brief Sets the network uuid of whoever last changed the avatar. */

  /**
   * @brief Returns the signature of aspect as the sender holds it.
   */
  [[nodiscard]] const GroupAspectSigning::Signature& aspectSignature( GroupAspectSigning::Aspect aspect ) const;
  /** @brief Sets aspectSignature(). */
  void setAspectSignature( GroupAspectSigning::Aspect aspect, const GroupAspectSigning::Signature& signature );

  /** @brief The canonical bytes aspect's signature covers, built from this payload's fields -- the one builder signer and verifier share (GroupAspectSigning). */
  [[nodiscard]] QByteArray aspectBytes( GroupAspectSigning::Aspect aspect ) const;

  /** @brief The members' keys the members aspect signs, one entry per member the signer held keys for. */
  [[nodiscard]] inline const QList<GroupAspectSigning::MemberKeys>& memberKeys() const noexcept;
  /** @brief Sets memberKeys(). */
  inline void setMemberKeys( const QList<GroupAspectSigning::MemberKeys>& member_keys );

  /**
   * @brief The members' identity cards the sender holds, as IdentityCardPayload bytes.
   *
   * Carried undecoded: a card is judged by Core against the keys the
   * members aspect's signer signed, never on the forwarder's word. Sent in
   * full after a change, and on a resync only to a peer that has not had
   * them under the current membersLastModified() (Core::buildGroupPayload()).
   */
  [[nodiscard]] inline const QList<QByteArray>& memberCards() const noexcept;
  /** @brief Sets memberCards(). */
  inline void setMemberCards( const QList<QByteArray>& cards );

  /**
   * @brief The leading cards whose bytes on the wire stay within c_maxMemberCardsBytes; a card past it is left out, the next ones still tried.
   * @param cards Identity cards in the order a snapshot would carry them.
   * @return The cards to carry, in the same order.
   */
  [[nodiscard]] static QList<QByteArray> cardsUnderBudget( const QList<QByteArray>& cards );

  /**
   * @brief The trailing aspects the sender holds, by id, each as its signer set it.
   *
   * **Every one carried, known or not**: an id this build does not read is
   * judged and forwarded like the others, never applied. Bounded on
   * decode (GroupTrailingAspect's limits): an entry past them is dropped,
   * never the payload.
   */
  [[nodiscard]] inline const QMap<quint8, GroupTrailingAspect>& trailingAspects() const noexcept;
  /** @brief Sets trailingAspects(); each entry under its own id. */
  inline void setTrailingAspects( const QMap<quint8, GroupTrailingAspect>& aspects );
  /** @brief The canonical bytes the trailing aspect aspect's signature covers, empty when none is held: GroupTrailingAspect::signedBytes() for this group. */
  [[nodiscard]] QByteArray trailingAspectBytes( quint8 aspect ) const;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed GroupPayload; default-constructed on failure.
   */
  [[nodiscard]] static GroupPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_uuid;
  QString m_name;
  QString m_signedName; /**< Empty: name() is the signed name. */
  QString m_color;
  QDateTime m_nameLastModified;
  QList<QUuid> m_memberUuids;
  QDateTime m_membersLastModified;
  QList<QUuid> m_adminUuids;
  QDateTime m_adminsLastModified;
  UserMedia m_avatar;
  QDateTime m_avatarLastModified;
  GroupAspectSigning::Signature m_aspectSignatures[ static_cast<int>( GroupAspectSigning::Aspect::NumAspects ) ];
  QList<GroupAspectSigning::MemberKeys> m_memberKeys;
  QList<QByteArray> m_memberCards;
  QMap<quint8, GroupTrailingAspect> m_trailingAspects;
};

// Inline Functions
inline const QUuid& GroupPayload::uuid() const noexcept { return m_uuid; }
inline void GroupPayload::setUuid( const QUuid& uuid ) { m_uuid = uuid; }
inline void GroupPayload::setName( const QString& name ) { m_name = name; m_signedName.clear(); }
inline const QString& GroupPayload::storedName() const noexcept { return m_name; }
inline const QString& GroupPayload::signedName() const noexcept { return m_signedName.isEmpty() ? m_name : m_signedName; }
inline void GroupPayload::setSignedName( const QString& signed_name ) { m_signedName = signed_name; }
inline const QString& GroupPayload::color() const noexcept { return m_color; }
inline void GroupPayload::setColor( const QString& color ) { m_color = color; }
inline const QDateTime& GroupPayload::nameLastModified() const noexcept { return m_nameLastModified; }
inline void GroupPayload::setNameLastModified( const QDateTime& dt ) { m_nameLastModified = dt; }
inline const QList<QUuid>& GroupPayload::memberUuids() const noexcept { return m_memberUuids; }
inline void GroupPayload::setMemberUuids( const QList<QUuid>& uuids ) { m_memberUuids = uuids; }
inline const QDateTime& GroupPayload::membersLastModified() const noexcept { return m_membersLastModified; }
inline void GroupPayload::setMembersLastModified( const QDateTime& dt ) { m_membersLastModified = dt; }
inline const QList<QUuid>& GroupPayload::adminUuids() const noexcept { return m_adminUuids; }
inline void GroupPayload::setAdminUuids( const QList<QUuid>& uuids ) { m_adminUuids = uuids; }
inline const QDateTime& GroupPayload::adminsLastModified() const noexcept { return m_adminsLastModified; }
inline void GroupPayload::setAdminsLastModified( const QDateTime& dt ) { m_adminsLastModified = dt; }
inline const UserMedia& GroupPayload::avatar() const noexcept { return m_avatar; }
inline void GroupPayload::setAvatar( const UserMedia& media ) { m_avatar = media; }
inline const QDateTime& GroupPayload::avatarLastModified() const noexcept { return m_avatarLastModified; }
inline void GroupPayload::setAvatarLastModified( const QDateTime& dt ) { m_avatarLastModified = dt; }
inline const QList<GroupAspectSigning::MemberKeys>& GroupPayload::memberKeys() const noexcept { return m_memberKeys; }
inline void GroupPayload::setMemberKeys( const QList<GroupAspectSigning::MemberKeys>& member_keys ) { m_memberKeys = member_keys; }
inline const QList<QByteArray>& GroupPayload::memberCards() const noexcept { return m_memberCards; }
inline void GroupPayload::setMemberCards( const QList<QByteArray>& cards ) { m_memberCards = cards; }
inline const QMap<quint8, GroupTrailingAspect>& GroupPayload::trailingAspects() const noexcept { return m_trailingAspects; }
inline void GroupPayload::setTrailingAspects( const QMap<quint8, GroupTrailingAspect>& aspects ) { m_trailingAspects = aspects; }

Q_DECLARE_METATYPE( GroupPayload )

#endif // MM_GROUPPAYLOAD_H
