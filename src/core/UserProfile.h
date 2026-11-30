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

#ifndef MM_USERPROFILE_H
#define MM_USERPROFILE_H

#include <QDate>
#include <QDateTime>
#include <QString>
#include <tuple>

/**
 * @class UserProfile
 * @brief Manages personal metadata, contact details, and custom colors for a peer.
 *
 * UserProfile provides three-way comparison operators (`<=>`) for lexicographical sorting
 * based on Last Name, First Name, and Display Name.
 *
 * The avatar deliberately lives on the separate UserAvatar aggregate
 * instead -- ask User::avatar() for it, not this class.
 */
class UserProfile
{
public:
  /** @brief Constructs an empty UserProfile instance. */
  UserProfile() = default;
  /** @brief Copy constructor. */
  UserProfile( const UserProfile& ) = default;
  /** @brief Copy assignment operator. */
  UserProfile& operator=( const UserProfile& ) = default;

  /**
   * @brief Checks exact field-by-field equality across all profile attributes.
   */
  inline bool operator==( const UserProfile& ) const;

  /**
   * @brief Returns a tuple of const references used for name-based sorting comparisons.
   * @return std::tuple containing references to (lastName, firstName, displayName).
   */
  [[nodiscard]] inline std::tuple<const QString&, const QString&, const QString&> sortTuple() const noexcept;

  /**
   * @brief Three-way comparison operator (spaceship operator) for UserProfile.
   * @param other The other UserProfile instance to compare against.
   * @return std::weak_ordering result of the lexicographical comparison.
   */
  [[nodiscard]] inline std::weak_ordering operator<=>( const UserProfile& other ) const noexcept;

  /**
   * @brief Checks if the profile is valid (has a non-empty display name).
   */
  [[nodiscard]] inline bool isValid() const;

  /**
   * @brief Checks if only the display name is populated while all secondary contact fields are empty.
   */
  [[nodiscard]] inline bool hasOnlyDisplayName() const;

  /** @brief Returns the public display name / handle. */
  [[nodiscard]] inline const QString& displayName() const;
  /** @brief Sets the public display name. */
  inline void setDisplayName( const QString& name );

  /** @brief Returns the peer's first name. */
  [[nodiscard]] inline const QString& firstName() const;
  /** @brief Sets the peer's first name. */
  inline void setFirstName( const QString& name );

  /** @brief Returns the peer's last name. */
  [[nodiscard]] inline const QString& lastName() const;
  /** @brief Sets the peer's last name. */
  inline void setLastName( const QString& name );

  /**
   * @brief Formats first name and last name into a clean full name string.
   * @param first_name_first If true returns "First Last", otherwise returns "Last First".
   */
  [[nodiscard]] inline QString fullName( bool first_name_first = true ) const;

  /**
   * @brief Checks if both first name and last name fields are non-empty.
   */
  [[nodiscard]] inline bool hasFullName() const;

  /** @brief Returns the peer's date of birth. */
  [[nodiscard]] inline const QDate& birthDate() const;
  /** @brief Sets the peer's date of birth. */
  inline void setBirthDate( const QDate& date );

  /** @brief Returns the peer's email address. */
  [[nodiscard]] inline const QString& email() const;
  /** @brief Sets the peer's email address. */
  inline void setEmail( const QString& email );

  /** @brief Returns the peer's phone number. */
  [[nodiscard]] inline const QString& phoneNumber() const;
  /** @brief Sets the peer's phone number. */
  inline void setPhoneNumber( const QString& phone );

  /** @brief Returns the peer's physical or organizational location. */
  [[nodiscard]] inline const QString& location() const;
  /** @brief Sets the peer's physical or organizational location. */
  inline void setLocation( const QString& loc );

  /** @brief Returns additional status/info text. */
  [[nodiscard]] inline const QString& info() const;
  /** @brief Sets additional status/info text. */
  inline void setInfo( const QString& info );

  /** @brief Returns the user-defined hex color string (e.g., "#FF5733") used for UI highlights. */
  [[nodiscard]] inline const QString& color() const;
  /** @brief Sets the custom user UI color string. */
  inline void setColor( const QString& color_hex );

  /**
   * @brief Returns when this profile's content was last changed, or a null/invalid QDateTime if never recorded.
   *
   * Local user: stamped once by LocalUserStore, the first time a profile
   * is ever created for this installation (see its own class comment) --
   * never touched again by an ordinary load, only by a future edit.
   * Remote peer: null until a UserIdentityPayload or UserProfilePayload is
   * actually received for them (both set it; the extended fields keep a
   * version of their own, detailsLastModified()); a freshly-resolved,
   * never-seen-before peer's User carries a default-constructed UserProfile,
   * whose null lastModified() is exactly the "I have nothing of theirs yet"
   * signal UserProfileRequestPayload needs -- see its own class comment for
   * why this makes a separate request/plain-question flag unnecessary.
   */
  [[nodiscard]] inline const QDateTime& lastModified() const;
  /** @brief Sets when this profile's content was last changed. */
  inline void setLastModified( const QDateTime& dt );

