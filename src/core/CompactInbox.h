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


#ifndef MM_COMPACTINBOX_H
#define MM_COMPACTINBOX_H

#include "CompactReassembler.h"
#include "CompactShortId.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QUuid>

#include <optional>

class CompactBeepPayload;
class CompactPairKeysCache;
class CompactPublicPayload;
class CompactSealedPayload;
class CompactSignedPayload;
class CompactTaggedPayload;

/**
 * @class CompactInbox
 * @brief Turns a compact envelope delivered to this device into a fact about one contact: a text, a beep, an ack or a presence.
 *
 * Whatever a narrow link hands over may be for somebody else -- a mesh
 * relay cannot tell -- so every envelope comes here and most are dropped:
 * * **Sealed**: each contact's tag is tried (a hint), the GCM check of a
 *   match decides; the sender is the contact whose pinned key opened it.
 * * **Signed**: the short id of `from` picks the contacts whose pinned
 *   signing key gives it, and the signature decides; `to` must be this
 *   installation's short id for a text or an ack, null for a beep or a
 *   presence. A stranger's packet verifies with nobody and is dropped.
 * * **Tagged**: each contact's slot is tried; only a presence travels so.
 * * **Fragment**: pieces wait in a CompactReassembler keyed by the group
 *   alone (on a mesh the pieces of one message come over different links),
 *   and the whole goes through the same steps -- **never a Public one**,
 *   which is written whole so that every relay sees what it is.
 * * **Public** and **PublicUrgent**, to whoever hears them (PublicListening):
 *   a person's beep, verified by the key it carries; its slots, tried for
 *   each contact, say whether a contact wrote it (Fact::user) or a stranger
 *   (a null user) -- a contact's is heard always, a stranger's only while
 *   hearsStrangers, a stranger's call for help (PublicUrgent) while
 *   hearsSos, whatever hearsStrangers says. A venue's announcement only while hearsVenues, and only
 *   when BeeBEEP's announcer key authorised the key that signed it. Each
 *   is dropped before any signature is checked when nothing would take it.
 * * **Blocked** people (setBlocked()) are nobody's contact here: their
 *   Sealed, Signed and Tagged envelopes open with no key. Their keys are
 *   kept for one thing, to know their slot in a Public beep and drop it: it
 *   would otherwise be a stranger's, shown under the name it carries. A
 *   call for help of theirs is heard as a stranger's.
 *
 * **Nobody is minted from the air**: a fact names a contact given to
 * setContact(), so the caller maps it to a user it already has, or, from a
 * Public envelope only, nobody: a stranger known by the key it signed with. A text's or
 * a beep's QUuid is CompactMessageUuid's, the same at both ends -- a text's
 * from the pair (fromPeer()), a beep's from its sender's public key
 * (derive()): a copy that arrives twice (two paths, a resend) is one
 * message, and the caller acks it every time. A presence whose time slot is older than the last one
 * accepted from that contact is stale and dropped.
 *
 * **Deliberately each content in its own envelopes only** (a beep Signed, a
 * presence Tagged or Signed, a text or an ack Sealed or Signed): anything
 * else is a sender this build does not understand, ignored like an unknown
 * content kind.
 *
 * **Pure**: the caller passes the clock; nothing runs on its own.
 */
class CompactInbox
{
public:
  /** @brief A person this installation can hear: the uuid it knows them by and their two pinned keys. */
  struct Contact
  {
    QUuid user;
    QByteArray identityKey; // X25519, 32 bytes: Sealed and Tagged
    QByteArray signingKey;  // Ed25519, 32 bytes: Signed, and a beep's derived uuid
  };

  /** @brief A person blocked on this installation: only their public beep's slot is looked for. */
  struct Blocked
  {
    QUuid user;
    QByteArray identityKey; // X25519, 32 bytes
  };

  /** @brief What an envelope said, and who said it. */
  struct Fact
  {
    enum class Kind
    {
      Text,
      Beep,
      Ack,
      Presence,
      PublicBeep,   /**< A person's beep in a Public envelope: user is the contact whose slot matched, null for a stranger. */
      Announcement  /**< A venue's authorised announcement: user is null. */
    };

    Kind kind{ Kind::Text };
    QUuid user;
    int hopsLeft{ 0 };

    // Text and Beep
    quint32 messageId{ 0 };
    QUuid messageUuid;
    quint32 sentAtSecs{ 0 };
    QString text;

    // Ack
    QList<quint32> messageIds;

    // Presence
    quint64 timeSlot{ 0 };
    quint16 validityMinutes{ 0 };
    QByteArray beaconId;
    std::optional<int> presenceHopLimit; // the hop byte its sender wrote; empty from a sender before it

    // PublicBeep and Announcement (messageUuid, sentAtSecs -- the envelope's, signed -- and text above)
    bool isUrgent{ false };   // a call for help: PublicUrgent
    QByteArray senderKey;     // the Ed25519 key the envelope carried: a person's session key, a venue's own
    QString senderName;       // as it arrived: the caller cleans it as any name
    quint16 validSecs{ 0 };   // Announcement: how long it stands from sentAtSecs, uncapped
    quint8 role{ 0 };         // Announcement: the sender's UserRole value
    quint32 expiryAtSecs{ 0 }; // Announcement: when its authorisation ends, for the caller to judge
    quint32 serial{ 0 };       // Announcement: its authorisation's serial
  };

