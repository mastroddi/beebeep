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

#ifndef MM_USERSYSTEMINFO_H
#define MM_USERSYSTEMINFO_H

#include <QString>

/**
 * @class UserSystemInfo
 * @brief Encapsulates software versions and host operating system details.
 *
 * Diagnostic facts that assist helpdesk work across desktop and mobile
 * clients; nothing here gates what is sent to a peer.
 */
class UserSystemInfo
{
public:
  /**
   * @brief Constructs an empty, uninitialized system information object.
   */
  UserSystemInfo() = default;

  /**
   * @brief Constructs system information with its application version.
   * @param app_ver The application release version string.
   */
  explicit UserSystemInfo( const QString& app_ver );

  // Application metadata

  /** @brief Returns the application software version. */
  [[nodiscard]] inline const QString& appVersion() const;
  /** @brief Sets the application software version. */
  inline void setAppVersion( const QString& ver );

  // System & Environment metadata

  /** @brief Returns the operating system as QSysInfo::productType() names it ("android", "ios", "macos", "windows", a Linux distribution's id); a peer's is announced since UserPreferencesPayload format 9, empty before. */
  [[nodiscard]] inline const QString& operatingSystem() const;
  /** @brief Sets the operating system description string. */
  inline void setOperatingSystem( const QString& os );

  /** @brief The device's name (DeviceName): ours, or the one a peer told us because we may see its profile details; empty when none. */
  [[nodiscard]] inline const QString& localHostName() const;
  /** @brief Sets the device's name. */
  inline void setLocalHostName( const QString& host );

  /** @brief Returns the operating system account username. */
  [[nodiscard]] inline const QString& systemAccount() const;
  /** @brief Sets the operating system account username. */
  inline void setSystemAccount( const QString& account );

  /** @brief Returns the OS/network domain the account belongs to, or empty if none/not applicable. */
  [[nodiscard]] inline const QString& domainName() const;
  /** @brief Sets the domain name. */
  inline void setDomainName( const QString& domain );

  /**
   * @brief Equality comparison operator comparing all system fields.
   */
  inline bool operator==( const UserSystemInfo& other ) const;

private:
  QString m_appVersion;
  QString m_operatingSystem;   // QSysInfo::productType(): "android", "windows", "debian", ...
  QString m_localHostName;     // DeviceName: a computer's host name, a phone's own name
  QString m_systemAccount;     // OS login username (useful for IT support / helpdesk)
  QString m_domainName;        // OS/network domain the account belongs to, if any

};

// Inline Functions
inline const QString& UserSystemInfo::appVersion() const { return m_appVersion; }
inline void UserSystemInfo::setAppVersion( const QString& new_value ) { m_appVersion = new_value; }
inline const QString& UserSystemInfo::operatingSystem() const { return m_operatingSystem; }
inline void UserSystemInfo::setOperatingSystem( const QString& new_value ) { m_operatingSystem = new_value; }
inline const QString& UserSystemInfo::localHostName() const { return m_localHostName; }
inline void UserSystemInfo::setLocalHostName( const QString& new_value ) { m_localHostName = new_value; }
inline const QString& UserSystemInfo::systemAccount() const { return m_systemAccount; }
inline void UserSystemInfo::setSystemAccount( const QString& new_value ) { m_systemAccount = new_value; }
inline const QString& UserSystemInfo::domainName() const { return m_domainName; }
inline void UserSystemInfo::setDomainName( const QString& new_value ) { m_domainName = new_value; }
inline bool UserSystemInfo::operator==( const UserSystemInfo& other ) const
{
  return m_appVersion == other.m_appVersion
      && m_operatingSystem == other.m_operatingSystem
      && m_localHostName == other.m_localHostName
      && m_systemAccount == other.m_systemAccount
      && m_domainName == other.m_domainName;
}

#endif // MM_USERSYSTEMINFO_H
