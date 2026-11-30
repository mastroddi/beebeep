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
///////////////////////////////////////////////////////////////////////

#ifndef MM_USERMEDIA_H
#define MM_USERMEDIA_H

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QList>
#include <variant>

/**
 * @struct overloaded
 * @brief Helper template pattern implementing visitor pattern for std::visit on std::variant.
 */
template<class... Ts> struct overloaded : Ts... { using Ts::operator()...; };
template<class... Ts> overloaded(Ts...) -> overloaded<Ts...>;

/**
 * @struct PhotoPayload
 * @brief Represents an image media attachment payload.
 *
 * **Deliberately PNG bytes, never a decoded image**: core stores, sends and
 * hashes the bytes as they came (see PngImage); only the GUI decodes, when
 * it actually shows the picture.
 */
struct PhotoPayload {
  QByteArray png; /**< The avatar/photo as PNG bytes. */
};

/**
 * @struct VideoPayload
 * @brief Represents a video file media attachment payload.
 */
struct VideoPayload {
  QByteArray thumbnailPng; /**< Preview thumbnail as PNG bytes. */
  QString filePath;     /**< Local disk path to the video file. */
  qint64 durationMs{0}; /**< Video duration in milliseconds. */
  qint64 fileSize{0};   /**< Total file size in bytes. */
};

/**
 * @struct VoicePayload
 * @brief Represents a voice message media attachment payload.
 */
struct VoicePayload {
  QString filePath;      /**< Local disk path to the audio file. */
  qint64 durationMs{0};  /**< Audio duration in milliseconds. */
  QList<float> waveform; /**< Normalized waveform amplitude points for UI rendering. */
};

/**
 * @typedef MediaPayload
 * @brief Variant holding either a photo, video, or voice message payload.
 */
using MediaPayload = std::variant<PhotoPayload, VideoPayload, VoicePayload>;

/**
 * @class UserMedia
 * @brief Polymorphic container for media attachments (Photos, Videos, Voice Messages) with SHA-256 deduplication.
 */
class UserMedia
{
public:
  /**
   * @enum Type
   * @brief Concrete media classification type.
   */
  enum class Type { Photo, Video, Voice };

  /**
   * @brief Constructs an empty, invalid UserMedia instance.
   */
  UserMedia() = default;

  /**
   * @brief Constructs a Photo media object.
   * @param photo The PhotoPayload struct containing the PNG bytes.
   * @param hash Precomputed SHA-256 hash or empty to compute it from the PNG bytes.
   */
  explicit UserMedia( const PhotoPayload& photo, const QByteArray& hash = QByteArray() );

  /**
   * @brief Constructs a Video media object.
   * @param video The VideoPayload struct containing file metadata.
   * @param hash Precomputed SHA-256 hash or empty to generate automatically.
   */
  explicit UserMedia( const VideoPayload& video, const QByteArray& hash = QByteArray() );

  /**
   * @brief Constructs a Voice media object.
   * @param voice The VoicePayload struct containing audio metadata.
   * @param hash Precomputed SHA-256 hash or empty to generate automatically.
   */
  explicit UserMedia( const VoicePayload& voice, const QByteArray& hash = QByteArray() );

  /**
   * @brief A peer's picture: a Photo whose hash is computed from png, whatever hash the peer wrote beside it.
   *
   * **Deliberately never the carried hash**: the hash is the picture's
   * identity everywhere (equality, the decoded-picture cache shared by every
   * user and group), and a peer could otherwise write another person's
   * hash beside its own picture and have one drawn for the other. A carried
   * hash that differs is logged once per run, then at debug level.
   * @param png The picture's bytes as received.
   * @param carried_hash The hash the peer wrote beside them; only compared.
   */
  [[nodiscard]] static UserMedia fromPeerPhoto( const QByteArray& png, const QByteArray& carried_hash );

  /**
   * @brief Checks if the media instance has a non-empty unique SHA-256 hash.
   */
  [[nodiscard]] inline bool isValid() const;

  /**
   * @brief Returns the unique SHA-256 payload hash.
   */
  [[nodiscard]] inline const QByteArray& hash() const;

  /**
   * @brief Returns creation/attachment UTC timestamp.
   */
  [[nodiscard]] inline const QDateTime& timestamp() const;

  /**
   * @brief Sets creation/attachment timestamp.
   */
  inline void setTimestamp( const QDateTime& ts );

  /**
   * @brief Evaluates current payload variant type.
   */
  [[nodiscard]] Type type() const;

  /** @brief Checks if media is a Photo payload. */
  [[nodiscard]] inline bool isPhoto() const { return std::holds_alternative<PhotoPayload>( m_payload ); }
  /** @brief Checks if media is a Video payload. */
  [[nodiscard]] inline bool isVideo() const { return std::holds_alternative<VideoPayload>( m_payload ); }
  /** @brief Checks if media is a Voice payload. */
  [[nodiscard]] inline bool isVoice() const { return std::holds_alternative<VoicePayload>( m_payload ); }

  /**
   * @brief Accesses underlying variant payload.
   */
  [[nodiscard]] inline const MediaPayload& payload() const { return m_payload; }

  /**
   * @brief Retrieves the preview picture, if the media type has one.
   * @return The PNG bytes of a Photo or of a Video's thumbnail; empty for Voice.
   */
  [[nodiscard]] QByteArray thumbnailPng() const;

  /**
   * @brief Hash-based equality comparison operator.
   */
  inline bool operator==( const UserMedia& other ) const;
  inline bool operator!=( const UserMedia& other ) const;

private:
  // Centralized hash computation methods (SHA-256)
  QByteArray computeHashOfBytes( const QByteArray& bytes );
  QByteArray computeHashOfFile( const QString& filePath );

  QByteArray m_hash;
  QDateTime m_timestamp;
  MediaPayload m_payload;
};

// Inline Functions
inline bool UserMedia::isValid() const { return !m_hash.isEmpty(); }
inline const QByteArray& UserMedia::hash() const { return m_hash; }
inline const QDateTime& UserMedia::timestamp() const { return m_timestamp; }
inline void UserMedia::setTimestamp( const QDateTime& ts ) { m_timestamp = ts; }
inline bool UserMedia::operator==( const UserMedia& other ) const {
  if ( !m_hash.isEmpty() && !other.m_hash.isEmpty() )
    return m_hash == other.m_hash;
  return false;
}
inline bool UserMedia::operator!=( const UserMedia& other ) const { return !( *this == other ); }

#endif // MM_USERMEDIA_H
