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

#ifndef MM_NETWORKADDRESS_H
#define MM_NETWORKADDRESS_H

#include <QHostAddress>
#include <QMetaType>

/**
 * @class NetworkAddress
 * @brief Encapsulates an IP host address (IPv4/IPv6) paired with a TCP/UDP transport port.
 *
 * The NetworkAddress class provides parsing, validation, and serialization utilities
 * for P2P endpoint discovery and connection management across local and global networks.
 *
 * **Always holds an IPv4-mapped IPv6 address in its plain IPv4 form**
 * (normalizedHostAddress()), whichever way it was built: a dual-stack
 * listener reports an accepted IPv4 peer as "::ffff:192.168.1.5", the
 * dialing side and the UDP announce as "192.168.1.5", and every place
 * that stores or compares addresses -- User, known addresses, gossip,
 * blocked addresses, dial dedup -- would otherwise see two hosts.
 */
class NetworkAddress
{
public:
  /**
   * @brief Constructs an uninitialized, invalid NetworkAddress (null host and port 0).
   */
  NetworkAddress();

  /**
   * @brief Copy constructor.
   * @param other The NetworkAddress instance to copy.
   */
  NetworkAddress( const NetworkAddress& other );

  /**
   * @brief Constructs a NetworkAddress with a given host address and port.
   * @param hostAddress The QHostAddress representing the IP address.
   * @param hostPort The transport port number (1-65535).
   */
  NetworkAddress( const QHostAddress& hostAddress, quint16 hostPort );

  /**
   * @brief Constructs a NetworkAddress with a given host address (by string) and port.
   * @param hostAddress The QHostAddress representing the IP address.
   * @param hostPort The transport port number (1-65535).
   */
  NetworkAddress( const QString& hostAddress, quint16 hostPort );

  /**
   * @brief Copy assignment operator.
   */
  NetworkAddress& operator=( const NetworkAddress& other );

  /**
   * @brief Equality comparison operator.
   * @return True if both host address and port match exactly.
   */
  inline bool operator==( const NetworkAddress& other ) const;

  /**
   * @brief Inequality comparison operator.
   */
  inline bool operator!=( const NetworkAddress& other ) const;

  /**
   * @brief Checks if the internal QHostAddress is non-null and valid.
   */
  [[nodiscard]] inline bool isHostAddressValid() const;

  /**
   * @brief Checks if the transport port is greater than 0.
   */
  [[nodiscard]] inline bool isHostPortValid() const;

  /**
   * @brief Checks if the address protocol is IPv4.
   */
  [[nodiscard]] inline bool isIPv4Address() const;

  /**
   * @brief Checks if the address protocol is IPv6.
   */
  [[nodiscard]] inline bool isIPv6Address() const;

  /**
   * @brief Checks if the address is a loopback address (e.g., 127.0.0.1 or ::1).
   */
  [[nodiscard]] inline bool isLoopback() const;

  /**
   * @brief Checks if the address is a Link-Local address (IPv4 169.254.0.0/16 or IPv6 fe80::/10).
   */
  [[nodiscard]] inline bool isLinkLocal() const;

  /**
   * @brief Checks if the address is an IPv6 link-local one (fe80::/10).
   *
   * Such an address only means something together with its scope id, which
   * names one of this host's own interfaces: it is dialable from here, and
   * meaningless to any other host.
   */
  [[nodiscard]] inline bool isIPv6LinkLocal() const;

  /**
   * @brief Checks if the Link-Local IPv4 address is assignable according to RFC 3927.
   * @note Excludes reserved range boundaries (169.254.0.0/24 and 169.254.255.0/24).
   * @return True if assignable, false otherwise.
   */
  [[nodiscard]] bool isAssignableLinkLocal() const;

  /**
   * @brief Checks if the address is a routable global IP address.
   */
  [[nodiscard]] inline bool isGlobal() const;

  /**
   * @brief Checks if the address uses a supported protocol (IPv4 or IPv6).
   */
  [[nodiscard]] inline bool isProtocolValid() const;

  /**
   * @brief Sets the host IP address, folded by normalizedHostAddress().
   * @param new_value The new QHostAddress to assign.
   */
  inline void setHostAddress( const QHostAddress& new_value );

  /**
   * @brief Folds an IPv4-mapped IPv6 address (e.g. "::ffff:192.168.1.5") down to its plain IPv4 form.
   *
   * Any other address -- plain IPv4, genuine IPv6 including "::" and "::1",
   * or null -- is returned unchanged.
   */
  [[nodiscard]] static QHostAddress normalizedHostAddress( const QHostAddress& address );

  /**
   * @brief Returns a const reference to the underlying host QHostAddress.
   */
  [[nodiscard]] inline const QHostAddress& hostAddress() const;

  /**
   * @brief Sets the transport port number.
   * @param new_value Port number (0 to 65535).
   */
  inline void setHostPort( quint16 new_value );

  /**
   * @brief Returns the transport port number.
   */
  [[nodiscard]] inline quint16 hostPort() const;

  /**
   * @brief Parses a string representation of an IP address and optional port.
   *
   * Supports IPv4 ("192.168.1.1:8080", "192.168.1.1") and bracketed IPv6 ("\::1", "[2001:db8::1]:6475").
   * @param address_string The formatted string to parse.
   * @return True if successfully parsed into a valid host address (and optional port), false otherwise.
   */
  bool fromString( const QString& address_string );

  /**
   * @brief Formats the NetworkAddress into a string.
   * @return Formatted string representation (e.g., "192.168.1.1:8080" or "[2001:db8::1]:6475").
   */
  [[nodiscard]] QString toString() const;

private:
  QHostAddress m_hostAddress;
  quint16 m_hostPort;

};

// Inline Functions
inline bool NetworkAddress::operator==( const NetworkAddress& na ) const { return m_hostAddress == na.m_hostAddress && m_hostPort == na.m_hostPort; }
inline bool NetworkAddress::operator!=( const NetworkAddress& na ) const { return m_hostAddress != na.m_hostAddress || m_hostPort != na.m_hostPort; }
inline bool NetworkAddress::isHostAddressValid() const { return !m_hostAddress.isNull(); }
inline bool NetworkAddress::isHostPortValid() const { return m_hostPort > 0; }
inline bool NetworkAddress::isIPv4Address() const { return m_hostAddress.protocol() == QAbstractSocket::IPv4Protocol; }
inline bool NetworkAddress::isIPv6Address() const { return m_hostAddress.protocol() == QAbstractSocket::IPv6Protocol; }
inline bool NetworkAddress::isLoopback() const { return m_hostAddress.isLoopback(); }
inline bool NetworkAddress::isLinkLocal() const { return m_hostAddress.isLinkLocal(); }
inline bool NetworkAddress::isIPv6LinkLocal() const { return isIPv6Address() && m_hostAddress.isLinkLocal(); }
inline bool NetworkAddress::isGlobal() const { return m_hostAddress.isGlobal(); }
inline bool NetworkAddress::isProtocolValid() const { return isIPv4Address() || isIPv6Address(); }
inline void NetworkAddress::setHostAddress( const QHostAddress& new_value ) { m_hostAddress = normalizedHostAddress( new_value ); }
inline const QHostAddress& NetworkAddress::hostAddress() const { return m_hostAddress; }
inline void NetworkAddress::setHostPort( quint16 new_value ) { m_hostPort = new_value; }
inline quint16 NetworkAddress::hostPort() const { return m_hostPort; }

Q_DECLARE_METATYPE( NetworkAddress )

#endif // MM_NETWORKADDRESS_H
