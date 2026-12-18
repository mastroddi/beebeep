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

#ifndef MM_FILETRANSFERCONTROLLER_H
#define MM_FILETRANSFERCONTROLLER_H

#include "AttachmentForwardSource.h"
#include "ChatForwardItem.h"
#include "CoreTypes.h"
#include "ForwardedAttachmentOrigin.h"
#include "SmartAttachmentQuality.h"
#include "VaultKind.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QUuid>

#include <functional>
#include <optional>

class CoreClient;
class QSettings;
class ScreenshotTaker;
class VoiceRecorder;

/**
 * @class FileTransferController
 * @brief QML-facing action surface for the file transfer engine.
 *
 * A thin QObject taking a Core& it does not own (constructed and wired in
 * src/app/Main.cpp, the sole composition root), same shape as
 * AppController. Deliberately the *only* place
 * sendFile()/acceptFileTransfer()/rejectFileTransfer()/pauseFileTransfer()/
 * resumeFileTransfer()/cancelFileTransfer() are wrapped for QML -- both
 * MessageBubble.qml (via ChatMessageListModel's own attachment roles) and
 * FileTransfersScreen.qml (via FileTransferListModel) call into this one
 * controller rather than duplicating these wrappers in two model classes.
 *
 * Holds no state of its own but one switch -- every method is a direct
 * pass-through to the matching Core method, keyed by the messageId (and,
 * where ambiguous, peerUuid) the caller already has from whichever model
 * role it read.
 *
 * **convertUnreadablePictures** (`[FileTransfer] ConvertUnreadablePictures`,
 * Settings > Preferences, on by default): a picture a recipient cannot read
 * goes as WebP. **Deliberately the interface's setting**, read here and
 * handed to Core as a fact with each picture: the conversion is the
 * interface's, which links the decoders, and the console's send_file,
 * Core's own, never converts. Off, the picture goes as it is.
 */
class FileTransferController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool convertUnreadablePictures READ convertsUnreadablePictures WRITE setConvertUnreadablePictures NOTIFY convertUnreadablePicturesChanged )
  Q_PROPERTY( int maxStagedFiles READ maxStagedFiles CONSTANT )

