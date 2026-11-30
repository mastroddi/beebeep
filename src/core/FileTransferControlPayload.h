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

#ifndef MM_FILETRANSFERCONTROLPAYLOAD_H
#define MM_FILETRANSFERCONTROLPAYLOAD_H

#include <QByteArray>
#include <QMetaType>
#include <QUuid>

/**
 * @class FileTransferControlPayload
 * @brief Network payload carried by a Message::Type::FileTransferControl message.
 *
 * One payload, five actions (Reject/Pause/Resume/Cancel/Unavailable), rather than
 * five near-identical Message::Types -- each is a pure "change this
 * transfer's state, no data beyond which state" message, exactly the
 * shape this codebase already gives one payload with a Kind/action
 * discriminator elsewhere (see ChatMessageChangeAckPayload::Kind).
 * Correlated by messageId, the announcing ChatMessage's own
 * messageUuid() -- Core::onFileTransferControlMessageReceived() shows
 * what each does to the local FileTransferRecord: Reject marks the
 * offer declined, Pause stops the stream but keeps the row resumable,
 * Resume only synchronizes state (the bytes restart with a fresh
 * FileTransferRequest), Cancel abandons the transfer and deletes the
 * partial file, Unavailable (sender to receiver) says the file can no
 * longer be sent and ends the receiver's row for good.
 */
class FileTransferControlPayload
{
public:
  /**
   * @enum Action
   * @brief What state change this control message is requesting.
   */
  enum class Action : quint8 {
    Reject = 0, /**< Receiver declines an offer -- see FileTransferState::Rejected. */
    Pause  = 1, /**< Either side asks to stop short of Completed, keeping the partial file/record -- see FileTransferState::Paused. */
    Resume = 2, /**< Either side asks to resume a Paused transfer -- in practice followed by a fresh FileTransferRequest, this action alone only updates local state/UI. */
    Cancel = 3, /**< Either side asks to abandon the transfer outright, deleting the partial file and its record -- see FileTransferState::Canceled. */
    Unavailable = 4, /**< Sender to receiver: the file can no longer be sent (gone, changed, or the message deleted); the receiver's row ends Failed for good, Reason::NoLongerAvailable. */
    NumActions /**< Sentinel one past the last real action; deliberately no explicit value so it always auto-tracks however many are listed above. Never itself a real action -- used only to range-check a value decoded from the wire (see fromByteArray()). */
  };

  /**
   * @enum Reason
   * @brief Why a Reject was sent -- meaningless for every other Action, but always present on the wire (see toByteArray()).
   *
   * (a) the user explicitly declined the offer, (b) local app
   * preferences/policy blocked it outright before ever asking the user,
   * (c) a local system error occurred (disk full, I/O failure, etc.);
   * and later (d) the receiver already has the file, (e) is already
   * downloading it, or (f) still has an undecided offer of it, all
   * decided by content hash, and (g) the receiver's administrator does
   * not allow files of its type there. (b) is then only "accepts no
   * files": the sender words (g) apart. (h) a 5.x recipient refused it
   * by its settings, without saying which: only the legacy bridge
   * names it, so a 6.x peer never sends it. **Deliberately no finer-grained reason for
   * (c)**: the real detail (which error, how much space was needed, ...)
   * can leak information about the local system/filesystem, so it never
   * leaves this installation -- the rejecting side keeps it on its own
   * Receive record (FileTransferRecord::rejectReason) and says it there
   * instead. (a)/(b) carry no such privacy concern and
   * are sent as-is. **(g) leaks nothing either, unlike (c)**: the type is
   * the sender's own file's, so the extension is never sent -- the sender
   * words it from its own row's file name.
   */
  enum class Reason : quint8 {
    UserDeclined       = 0, /**< The user explicitly rejected the offer. */
    LocalPolicyBlocked = 1, /**< Local preferences/policy blocked it before the user was ever asked (e.g. file transfers disabled). */
    LocalError         = 2, /**< A local system error occurred; deliberately generic -- see this enum's own class comment. */
    AlreadyReceived    = 3, /**< The receiver already downloaded a file with this content and still has it where it saved it. */
    AlreadyDownloading = 4, /**< The receiver is already downloading a file with this content (accepted, running or paused). */
    AwaitingDecision   = 5, /**< The receiver already has an offer of a file with this content, and has not decided yet whether to download it. */
    NoLongerAvailable  = 6, /**< Carried by Action::Unavailable: the sender has the file no more; kept on the receiver's row, which no retry reopens. */
    FileTypeNotAllowed = 7, /**< The receiver's administrator allows no file of this type there (beebeep.rc's allowed file types); never asked, never downloaded. */
    LegacyPolicy       = 8, /**< A 5.x recipient refused it by its settings ("policy"): transfers disabled, its ShareBox off or a type it refuses, which one unsaid. Set by the legacy bridge alone. */
    SourceChanged      = 9, /**< Kept on the sender's own row, never sent: the person's original was edited after the offer, so nothing was sent (the receiver is told NoLongerAvailable); the bubble offers to send it as it is now. */
    NumReasons /**< Sentinel one past the last real reason; deliberately no explicit value so it always auto-tracks however many are listed above. Never itself a real reason -- used only to range-check a value decoded from the wire (see fromByteArray()). */
  };

