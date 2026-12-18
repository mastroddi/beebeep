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

#ifndef MM_USERPREFERENCESPAYLOAD_H
#define MM_USERPREFERENCESPAYLOAD_H

#include "Message.h"
#include "UserPreferences.h"

#include <QByteArray>
#include <QMetaType>
#include <QString>

/**
 * @class UserPreferencesPayload
 * @brief Network payload carried by the Message::Type::UserPreferences message announcing a peer's UserPreferences.
 *
 * A single `quint8` bitmask, the same flag-byte style already used for the
 * Hello handshake's encryption/compression policy bits (see
 * ConnectionSocket) -- three booleans don't need anything richer, and a
 * bitmask leaves room to add a few more before the wire shape has to
 * change at all.
 *
 * Distinct from UserPreferences itself the same way ChatMessagePayload
 * is distinct from ChatMessage: this is only what needs to cross the wire,
 * serialized with QDataStream on the same compact binary path as every
 * other Message payload, pinned to QDataStream::Qt_6_0 forever.
 *
 * **appVersion**: a diagnostic fact about the sender's own build
 * (`UserSystemInfo::appVersion()`), not a preference, riding here because Message::Type::UserPreferences is
 * the one message unconditionally (re)sent by Core::handleTransportUp()
 * on *every* connect, with no staleness gate. It lives on the wire
 * payload, not on the UserPreferences domain object.
 *
 * **relayMode**: a real preference
 * this time (UserPreferences::relayMode()), but three-valued, so it rides
 * as its own trailing quint8 rather than a flag bit. An out-of-range value
 * (a newer build's mode) reads as Off, never picked as a next hop: a
 * secondary enum never refuses the whole payload.
 *
 * **accountName/domainName**: the sender's OS
 * account and domain, **empty unless** its uuid is derived from them
 * and its legacy bridge is on (LocalIdentity::accountToAnnounce(), the
 * rule its legacy HELLO already follows): what an old peer already
 * learns from that HELLO, told to native peers too, so that their
 * bridges can describe this user to an old client by account. Only the
 * bridge reads them -- nothing stores them on the User.
 *
 * **pluginCapabilities**: the list
 * UserPreferences::pluginCapabilities() holds, appended at the end as a
 * count then one PluginCapability (id, version) each.
 *
 * **nodeClass and circles**: the sender's
 * NodeClass as a quint8 (an unknown value reads as Standard: a newer
 * peer's class, not garbage) and its CircleList in the list's own wire
 * form -- the same two facts its Announce carries, for a peer that
 * arrives without one (a beehosts.ini line, a saved address, Bluetooth,
 * gossip). A list over CircleList's bound is read and ignored, the peer
 * then read as having no circles.
 *
 * **operatingSystem and linkCapabilities**: the
 * sender's system as QSysInfo::productType() names it, for a person to
 * read (UserSystemInfo::operatingSystem(), relearned on every connect like
 * the versions), then UserPreferences::linkCapabilities() as a quint32 of
 * LinkCapability bits, what a sender chooses by. An unknown bit is kept,
 * never refused.
 *
 * **readableImageTypes**: a qint32 count, then
 * each MIME type as a QString -- UserPreferences::readableImageTypes(),
 * what a sender converts a picture by. A count over the bound is read and
 * ignored, the list then unknown, never the payload refused (a newer
 * device may read many more).
 *
 * **subjectTokens** (version 2): UserPreferences::subjectTokens() in
 * CircleSubjectToken's wire form -- a count byte, then 8 bytes a token;
 * the first ten kept, the rest read and dropped, a token cut short a
 * truncated payload. A version 1 payload reads as an empty list, which a
 * receiver takes as "no circles".
 *
 * **deviceName** (version 3): the name of the device the sender is on now
 * (DeviceName). **Empty unless the receiver may see the sender's profile
 * details** (Core::localPreferencesBytes()): a device's name often holds
 * its owner's. Read cleaned and cut; empty from an earlier version, and an
 * empty one takes back the one received before.
 */
class UserPreferencesPayload
{
public:
  /**
   * @brief The most bytes a received payload may take; one over it is refused whole, never applied nor kept.
   *
   * **Deliberately about twice what any writer sends** (256 capabilities,
   * 256 picture types and the circles at their bounds come to about
   * 134 KB): the reader ignores trailing bytes, so without a bound a peer
   * could have up to 16 MiB of nothing, deflated to a few KB, kept for it
   * until the next link compares it.
   */
  static constexpr qsizetype c_maxPayloadBytes = 256 * 1024;

  /** @brief Constructs an empty (all-default) network payload. */
  UserPreferencesPayload() = default;

  /**
   * @brief Constructs a network payload from a UserPreferences value and this installation's own version facts.
   * @param preferences The preferences to carry over the wire.
   * @param app_version This installation's own UserSystemInfo::appVersion() at the time of sending.
   * @param operating_system This installation's own UserSystemInfo::operatingSystem() at the time of sending.
   */
  explicit UserPreferencesPayload( const UserPreferences& preferences, const QString& app_version = QString(),
                                   const QString& operating_system = QString() );

  /** @brief Sets the sender's OS account and domain -- see the class comment for when they are not empty. */
  void setOsAccount( const QString& account_name, const QString& domain_name );

  /** @brief Sets the sender's device's name -- see the class comment for when it is not empty. */
  void setDeviceName( const QString& device_name );

  /** @brief Returns the carried preferences. */
  [[nodiscard]] inline const UserPreferences& preferences() const noexcept;

  /** @brief Returns the sender's own UserSystemInfo::appVersion() at the time it was sent. */
  [[nodiscard]] inline const QString& appVersion() const noexcept;

  /** @brief Returns the sender's own UserSystemInfo::operatingSystem() at the time it was sent; empty from a sender before format 9. */
  [[nodiscard]] inline const QString& operatingSystem() const noexcept;

  /** @brief Returns the sender's OS account name; empty unless it is the source of the sender's uuid and its legacy bridge is on. */
  [[nodiscard]] inline const QString& accountName() const noexcept;

  /** @brief Returns the sender's OS domain name, under the same condition as accountName(). */
  [[nodiscard]] inline const QString& domainName() const noexcept;

  /** @brief Returns the name of the device the sender is on, cleaned; empty when it told none. */
  [[nodiscard]] inline const QString& deviceName() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed, of an unsupported version or over c_maxPayloadBytes.
   * @return Reconstructed UserPreferencesPayload; default-constructed on failure.
   */
  [[nodiscard]] static UserPreferencesPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  UserPreferences m_preferences;
  QString m_appVersion;
  QString m_operatingSystem;
  QString m_accountName;
  QString m_domainName;
  QString m_deviceName;
};

// Inline Functions
inline const UserPreferences& UserPreferencesPayload::preferences() const noexcept { return m_preferences; }
inline const QString& UserPreferencesPayload::appVersion() const noexcept { return m_appVersion; }
inline const QString& UserPreferencesPayload::operatingSystem() const noexcept { return m_operatingSystem; }
inline const QString& UserPreferencesPayload::accountName() const noexcept { return m_accountName; }
inline const QString& UserPreferencesPayload::domainName() const noexcept { return m_domainName; }
inline const QString& UserPreferencesPayload::deviceName() const noexcept { return m_deviceName; }

Q_DECLARE_METATYPE( UserPreferencesPayload )

#endif // MM_USERPREFERENCESPAYLOAD_H