public:
  /**
   * @brief Constructs the controller and relays Core's own transient file-transfer signals.
   * @param core_client The door to Core, whose published users and groups it reads; must outlive this controller.
   * @param settings Where convertUnreadablePictures is kept; nullptr: on, never kept.
   * @param parent Optional QObject parent.
   */
  explicit FileTransferController( CoreClient& core_client, QSettings* settings = nullptr, QObject* parent = nullptr );

  /** @brief Whether a picture a recipient cannot read goes converted to WebP: `[FileTransfer] ConvertUnreadablePictures`, true unless set. */
  [[nodiscard]] bool convertsUnreadablePictures() const;
  void setConvertUnreadablePictures( bool convert );

  /**
   * @brief Offers a local file as an attachment to chat_id -- see Core::sendFile().
   *
   * Takes a QUrl, not a QString: QML's own FileDialog.selectedFile is a
   * url, and Core::sendFile() needs a plain local filesystem path -- same
   * QUrl::toLocalFile() translation AppController::updateAvatar() already
   * does at this exact QML-facing boundary.
   * Asked of Core, fire-and-forget: a chat where nobody accepts files
   * surfaces via fileTransferWarning(), a later failure via
   * fileTransferError(); the chat with all contacts, which offers no
   * attach button, and a file that cannot be read are Core's log line.
   *
   * **A picture may go reduced or converted**: Core is asked first
   * (Core::attachmentQualityFor(), with the types this device's image
   * readers take and the switch); when it says so, BluetoothPhotoReducer
   * makes the reduced copy, offered with its flag, or PictureConverter the
   * WebP a recipient can read, offered as any file -- off the GUI thread,
   * into a folder of their own under the system's temporary folder.
   * Unreadable after all, the original goes, as it would have.
   */
  Q_INVOKABLE void sendFile( VNumber chat_id, const QUrl& file_url );

  /** @brief Sends the files as one action, in their order: at most one same-file question for all of them. */
  Q_INVOKABLE void sendFiles( VNumber chat_id, const QList<QUrl>& file_urls );

  /**
   * @brief The person's answer to sameFileQuestionAsked() -- see Core::answerSameFileQuestion().
   * @param action_id The question's action, as QML holds it.
   * @param chat_id The question's chat.
   * @param cancel_previous True: the files held go and the earlier sends are cancelled. False: the files held are dropped.
   */
  Q_INVOKABLE void answerSameFileQuestion( const QString& action_id, VNumber chat_id, bool cancel_previous );

  /**
   * @brief Forwards messages to chat_id, in their order: ChatMessageListModel::forwardEntryFor()'s maps, a text or an attachment each.
   *
   * **One at a time for each chat, the chats independent of each other**: a text leaves at once and a file only once
   * hashed, perhaps reduced first, so the next waits until the one before is in the chat. A file Core refuses or cannot
   * find ends its turn: the ones after it go on. Runs of texts stay one call, so Core keeps their ids with one write.
   */
  Q_INVOKABLE void forwardMessages( VNumber chat_id, const QVariantList& messages );

  /**
   * @brief Why files dragged over chat_id could not be sent there, as a code the screen words -- or an empty string when they can (FileDropArea.qml).
   *
   * The refusals are exactly where the attach button leads nowhere: the
   * chat with all contacts takes no attachments ("defaultChat"), a group
   * we are no longer in, or one still waiting for its first acceptance,
   * has nobody to send to ("noRecipients"). Then the urls themselves: a
   * folder is not a chat attachment ("folder"), and a non-local url -- a
   * link dragged from a browser -- is not a file ("notLocal"):
   * **refused, deliberately not pasted as text**, since the drop is the
   * file gesture and a link belongs in the composer. An empty list is
   * refused too ("noFiles").
   * @param chat_id The chat the files would go to.
   * @param urls What the drag carries, as QML's drag.urls gives it.
   */
  [[nodiscard]] Q_INVOKABLE QString dropRefusal( VNumber chat_id, const QList<QUrl>& urls ) const;

  /**
   * @brief The most files that wait in a chat's strip at once: thirty.
   *
   * **Deliberately the gallery's one pick** (MediaPicker::c_maxItems,
   * WhatsApp's own limit): a pick that works today is never cut by the
   * strip it lands in. Pictures held in memory keep their own lower bound,
   * ScreenshotTaker::c_maxHeld, for the memory they take.
   */
  static constexpr int c_maxStagedFiles = 30;
  [[nodiscard]] int maxStagedFiles() const noexcept { return c_maxStagedFiles; }

  /**
   * @brief The address of the file or folder at path: what QML gives whatever takes a URL.
   *
   * **Deliberately the only way QML makes one**: "file://" joined with a path
   * makes another file of a name with a "#" or a "%20" in it -- not found, or
   * the file of that other name sent in its place.
   */
  [[nodiscard]] Q_INVOKABLE static QUrl fileUrl( const QString& path );

  /**
   * @brief What of urls may wait in a chat's strip, in their order: `{ path, name, url, picture }` for each file on this computer the administrator's file types allow.
   *
   * A drop, a paste of files and "Send a file" all stage through it, once
   * dropRefusal() has let them through: a refused file never enters the
   * strip. `picture` says whether the strip can draw it (an image type Qt
   * reads, by its extension: nothing of the file is read here); else the
   * strip shows a file's card.
   */
  [[nodiscard]] Q_INVOKABLE QVariantList stageableFiles( const QList<QUrl>& urls ) const;

  /** @brief Whether the administrator's file types let file_name be sent and received here: the one rule, read from the state Core published. */
  [[nodiscard]] bool allowsFileType( const QString& file_name ) const;

  /**
   * @brief What the administrator's file types say of the first of urls they refuse, translated; empty when they refuse none.
   *
   * The drop overlay's words for dropRefusal()'s "fileType". The decision
   * is Core's policy, read from the state it published, never the
   * interface's own.
   */
  [[nodiscard]] Q_INVOKABLE QString fileTypeRefusal( const QList<QUrl>& urls ) const;

  /**
   * @brief Why a picture pasted into chat_id could not wait in its strip: dropRefusal()'s "defaultChat" or "noRecipients", "blocked" when the administrator's file types refuse every format a held picture can take (ScreenshotTaker::heldExtension() empty) -- or an empty string when it can.
   *
   * At the paste: a picture never waits in the strip for a Send that Core
   * would refuse.
   */
  [[nodiscard]] Q_INVOKABLE QString pastedImageRefusal( VNumber chat_id ) const;

  /** @brief "PDF files cannot be transferred on this computer." for file_name, translated: a received file's bubble when this computer refused its type. */
  [[nodiscard]] Q_INVOKABLE QString fileTypeRefusalOf( const QString& file_name ) const;

  /** @brief "PDF files cannot be transferred on Massimo's computer." for one's own file_name, translated: a recipient's administrator refused its type. */
  [[nodiscard]] Q_INVOKABLE QString fileTypeRefusalThere( const QString& file_name, const QString& peer_name ) const;

  /**
   * @brief The file picker's filters: the administrator's types alone, or none when every file is allowed.
   *
   * **Deliberately none when the list allows files without an
   * extension**: no filter names them, and one that hid them would refuse
   * what the administrator allowed. Core refuses whatever the picker shows
   * and the list does not take.
   */
  [[nodiscard]] Q_INVOKABLE QStringList pickerNameFilters() const;

  /** @brief Settings > Preferences' "Allowed file types": "PDF, DOCX", plus "files without an extension" when allowed, translated; empty when every file is allowed (the row says "All"). */
  [[nodiscard]] Q_INVOKABLE QString allowedFileTypes() const;
  /** @brief True while beebeep.rc gives a list of file types: Preferences' "Allowed file types" is the administrator's, marked so. */
  [[nodiscard]] Q_INVOKABLE bool fileTypesRestricted() const;

  /**
   * @brief Offers the voice note VoiceRecorder holds as token to chat_id, from its bytes -- see Core::sendCreatedFile().
   * @param chat_id A private or group chat; the Default Chat takes no files.
   *
   * **Taken from the recorder, never a file**: the note goes into the vault
   * and is served from there, as recorded, to every recipient: the WAV a
   * BeeBEEP 5.x plays is made by the bridge, never here.
   * @param token What VoiceRecorder::finished() reported; a token not held sends nothing (logged).
   * @param duration_ms The recording's own measured duration in milliseconds.
   * @param waveform The recording's bar amplitudes, as VoiceRecorder::finished() reported them (an ArrayBuffer on the QML side); empty for none.
   * Fire-and-forget, as sendFile().
   */
  Q_INVOKABLE void sendVoiceMessage( VNumber chat_id, const QUuid& token, qint64 duration_ms, const QByteArray& waveform = QByteArray() );

  /**
   * @brief The most UTF-8 a text or a code sent as a file may be: 4 MiB, far past any text typed or pasted, far below what memory and the vault take at once.
   *
   * **A bound because it is built in memory**: the whole text is held
   * twice for a moment (QString and its UTF-8) and goes into the vault as
   * one row. Past it, sendTextAsFile()/sendCodeAsFile() refuse and the
   * screen says "Too long to send as a file.", the text kept.
   */
  static constexpr qint64 c_maxCreatedTextBytes = 4 * 1024 * 1024;

  /**
   * @brief Offers text as a .txt attachment to chat_id -- the composer's "Send as file" for a text over TextRules::c_maxChatTextLength.
   *
   * **Never written to disk**: its UTF-8 bytes go to Core::sendCreatedFile()
   * (VaultKind::Text) as "text-<date>_<time>.txt" (createdTextFileName()),
   * vaulted and served from there.
   * @return False, nothing offered, when its UTF-8 is over c_maxCreatedTextBytes; else true, and sentAsFile() says whether Core offered it -- the composer clears the text on that, never before.
   */
  Q_INVOKABLE bool sendTextAsFile( VNumber chat_id, const QString& text );

  /**
   * @brief Offers code as a file to chat_id -- the code screen's "Send as a file" for a code too long to read as a block.
   *
   * As sendTextAsFile() (VaultKind::Code), the file named
   * "snippet-<date>_<time>" with the extension its language suggests
   * (ChatTextFormat::fileExtensionFor(): "py" for Python, "txt" when not
   * told or not known), so the receiver's system opens it in the right
   * program. Its line endings are LF, as a code message's.
   * @return False when over c_maxCreatedTextBytes; else true, answered by sentAsFile().
   */
  Q_INVOKABLE bool sendCodeAsFile( VNumber chat_id, const QString& code, const QString& language );

  /**
   * @brief Offers the screenshot ScreenshotTaker holds under token to chat_id, from its bytes (VaultKind::Screenshot): vaulted and served from there, never a file.
   *
   * The taker lets it go here (ScreenshotTaker::takeHeld()). Nothing for a
   * token it no longer holds, or without a taker.
   */
  Q_INVOKABLE void sendHeldScreenshot( VNumber chat_id, const QString& token );

  /**
   * @brief The taker whose held screenshots sendHeldScreenshot() sends; not owned, must outlive this.
   *
   * It is handed allowsFileType() as its rule (ScreenshotTaker::setFileTypeRule()):
   * the format of a picture held in memory follows the administrator's types
   * from the one rule, never a copy of it.
   */
  void setScreenshotTaker( ScreenshotTaker* taker );

  /** @brief The recorder whose held notes sendVoiceMessage() sends; not owned, must outlive this. */
  void setVoiceRecorder( VoiceRecorder* recorder ) noexcept { mp_voiceRecorder = recorder; }

  /**
   * @brief The name a text or a code sent as a file is offered under: "<stem>-<date>_<time>.<extension>", the local time of now.
   * @param stem The name's start: "text" for a long message, "snippet" for a code.
   * @param extension Without its dot: "txt", "py".
   */
  [[nodiscard]] static QString createdTextFileName( const QString& stem, const QString& extension );

  /** @brief The picture types this device's image readers take (QImageReader::supportedMimeTypes()): what Core, which links no decoder, cannot know. */
  [[nodiscard]] static QStringList readableImageMimeTypes();

  /** @brief Accepts a pending incoming file offer -- see Core::acceptFileTransfer(). */
  Q_INVOKABLE void acceptFileTransfer( const QUuid& message_id );

  /** @brief Declines a pending incoming file offer -- see Core::rejectFileTransfer(). */
  Q_INVOKABLE void rejectFileTransfer( const QUuid& message_id );

  /**
   * @brief Pauses an active or queued transfer -- see Core::pauseFileTransfer().
   * @param message_id The message that carries the file.
   * @param peer_uuid Only needed to disambiguate a Send-side group send (more than one recipient); omit for a 1:1 chat or a Receive-side transfer, both always unambiguous.
   */
  Q_INVOKABLE void pauseFileTransfer( const QUuid& message_id, const QUuid& peer_uuid = QUuid() );

  /** @brief Resumes a paused (or restart-survived) transfer -- see Core::resumeFileTransfer(). @param message_id See pauseFileTransfer()'s own doc comment. @param peer_uuid See pauseFileTransfer()'s own doc comment. */
  Q_INVOKABLE void resumeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid = QUuid() );

  /** @brief Asks the sender again for a received file or voice note whose download failed -- see Core::retryFileTransfer(). @param message_id The message. */
  Q_INVOKABLE void retryFileTransfer( const QUuid& message_id );

  /** @brief Abandons a transfer outright -- see Core::cancelFileTransfer(). @param message_id See pauseFileTransfer()'s own doc comment. @param peer_uuid See pauseFileTransfer()'s own doc comment. */
  Q_INVOKABLE void cancelFileTransfer( const QUuid& message_id, const QUuid& peer_uuid = QUuid() );

