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

#ifndef MM_SMARTATTACHMENTQUALITY_H
#define MM_SMARTATTACHMENTQUALITY_H

#include <QString>
#include <QStringList>

#include <optional>

struct MeshConfig;

/**
 * @class SmartAttachmentQuality
 * @brief Decides what a picture about to be offered leaves as: reduced to fit the link (its longest side, the side it may go down to, its bytes), converted for a recipient that cannot read it, or as it is.
 *
 * Core states the facts -- the chat, the peer's link and what the peer
 * says it can show, the file's size and type, the types this device can
 * read -- and this class gives the verdict; the interface makes the
 * pixels. **Core never decodes a picture** (it links no QtGui, the relay
 * is headless), so the types this device reads are a fact the interface
 * hands in, never a guess here.
 *
 * **Reduced only where it helps and it is said**: a private chat whose
 * peer's primary link is Bluetooth, which carries a few KB/s, and whose
 * peer shows the photo as reduced -- an older one would show a smaller
 * photo with no word why. A group waits for a verdict per member.
 *
 * **Which pictures**: JPEG, PNG, WebP, BMP, TIFF, HEIC, GIF and SVG, each
 * only where a reader exists; an SVG is drawn as a picture, its vectors
 * lost, rather than wait for a network. **Never a picture that moves** (an
 * animated GIF or WebP): Qt writes one frame only, so reduced it would
 * stand still; it goes as it is. A file within the byte budget goes as it
 * is.
 *
 * **Converted when a recipient cannot read it** (the person's switch,
 * on by default): a picture this device reads and a recipient's list does
 * not -- in a group, any member's -- goes as WebP at full size, so a HEIC
 * from an iPhone reaches an Android as a picture; an Apple recipient,
 * whose list names HEIC, gets the HEIC itself. **The recipient's list
 * decides, never its system's name**; an unknown list (a 6.x before the
 * list, a 5.x) reads only what every build reads -- JPEG, PNG, GIF, BMP,
 * which are never converted -- and WebP, the target, is never converted
 * either. A picture that moves goes as it is; over Bluetooth the reduction
 * comes first, and it writes WebP already.
 *
 * **Types by their kind, not only their name**: the MIME databases
 * disagree on HEIC (Debian's makes image/heic an alias of image/heif, the
 * one Qt carries on macOS, iOS and Android a kind of it), so a type is
 * read when a listed one is it or is what it is a kind of.
 *
 * **The budget is fixed for now**: no Bluetooth link measures its speed,
 * so the bytes are `bluetoothPhotoTargetBytes` at `bluetoothPhotoLongestSide`,
 * and `bluetoothPhotoSmallestSide` the floor when not even the lowest
 * quality fits. The measured speed is a fact already, read by nothing
 * until a link measures it.
 */
class SmartAttachmentQuality
{
public:
  /** @brief Why decide() says what it says. */
  enum class Reason
  {
    Reduce,           /**< Reduce it: the verdict's sides and bytes. */
    NotPrivateChat,   /**< A group chat: never reduced for now. */
    NotOverBluetooth, /**< The peer's primary link is a network link, or there is none: the original goes. */
    PeerCannotShow,   /**< The peer does not say ReducedPhotos. */
    NotAPicture,      /**< Not a type ever reduced: any other file. */
    NoReader,         /**< A picture this device cannot read (HEIC off Apple systems). */
    Animated,         /**< A picture that moves (an animated GIF or WebP): reduced, it would stand still. */
    AlreadySmall,     /**< Within the byte budget already. */
    Convert           /**< Not reduced, but a recipient cannot read its type: sent as WebP at full size. */
  };

  /**
   * @struct Facts
   * @brief What Core knows when it is asked.
   *
   * **Deliberately bare camelCase fields**: a plain data holder.
   */
  struct Facts
  {
    bool privateChat{ false };                     /**< The chat is one peer's, not a group. */
    bool peerOverBluetooth{ false };               /**< Core::isOverBluetooth() of that peer. */
    bool peerShowsReducedPhotos{ false };          /**< The peer's preferences say LinkCapability::ReducedPhotos. */
    qint64 fileSize{ 0 };                          /**< The file's bytes. */
    QString mimeType;                              /**< The file's type, from its name and content (QMimeDatabase). */
    QStringList readableMimeTypes;                 /**< The types this device's image readers take (QImageReader::supportedMimeTypes()). */
    bool animated{ false };                        /**< The picture has more than one frame, as this device's reader counts them. */
    std::optional<qint64> measuredBytesPerSecond;  /**< The link's measured speed; none measures it yet. */
    bool convertsUnreadable{ false };              /**< The person's switch: a picture a recipient cannot read is converted. */
    QList<QStringList> recipientsReadableMimeTypes; /**< Each recipient's readable types (the peer, or every other member of the group); an empty one is unknown. */
  };

  /** @brief What decide() says. */
  struct Verdict
  {
    Reason reason{ Reason::NotAPicture };
    int longestSide{ 0 };   /**< Scaled down to this longest side... */
    int smallestSide{ 0 };  /**< ...or to this one, when not even the lowest quality fits at that side... */
    qint64 targetBytes{ 0 }; /**< ...to fit in this many bytes. */

    [[nodiscard]] bool reduce() const noexcept { return reason == Reason::Reduce; }
    [[nodiscard]] bool convert() const noexcept { return reason == Reason::Convert; }
  };

  /** @brief The verdict for one file: reduced first, else converted, else as it is; the sides and the bytes are set only for Reason::Reduce. */
  [[nodiscard]] static Verdict decide( const Facts& facts, const MeshConfig& mesh_config );

  /** @brief The reason in English, for a log line and the console. */
  [[nodiscard]] static QString reasonName( Reason reason );

private:
  /** @brief Whether the picture goes reduced for Bluetooth, and why not. */
  [[nodiscard]] static Verdict reductionVerdict( const Facts& facts, const MeshConfig& mesh_config );
  /** @brief Whether a recipient cannot read the picture, which this device can convert. */
  [[nodiscard]] static bool conversionDue( const Facts& facts );
};

#endif // MM_SMARTATTACHMENTQUALITY_H
