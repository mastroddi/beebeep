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

#ifndef MM_IDENTITYCARDSPAYLOAD_H
#define MM_IDENTITYCARDSPAYLOAD_H

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @class IdentityCardsPayload
 * @brief Network payload carried by a Message::Type::IdentityCards message: the identity cards an IdentityCardRequest asked for.
 *
 * Each card travels as the bytes its owner signed (IdentityCardPayload),
 * never rebuilt by the peer handing it over: that peer can choose which
 * cards to give, never what a card says. A uuid asked for with no card
 * held is simply absent -- **deliberately no "not found" entry**: the
 * asker has nothing to do with one but wait for the next chance.
 */
class IdentityCardsPayload
{
public:
  /** @brief Constructs an empty answer. */
  IdentityCardsPayload() = default;

  /**
   * @brief Constructs an answer carrying cards.
   * @param cards Each an IdentityCardPayload's bytes as its owner signed them, at most maxCards() of them.
   */
  explicit IdentityCardsPayload( const QList<QByteArray>& cards );

  /** @brief The cards, as their owners signed them; each still to be decoded and verified. */
  [[nodiscard]] inline const QList<QByteArray>& cards() const noexcept;

  /** @brief How many cards over maxCardBytes() fromByteArray() read past: not in cards(), the rest of the answer kept. */
  [[nodiscard]] inline int skippedCards() const noexcept { return m_skippedCards; }

  /**
   * @brief Whether payload_bytes, an IdentityCards message's data, carry exactly one card, owner_uuid's own.
   *
   * The one message a relay carries in clear (it carries the key a seal would
   * need). A hop and a sender check the shape only; the recipient verifies
   * the card's signature too, with the key the card carries.
   * @param payload_bytes The message's data, as received or about to leave.
   * @param owner_uuid The envelope's origin.
   * @param verify_signature Whether the card must also be signed by the key it carries (IdentityCardPayload::verifySelf()).
   */
  [[nodiscard]] static bool carriesOnlyOwnCardOf( const QByteArray& payload_bytes, const QUuid& owner_uuid, bool verify_signature );

  /** @brief The most cards one answer carries, and what a reader accepts. */
  [[nodiscard]] static qsizetype maxCards() noexcept;

  /**
   * @brief The longest card a reader keeps, in bytes: many times a real one, room for what a later card appends.
   *
   * The one cap of a card everywhere: a reader skips a longer one, and no card over it is kept, stored or forwarded.
   */
  [[nodiscard]] static qsizetype maxCardBytes() noexcept;

  /**
   * @brief The most card bytes one answer carries: what splitUnderBudget() is given by Core.
   *
   * **A budget in bytes, not a count**: maxCards() cards of maxCardBytes()
   * each would fill a whole frame before the message and the envelope
   * around them, so an answer that big goes as several messages instead.
   * An eighth of the frame, whatever the cards' real size.
   */
  [[nodiscard]] static qsizetype maxAnswerBytes() noexcept;

  /**
   * @brief Splits cards, in order, into the answers that carry them: each under budget_bytes, at least one even when cards is empty.
   * @param cards The cards to hand over.
   * @param budget_bytes The most card bytes (each with its length prefix) one answer carries; a single card over it still goes, alone.
   * @return One list per IdentityCards message.
   */
  [[nodiscard]] static QList<QList<QByteArray>> splitUnderBudget( const QList<QByteArray>& cards, qsizetype budget_bytes );

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated or carries more than maxCards() cards; a card longer than maxCardBytes() is skipped (skippedCards()).
   * @return Reconstructed IdentityCardsPayload; default-constructed on failure.
   */
  [[nodiscard]] static IdentityCardsPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<QByteArray> m_cards;
  int m_skippedCards = 0; /**< See skippedCards(). */
};

// Inline Functions
inline const QList<QByteArray>& IdentityCardsPayload::cards() const noexcept { return m_cards; }

Q_DECLARE_METATYPE( IdentityCardsPayload )

#endif // MM_IDENTITYCARDSPAYLOAD_H