signals:
  /** @brief Relays Core::fileTransferWarning(), translated -- a transient, never-persisted banner (e.g. "don't move this file until the transfer completes"). */
  void fileTransferWarning( VNumber chat_id, const QString& text );

  /** @brief Relays Core::fileTransferSameFileAsked(); action_id as text for QML. */
  void sameFileQuestionAsked( const QString& action_id, VNumber chat_id, const QString& chat_name, const QStringList& file_names );

  /** @brief Relays Core::fileTransferError(), translated -- an accepted sendFile() request that could not actually be prepared (e.g. the source file vanished before hashing finished). */
  void fileTransferError( const QUuid& message_id, VNumber chat_id, const QString& reason );

  /** @brief sendTextAsFile()'s ("text") or sendCodeAsFile()'s ("code") answer: offered, or refused by Core. */
  void sentAsFile( VNumber chat_id, const QString& kind, bool offered );

  /** @brief convertUnreadablePictures changed. */
  void convertUnreadablePicturesChanged();

private:
  /** @brief Why nothing can be sent to chat_id at all, dropRefusal()'s first codes ("defaultChat", "noRecipients"); empty when something can. */
  [[nodiscard]] QString chatRefusal( VNumber chat_id ) const;

  /** @brief Asks Core to offer bytes as file_name, a text or a code made here; the answer said by sentAsFile(). */
  void offerCreatedText( VNumber chat_id, const QString& file_name, const QByteArray& bytes, VaultKind vault_kind, const QString& kind );

  /** @brief What an offer is told of its end: Core's message id, null when it offered nothing. */
  using OfferDone = std::function<void( QUuid )>;

  /** @brief The verdict, the copy it asks for, the offer: the one path of a file sent and of a file forwarded. */
  void offerWithQuality( VNumber chat_id, const QString& local_path, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const OfferDone& done );

  /** @brief A chat's forward in progress: what is left, and what its turn waits for. */
  struct ChatForward
  {
    QUuid actionId{ QUuid::createUuid() };  ///< One same-file question for all of this chat's forward.
    QList<ChatForwardItem> items;
    ChatForwardItem current;
    QUuid awaitedMessageId; /**< The offer on its way: chatMessageAdded() or fileTransferError() ends its turn. */
    bool waiting{ false };
  };

  /** @brief Sends the next run of texts, and starts the next attachment of chat_id, or ends. */
  void forwardNext( VNumber chat_id );

  /** @brief Core said where the file of chat_id's current turn is: offered when it is here, the next one otherwise. */
  void onForwardSourceAnswered( VNumber chat_id, const AttachmentForwardSource& source );

  /** @brief The offer message_id reached its end, if a forward waits for it: that chat goes on. */
  void endForwardTurnOf( const QUuid& message_id );

  /** @brief Reduces local_path off the GUI thread as verdict says, then offers the copy with its flag -- or the original, when no copy could be made. */
  void offerReducedPhoto( VNumber chat_id, const QString& local_path, const SmartAttachmentQuality::Verdict& verdict, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const OfferDone& done );

  /** @brief Converts local_path to WebP off the GUI thread, then offers the copy -- or the original, when no copy could be made. */
  void offerConvertedPicture( VNumber chat_id, const QString& local_path, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const OfferDone& done );

  /**
   * @brief Makes a picture BeeBEEP made's thumbnail and its content hash off this thread, stores the thumbnail, then runs send.
   *
   * **Deliberately at the send, from the bytes**: such a picture is never
   * a file, so the bubble could not make it later from one; stored before
   * the offer, the bubble's first ask finds it.
   * @param picture_bytes The picture as it is sent.
   * @param send The offer, run on this thread once the thumbnail is stored (or could not be made).
   */
  void thumbnailThenSend( const QByteArray& picture_bytes, const std::function<void()>& send );

  /** @brief Offers made_path, a copy made for this offer alone (removed if Core offers nothing), or local_path when no copy was made. */
  void offerCopyOrOriginal( VNumber chat_id, const QString& local_path, const QByteArray& made_bytes, VaultKind made_kind, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const OfferDone& done );

  CoreClient& m_coreClient;
  QSettings* mp_settings; ///< Not owned; nullptr in a test that keeps nothing.
  ScreenshotTaker* mp_screenshotTaker{ nullptr }; ///< Not owned; the held screenshots sendHeldScreenshot() sends.
  VoiceRecorder* mp_voiceRecorder{ nullptr }; ///< Not owned; the held notes sendVoiceMessage() sends.
  QHash<VNumber, ChatForward> m_forwards; ///< By chat; a chat with nothing left is not here.

};

#endif // MM_FILETRANSFERCONTROLLER_H