  /**
   * @brief Returns the version (the peer's own lastModified()) at which this peer's extended fields were last received, or a null QDateTime if they never were.
   *
   * Remote peers only, and **deliberately apart from lastModified()**:
   * UserIdentity, which a peer answers to anyone, moves lastModified()
   * forward on its own, while the extended fields (first and last name,
   * birth date, email, phone, location, info) come only in a
   * UserProfile, which a peer sends to its Contacts only. Naming
   * lastModified() in a UserProfileRequest would then read "already
   * current" to a peer that never sent them -- one that made us its
   * Contact after we met it. Set only by
   * Core::onUserProfileMessageReceived(); never on the wire, and not
   * part of operator==.
   */
  [[nodiscard]] inline const QDateTime& detailsLastModified() const;
  /** @brief Sets the version at which the extended fields were last received -- see detailsLastModified(). */
  inline void setDetailsLastModified( const QDateTime& dt );

  /**
   * @brief Checks if today matches the peer's birthday.
   * @return True if today is the peer's birthday, false otherwise.
   */
  [[nodiscard]] bool isBirthDay() const;

  /**
   * @brief Calculates remaining days until the peer's next birthday.
   * @return Number of days until next birthday, 0 if today, or -999 if birthDate is invalid.
   */
  [[nodiscard]] int daysToBirthDate() const;

private:
  QString m_displayName;
  QString m_firstName;
  QString m_lastName;
  QDate m_birthDate;
  QString m_email;
  QString m_phoneNumber;
  QString m_location;
  QString m_info;
  QString m_color;
  QDateTime m_lastModified;
  QDateTime m_detailsLastModified;

};

// Inline Functions
inline bool UserProfile::isValid() const { return !m_displayName.isEmpty(); }
inline const QString& UserProfile::displayName() const { return m_displayName; }
inline void UserProfile::setDisplayName( const QString& new_value ) { m_displayName = new_value; }
inline const QString& UserProfile::firstName() const { return m_firstName; }
inline void UserProfile::setFirstName( const QString& new_value ) { m_firstName = new_value; }
inline const QString& UserProfile::lastName() const { return m_lastName; }
inline void UserProfile::setLastName( const QString& new_value ) { m_lastName = new_value; }
inline QString UserProfile::fullName( bool first_name_first ) const { return first_name_first ? QString( "%1 %2" ).arg( m_firstName, m_lastName ).simplified() : QString( "%1 %2" ).arg( m_lastName, m_firstName ).simplified(); }
inline const QDate& UserProfile::birthDate() const { return m_birthDate; }
inline void UserProfile::setBirthDate( const QDate& new_value ) { m_birthDate = new_value; }
inline const QString& UserProfile::email() const { return m_email; }
inline void UserProfile::setEmail( const QString& new_value ) { m_email = new_value; }
inline const QString& UserProfile::phoneNumber() const { return m_phoneNumber; }
inline void UserProfile::setPhoneNumber( const QString& new_value ) { m_phoneNumber = new_value; }
inline const QString& UserProfile::location() const { return m_location; }
inline void UserProfile::setLocation( const QString& new_value ) { m_location = new_value; }
inline const QString& UserProfile::info() const { return m_info; }
inline void UserProfile::setInfo( const QString& new_value ) { m_info = new_value; }
inline const QString& UserProfile::color() const { return m_color; }
inline void UserProfile::setColor( const QString& new_value ) { m_color = new_value; }
inline const QDateTime& UserProfile::lastModified() const { return m_lastModified; }
inline void UserProfile::setLastModified( const QDateTime& dt ) { m_lastModified = dt; }
inline const QDateTime& UserProfile::detailsLastModified() const { return m_detailsLastModified; }
inline void UserProfile::setDetailsLastModified( const QDateTime& dt ) { m_detailsLastModified = dt; }
inline bool UserProfile::hasFullName() const { return !m_firstName.isEmpty() && !m_lastName.isEmpty(); }
inline bool UserProfile::hasOnlyDisplayName() const {
  return m_firstName.isEmpty() && m_lastName.isEmpty() && !m_birthDate.isValid() && m_email.isEmpty()
         && m_phoneNumber.isEmpty() && m_location.isEmpty() && m_info.isEmpty();
}
inline bool UserProfile::operator==( const UserProfile& up ) const {
  return m_displayName == up.m_displayName && m_firstName == up.m_firstName
      && m_lastName == up.m_lastName && m_birthDate == up.m_birthDate
      && m_email == up.m_email && m_phoneNumber == up.m_phoneNumber
      && m_location == up.m_location && m_info == up.m_info
      && m_color == up.m_color;
}
inline std::tuple<const QString&, const QString&, const QString&> UserProfile::sortTuple() const noexcept {
  return std::tie( m_lastName, m_firstName, m_displayName );
}
inline std::weak_ordering UserProfile::operator<=>( const UserProfile& other ) const noexcept {
  return sortTuple() <=> other.sortTuple();
}

#endif // MM_USERPROFILE_H