  /** @brief What this device takes from Public envelopes, besides its contacts' beeps (always). **Deliberately bare camelCase fields**: a plain data holder. */
  struct PublicListening
  {
    bool hearsStrangers{ false }; // a stranger's ordinary beep
    bool hearsSos{ true };        // a stranger's call for help, whatever hearsStrangers says: only an administrator turns it off
    bool hearsVenues{ false };    // a venue's announcement
    QByteArray announcerKey;      // BeeBEEP's announcer Ed25519 key; empty: no announcement is authorised
  };

  /**
   * @brief Constructs an inbox with no contact.
   * @param keys The pair keys of every contact, shared with whoever seals and tags; removeContact() forgets there too.
   * @param local_signing_key This installation's Ed25519 signing key: a Signed text or ack must be addressed to its short id.
   * @param max_pieces The link's most pieces a message.
   */
  CompactInbox( CompactPairKeysCache& keys, const QByteArray& local_signing_key, int max_pieces );

  CompactInbox( const CompactInbox& ) = delete;
  CompactInbox& operator=( const CompactInbox& ) = delete;
  CompactInbox( CompactInbox&& ) = delete;
  CompactInbox& operator=( CompactInbox&& ) = delete;

  /** @brief Adds a contact or replaces one with the same uuid; false (nothing changed) for a null uuid or a key that is not 32 bytes. */
  [[nodiscard]] bool setContact( const Contact& contact );

  /** @brief Forgets a contact and its pair keys. */
  void removeContact( const QUuid& user );

  /**
   * @brief Makes contacts the whole list: those absent are removed with their pair keys, the new and the changed set, the unchanged left as they are.
   * @return How many of contacts were refused by setContact(); none of them is kept.
   */
  int replaceContacts( const QList<Contact>& contacts );

  /**
   * @brief Makes blocked the whole list of the people whose public beeps are dropped; one with a null uuid or a key that is not 32 bytes is left out.
   *
   * Called after replaceContacts() with the same moment's list: whoever is a contact too counts as a contact.
   */
  void setBlocked( const QList<Blocked>& blocked );

  [[nodiscard]] inline qsizetype contactCount() const noexcept;

  /** @brief Sets what Public envelopes this device takes; nothing but its contacts' beeps until called. */
  void setPublicListening( const PublicListening& listening );
  [[nodiscard]] inline const PublicListening& publicListening() const noexcept;

  /** @brief How long a fragmented message's pieces wait and how many messages wait at once (CompactReassembler::setLimits()). */
  void setReassemblyLimits( qint64 hold_msecs, int max_groups ) noexcept;

  /**
   * @brief Takes one envelope delivered to this device.
   * @param envelope The envelope, as the link carried it (untrusted).
   * @param hops_left The hops it had left when it arrived; 0 where the link has none.
   * @param now_msecs The clock, monotonic milliseconds.
   * @return The fact; none when the envelope is a piece still waiting, for somebody else, a stranger's or stale.
   */
  [[nodiscard]] std::optional<Fact> receive( const QByteArray& envelope, int hops_left, qint64 now_msecs );

  /** @brief Drops the pieces waiting too long at now_msecs. */
  void expire( qint64 now_msecs );

  /** @brief How many fragmented messages wait for pieces. */
  [[nodiscard]] inline qsizetype pendingFragments() const noexcept;

private:
  [[nodiscard]] std::optional<Fact> receiveWhole( const QByteArray& envelope, int hops_left );
  [[nodiscard]] std::optional<Fact> receiveSealed( const CompactSealedPayload& sealed, int hops_left );
  [[nodiscard]] std::optional<Fact> receiveSigned( const CompactSignedPayload& signed_payload, int hops_left );
  [[nodiscard]] std::optional<Fact> receiveTagged( const CompactTaggedPayload& tagged, int hops_left );
  [[nodiscard]] std::optional<Fact> receivePublic( const CompactPublicPayload& public_payload, int hops_left );
  [[nodiscard]] std::optional<Fact> receivePublicBeep( const CompactPublicPayload& public_payload, int hops_left );
  /** True when one of the blocked wrote beep, signed by sender_key. */
  [[nodiscard]] bool isFromBlocked( const CompactBeepPayload& beep, const QByteArray& sender_key );
  [[nodiscard]] std::optional<Fact> receiveAnnouncement( const CompactPublicPayload& public_payload, int hops_left );
  [[nodiscard]] std::optional<Fact> factOf( const Contact& contact, quint8 content_kind, const QByteArray& content, int hops_left );

  CompactPairKeysCache& m_keys;
  CompactShortId m_localId;
  CompactReassembler m_reassembler;
  QHash<QUuid, Contact> m_contacts;
  QHash<QUuid, Blocked> m_blocked; // never a user of m_contacts
  QHash<CompactShortId, QList<QUuid>> m_usersBySigningId; // a list: two keys may share a short id
  QHash<QUuid, quint64> m_lastPresenceSlot;
  PublicListening m_publicListening;
};

// Inline Functions
inline qsizetype CompactInbox::contactCount() const noexcept { return m_contacts.size(); }
inline const CompactInbox::PublicListening& CompactInbox::publicListening() const noexcept { return m_publicListening; }
inline qsizetype CompactInbox::pendingFragments() const noexcept { return m_reassembler.pendingGroups(); }

#endif // MM_COMPACTINBOX_H
