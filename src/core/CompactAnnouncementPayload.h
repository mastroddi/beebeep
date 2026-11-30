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



#ifndef MM_COMPACTANNOUNCEMENTPAYLOAD_H
#define MM_COMPACTANNOUNCEMENTPAYLOAD_H

#include <QByteArray>
#include <QString>
#include <QUuid>

class SigningIdentity;

/**
 * @class CompactAnnouncementPayload
 * @brief A venue's announcement to whoever passes by: CompactContentKind::Announcement, in a Public envelope signed by the venue's stable key.
 *
 *     version 1 | uuid 16 | valid secs 2 | role 1 | name length 1 | name 0-40 |
 *     text length 2 | text UTF-8 | expiry 4 | serial 4 | authorisation 64
 *
 * 95 bytes and the name and the text. The **uuid** is random, for the
 * seen set; **valid secs** how long it stands from the envelope's sent
 * time (the receiver caps it); the **role** the sender's UserRole value as
 * a raw byte (a venue's is AutomatedService); the **name** the venue's, as
 * its authorisation names it. The sent time is the envelope's
 * (CompactPublicPayload), not repeated here.
 *
 * **The authorisation**: BeeBEEP's announcer key signs, under
 * SigningLabels::c_announcerAuthorisation, the venue's public key (the
 * envelope's), its name, the expiry (epoch seconds) and a serial, so a
 * receiver shows only an announcement whose venue BeeBEEP authorised, and
 * a venue cannot change its name without a new authorisation. The serial
 * is what a revocation names. **Deliberately the envelope's key, not one
 * carried here**: a signature over another key would authorise nobody who
 * sent this packet.
 */
class CompactAnnouncementPayload
{
public:
  /** @brief The bytes the content adds around the name and the text, the authorisation included. */
  static constexpr qsizetype c_overhead = 95;

  /** @brief The most UTF-8 bytes of a name this build writes. */
  static constexpr qsizetype c_maxNameBytes = 40;

  /** @brief The most UTF-8 bytes the text's length field can say. */
  static constexpr qsizetype c_maxTextBytes = 65535;

  /** @brief The most UTF-8 bytes of text a venue writes: with a full name and the authorisation, what one Public packet a relay carries still holds -- a venue always knows its limit, whatever its name. */
  static constexpr qsizetype c_maxWrittenTextBytes = 269;

  CompactAnnouncementPayload() = default;
  CompactAnnouncementPayload( const QUuid& uuid, quint16 valid_secs, quint8 role, const QString& name, const QString& text );

  [[nodiscard]] inline const QUuid& uuid() const noexcept;
  [[nodiscard]] inline quint16 validSecs() const noexcept;
  [[nodiscard]] inline quint8 role() const noexcept;
  /** @brief The venue's name, as it arrived: the reader cleans it as any name. */
  [[nodiscard]] inline const QString& name() const noexcept;
  [[nodiscard]] inline const QString& text() const noexcept;
  [[nodiscard]] inline quint32 expiryAtSecs() const noexcept;
  [[nodiscard]] inline quint32 serial() const noexcept;

  /**
   * @brief Signs the authorisation of venue_public_key under this name, with announcer: BeeBEEP's offline key, or a test's.
   * @return False (left unauthorised) for an invalid identity, an empty key or a name over c_maxNameBytes.
   */
  [[nodiscard]] bool authorise( const SigningIdentity& announcer, const QByteArray& venue_public_key, quint32 expiry_at_secs, quint32 serial );

  /** @brief Copies the authorisation a venue was given (its expiry, serial and signature) onto this announcement of the same name. */
  void setAuthorisation( quint32 expiry_at_secs, quint32 serial, const QByteArray& signature );
  [[nodiscard]] inline const QByteArray& authorisation() const noexcept;

  /** @brief True only when announcer_public_key authorised venue_public_key under this name, expiry and serial; the expiry itself is the caller's to judge. */
  [[nodiscard]] bool isAuthorisedBy( const QByteArray& announcer_public_key, const QByteArray& venue_public_key ) const;

  /** @brief The content's bytes; empty for a null uuid, a name or a text over its limit, or no authorisation. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a content built by toByteArray(), by this or a newer build.
   * @param bytes The content's bytes (untrusted); trailing bytes are a newer build's fields, ignored.
   * @param ok Set to false only for a truncated stream.
   * @return The content; default-constructed on failure.
   */
  [[nodiscard]] static CompactAnnouncementPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  [[nodiscard]] QByteArray authorisedBytes( const QByteArray& venue_public_key ) const;

  QUuid m_uuid;
  quint16 m_validSecs{ 0 };
  quint8 m_role{ 0 };
  QString m_name;
  QString m_text;
  quint32 m_expiryAtSecs{ 0 };
  quint32 m_serial{ 0 };
  QByteArray m_authorisation;
};

// Inline Functions
inline const QUuid& CompactAnnouncementPayload::uuid() const noexcept { return m_uuid; }
inline quint16 CompactAnnouncementPayload::validSecs() const noexcept { return m_validSecs; }
inline quint8 CompactAnnouncementPayload::role() const noexcept { return m_role; }
inline const QString& CompactAnnouncementPayload::name() const noexcept { return m_name; }
inline const QString& CompactAnnouncementPayload::text() const noexcept { return m_text; }
inline quint32 CompactAnnouncementPayload::expiryAtSecs() const noexcept { return m_expiryAtSecs; }
inline quint32 CompactAnnouncementPayload::serial() const noexcept { return m_serial; }
inline const QByteArray& CompactAnnouncementPayload::authorisation() const noexcept { return m_authorisation; }

#endif // MM_COMPACTANNOUNCEMENTPAYLOAD_H
