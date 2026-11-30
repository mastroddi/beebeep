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


#ifndef MM_PLUGINSESSIONCONTROLPAYLOAD_H
#define MM_PLUGINSESSIONCONTROLPAYLOAD_H

#include "NetworkAddress.h"

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @class PluginSessionControlPayload
 * @brief The typed half of Message::Type::PluginData: what BeeBEEP itself acts on for a plugin session -- start, end, ack.
 *
 * Framed by packPluginData() under PluginDataKind::SessionControl. The
 * invitation and its answer are chat message blocks, never controls. A
 * plugin never sends a control -- its own bytes are a PluginDataPayload.
 * The live-channel material (the sender's UDP
 * endpoints and its direction key) rides here, empty when the mode does
 * not ask for it: the host mints the keys, the plugin never touches them.
 * No codec, no call field: that is the plugin's.
 *
 * **An action or reason past the sentinel is decoded as-is, not
 * refused**: fromByteArray() keeps the raw value and
 * hasKnownAction()/hasKnownReason() say whether this build knows it, so
 * a newer peer's action never makes an older host drop a control it
 * could still answer -- the reader refuses, the payload does not. A
 * deliberate deviation from the rule that an out-of-range enum value
 * refuses the payload, for these two enums only. The direction key is a
 * decode bound like the lists: empty, or exactly 32 bytes.
 *
 * **Format 2** appends ackedSequence(): the receipt of a Durable or
 * Bounded PluginData is the host's own Action::Ack naming the acked
 * sequence, sent at once on delivery -- chosen over a piggyback on the
 * next message because a Bounded play must be acked inside its deadline
 * by a seat that may have nothing to say.
 *
 * **Format 3** appends liveChannelFormat(): the newest LiveChannel
 * header format the sender speaks, told beside its key so that each
 * side seals at the lower of the two -- "an unknown format is dropped"
 * stays the receiver's defence, never how two versions disagree.
 *
 * **Format 5** appends liveChannelReceiverId(): the id under which the
 * sender wants the peer's LiveChannel frames addressed to it, told beside
 * its key (WireGuard's receiver index). 0 is none, and no pair is made
 * with a key that names none.
 *
 * **Format 4** appends ackBitmap(): on an Ack, bit i set says sequence
 * ackedSequence() - 1 - i arrived too, so one Ack settles a burst. A bitmap
 * and not "everything up to N": Fresh data shares the sequences and is
 * never acked, so a cumulative receipt would stall at a lost Fresh one.
 */
class PluginSessionControlPayload
{
public:
  /** @brief What the control says. Explicit values, append-only: sent as a quint8. */
  enum class Action : quint8
  {
    End = 0,     /**< The session is over, reason() says why. */
    Ack = 1,     /**< The host's receipt for a Durable or Bounded PluginData: ackedSequence() names it. */
    Start = 2,   /**< Everybody agreed: the inviter's final participants and chatId, to each of them; acked by an Ack with ackedSequence 0. */
    NumActions   /**< Sentinel one past the last real action -- range check only, never sent. */
  };

  /** @brief Why a session ended. Explicit values, append-only: sent as a quint8. */
  enum class Reason : quint8
  {
    None = 0,        /**< Nothing to say (a Start, an Ack). */
    Declined = 1,    /**< The user refused. */
    Busy = 2,        /**< A live session is already active. */
    Unavailable = 3, /**< The plugin is missing or disabled on this side. */
    Expired = 4,     /**< The invite was not answered in time. */
    Ended = 5,       /**< Ended normally by a participant. */
    Error = 6,       /**< Ended by a failure. */
    NotHere = 7,     /**< The answer to traffic for a session this side holds no record of (lost to a restart, never started here). */
    NoMicrophone = 8, /**< Ended by the side whose microphone could not start. */
    NumReasons       /**< Sentinel one past the last real reason -- range check only, never sent. */
  };

  /**
   * @brief Constructs an empty control: null ids, no action, Reason::None.
   *
   * **Deliberately no real action by default**: hasKnownAction() is false
   * until setAction(), so a control that forgot its action is dropped by the
   * reader rather than ending a session.
   */
  PluginSessionControlPayload() = default;

  // Identifiers

  /** @brief The session this control belongs to. */
  [[nodiscard]] inline const QUuid& sessionId() const noexcept;
  inline void setSessionId( const QUuid& session_id );

  /** @brief The action, as this build's enum; meaningful only when hasKnownAction(). */
  [[nodiscard]] inline Action action() const noexcept;
  inline void setAction( Action action ) noexcept;

  /** @brief The action's raw wire value, whatever it is. */
  [[nodiscard]] inline quint8 rawAction() const noexcept;

  /** @brief True when rawAction() is one of this build's Action values. */
  [[nodiscard]] inline bool hasKnownAction() const noexcept;

  /** @brief The uuid of the chat (a PrivateGroup or a CustomGroup) the session lives in. */
  [[nodiscard]] inline const QUuid& chatId() const noexcept;
  inline void setChatId( const QUuid& chat_id );

  /** @brief The session's participants, the sender included. */
  [[nodiscard]] inline const QList<QUuid>& participants() const noexcept;
  inline void setParticipants( const QList<QUuid>& participants );

  /** @brief The reason, as this build's enum; meaningful only when hasKnownReason(). */
  [[nodiscard]] inline Reason reason() const noexcept;
  inline void setReason( Reason reason ) noexcept;

  /** @brief The reason's raw wire value, whatever it is. */
  [[nodiscard]] inline quint8 rawReason() const noexcept;

  /** @brief True when rawReason() is one of this build's Reason values. */
  [[nodiscard]] inline bool hasKnownReason() const noexcept;

  // Live channel material -- empty when the mode does not ask for it

  /** @brief The sender's UDP endpoints for the session's LiveChannel; empty when the mode has none. */
  [[nodiscard]] inline const QList<NetworkAddress>& liveChannelEndpoints() const noexcept;
  inline void setLiveChannelEndpoints( const QList<NetworkAddress>& endpoints );

  /** @brief The sender's direction key for the LiveChannel (32 bytes, minted by the host); empty when the mode has none. */
  [[nodiscard]] inline const QByteArray& liveChannelDirectionKey() const noexcept;
  inline void setLiveChannelDirectionKey( const QByteArray& key );

  /** @brief For Action::Ack: the sender's sequence number this receipt acknowledges (0 when not an Ack). */
  [[nodiscard]] inline quint32 ackedSequence() const noexcept;
  inline void setAckedSequence( quint32 sequence ) noexcept;

  /** @brief For Action::Ack: bit i set -- sequence ackedSequence() - 1 - i was received too; 0 when not an Ack. */
  [[nodiscard]] inline quint32 ackBitmap() const noexcept;
  inline void setAckBitmap( quint32 bitmap ) noexcept;

  /** @brief The newest LiveChannel header format the sender speaks, told with its material: each side seals at the lower of the two. 0 without material. */
  [[nodiscard]] inline quint8 liveChannelFormat() const noexcept;

  /** @brief The sender's receiver id for this pair: what the frames sent to it carry. 0 without material. */
  [[nodiscard]] inline quint32 liveChannelReceiverId() const noexcept;
  inline void setLiveChannelReceiverId( quint32 receiver_id ) noexcept;
  inline void setLiveChannelFormat( quint8 format ) noexcept;

  /** @brief The persisted/console/log name of action: "End", "Ack", ...; empty for a value this build does not know. */
  [[nodiscard]] static QString actionToString( Action action );

  /** @brief The persisted/console/log name of reason: "None", "Declined", ...; empty for a value this build does not know. */
  [[nodiscard]] static QString reasonToString( Reason reason );

  /**
   * @brief Serializes this payload into its binary network format (the payload's bytes only: packPluginData() adds the kind).
   * @return Versioned binary representation.
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, from unpackPluginData().
   * @param ok Optional output flag, false only if the buffer is truncated, below the oldest readable version, or the direction key is neither empty nor 32 bytes; a list past its bound keeps its first entries and the rest is read past.
   * @return The reconstructed payload; default-constructed on failure.
   */
  [[nodiscard]] static PluginSessionControlPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_sessionId;
  quint8 m_rawAction{ static_cast<quint8>( Action::NumActions ) };
  QUuid m_chatId;
  QList<QUuid> m_participants;
  quint8 m_rawReason{ static_cast<quint8>( Reason::None ) };
  QList<NetworkAddress> m_liveChannelEndpoints;
  QByteArray m_liveChannelDirectionKey;
  quint32 m_ackedSequence{ 0 };
  quint8 m_liveChannelFormat{ 0 };
  quint32 m_ackBitmap{ 0 };
  quint32 m_liveChannelReceiverId{ 0 };
};

inline const QUuid& PluginSessionControlPayload::sessionId() const noexcept { return m_sessionId; }
inline void PluginSessionControlPayload::setSessionId( const QUuid& session_id ) { m_sessionId = session_id; }
inline PluginSessionControlPayload::Action PluginSessionControlPayload::action() const noexcept { return static_cast<Action>( m_rawAction ); }
inline void PluginSessionControlPayload::setAction( Action action ) noexcept { m_rawAction = static_cast<quint8>( action ); }
inline quint8 PluginSessionControlPayload::rawAction() const noexcept { return m_rawAction; }
inline bool PluginSessionControlPayload::hasKnownAction() const noexcept { return m_rawAction < static_cast<quint8>( Action::NumActions ); }
inline const QUuid& PluginSessionControlPayload::chatId() const noexcept { return m_chatId; }
inline void PluginSessionControlPayload::setChatId( const QUuid& chat_id ) { m_chatId = chat_id; }
inline const QList<QUuid>& PluginSessionControlPayload::participants() const noexcept { return m_participants; }
inline void PluginSessionControlPayload::setParticipants( const QList<QUuid>& participants ) { m_participants = participants; }
inline PluginSessionControlPayload::Reason PluginSessionControlPayload::reason() const noexcept { return static_cast<Reason>( m_rawReason ); }
inline void PluginSessionControlPayload::setReason( Reason reason ) noexcept { m_rawReason = static_cast<quint8>( reason ); }
inline quint8 PluginSessionControlPayload::rawReason() const noexcept { return m_rawReason; }
inline bool PluginSessionControlPayload::hasKnownReason() const noexcept { return m_rawReason < static_cast<quint8>( Reason::NumReasons ); }
inline const QList<NetworkAddress>& PluginSessionControlPayload::liveChannelEndpoints() const noexcept { return m_liveChannelEndpoints; }
inline void PluginSessionControlPayload::setLiveChannelEndpoints( const QList<NetworkAddress>& endpoints ) { m_liveChannelEndpoints = endpoints; }
inline const QByteArray& PluginSessionControlPayload::liveChannelDirectionKey() const noexcept { return m_liveChannelDirectionKey; }
inline void PluginSessionControlPayload::setLiveChannelDirectionKey( const QByteArray& key ) { m_liveChannelDirectionKey = key; }
inline quint8 PluginSessionControlPayload::liveChannelFormat() const noexcept { return m_liveChannelFormat; }
inline void PluginSessionControlPayload::setLiveChannelFormat( quint8 format ) noexcept { m_liveChannelFormat = format; }
inline quint32 PluginSessionControlPayload::ackedSequence() const noexcept { return m_ackedSequence; }
inline void PluginSessionControlPayload::setAckedSequence( quint32 sequence ) noexcept { m_ackedSequence = sequence; }
inline quint32 PluginSessionControlPayload::ackBitmap() const noexcept { return m_ackBitmap; }
inline quint32 PluginSessionControlPayload::liveChannelReceiverId() const noexcept { return m_liveChannelReceiverId; }
inline void PluginSessionControlPayload::setLiveChannelReceiverId( quint32 receiver_id ) noexcept { m_liveChannelReceiverId = receiver_id; }
inline void PluginSessionControlPayload::setAckBitmap( quint32 bitmap ) noexcept { m_ackBitmap = bitmap; }

Q_DECLARE_METATYPE( PluginSessionControlPayload )

#endif // MM_PLUGINSESSIONCONTROLPAYLOAD_H