  /** @brief Constructs an empty (invalid) payload. */
  FileTransferControlPayload() = default;

  /**
   * @brief Constructs a control message for an existing transfer.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param action What state change is being requested.
   * @param reason Why, when action is Reject -- ignored (but still carried on the wire) for every other action.
   */
  explicit FileTransferControlPayload( const QUuid& message_id, Action action, Reason reason = Reason::UserDeclined );

  /** @brief Returns the announcing ChatMessage's own messageUuid(). */
  [[nodiscard]] inline const QUuid& messageId() const noexcept;

  /** @brief Sets the announcing ChatMessage's own messageUuid(). */
  inline void setMessageId( const QUuid& message_id ) noexcept;

  /** @brief Returns what state change this control message is requesting. */
  [[nodiscard]] inline Action action() const noexcept;

  /** @brief Sets what state change this control message is requesting. */
  inline void setAction( Action action ) noexcept;

  /** @brief Returns why a Reject was sent; meaningless for every other action(). */
  [[nodiscard]] inline Reason reason() const noexcept;

  /** @brief Sets why a Reject is being sent; meaningless for every other action(). */
  inline void setReason( Reason reason ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed, of an unsupported version, or carries an out-of-range Action; an out-of-range Reason (a newer build's) reads as LocalError.
   * @return Reconstructed FileTransferControlPayload; default-constructed on failure.
   */
  [[nodiscard]] static FileTransferControlPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageId;
  Action m_action{ Action::Pause };
  Reason m_reason{ Reason::UserDeclined };
};

// Inline Functions

inline const QUuid& FileTransferControlPayload::messageId() const noexcept { return m_messageId; }
inline void FileTransferControlPayload::setMessageId( const QUuid& message_id ) noexcept { m_messageId = message_id; }

inline FileTransferControlPayload::Action FileTransferControlPayload::action() const noexcept { return m_action; }
inline void FileTransferControlPayload::setAction( Action action ) noexcept { m_action = action; }

inline FileTransferControlPayload::Reason FileTransferControlPayload::reason() const noexcept { return m_reason; }
inline void FileTransferControlPayload::setReason( Reason reason ) noexcept { m_reason = reason; }

Q_DECLARE_METATYPE( FileTransferControlPayload )
Q_DECLARE_METATYPE( FileTransferControlPayload::Action )
Q_DECLARE_METATYPE( FileTransferControlPayload::Reason )

#endif // MM_FILETRANSFERCONTROLPAYLOAD_H
