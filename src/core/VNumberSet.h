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

#ifndef MM_VNUMBER_SET_H
#define MM_VNUMBER_SET_H

#include "CoreTypes.h"
#include <QSet>
#include <QList>
#include <QMetaType>

/**
 * @class VNumberSet
 * @brief Domain collection representing a unique set of entity identifiers (VNumber).
 *
 * Integrated with Qt 6 Meta-Object System for seamless usage in signals, slots, and QVariant.
 */
class VNumberSet
{
  Q_GADGET

public:
  using iterator = QSet<VNumber>::iterator;
  using const_iterator = QSet<VNumber>::const_iterator;

  /** @brief Default constructor. */
  VNumberSet() = default;

  /** @brief Rule of zero/five: default copy, move, and destructors. */
  VNumberSet( const VNumberSet& ) = default;
  VNumberSet( VNumberSet&& ) noexcept = default;
  VNumberSet& operator=( const VNumberSet& ) = default;
  VNumberSet& operator=( VNumberSet&& ) noexcept = default;
  ~VNumberSet() = default;

  /** @brief Initializer list and conversion constructors. */
  VNumberSet( std::initializer_list<VNumber> list );
  explicit VNumberSet( const QList<VNumber>& list );

  /**
   * @brief Returns an iterator to the beginning of the identifier set.
   */
  [[nodiscard]] inline iterator begin() noexcept;

  /**
   * @brief Returns an iterator to the end of the identifier set.
   */
  [[nodiscard]] inline iterator end() noexcept;

  /**
   * @brief Returns a constant iterator to the beginning of the identifier set.
   */
  [[nodiscard]] inline const_iterator begin() const noexcept;

  /**
   * @brief Returns a constant iterator to the end of the identifier set.
   */
  [[nodiscard]] inline const_iterator end() const noexcept;

  /**
   * @brief Returns a constant iterator to the beginning of the identifier set.
   */
  [[nodiscard]] inline const_iterator cbegin() const noexcept;

  /**
   * @brief Returns a constant iterator to the end of the identifier set.
   */
  [[nodiscard]] inline const_iterator cend() const noexcept;

  [[nodiscard]] inline bool operator==( const VNumberSet& ) const = default;

  // State Queries
  [[nodiscard]] inline bool isEmpty() const;
  [[nodiscard]] inline int size() const;
  [[nodiscard]] inline bool contains( VNumber id ) const;
  [[nodiscard]] bool containsAll( const VNumberSet& other ) const;

  // Element Management
  /** @brief Adds a valid VNumber to the set. Returns true if successfully inserted. */
  inline bool add( VNumber id );

  /** @brief Removes a VNumber from the set. Returns true if present. */
  inline bool remove( VNumber id );

  /**
   * @brief Adds all valid VNumbers from another VNumberSet (Union).
   * @return The number of new elements actually added.
   */
  inline int add( const VNumberSet& other );

  /**
   * @brief Removes all VNumbers present in another VNumberSet (Subtraction).
   * @return The number of elements actually removed.
   */
  inline int remove( const VNumberSet& other );

  /**
   * @brief Keeps only the VNumbers that are also present in another VNumberSet (Intersection).
   */
  inline void intersect( const VNumberSet& other );

  /** @brief Clears all elements. */
  inline void clear();

  /** @brief Ensures ID_LOCAL_USER is always present in the set. */
  inline void ensureLocalUser();

  // Conversions
  [[nodiscard]] inline QList<VNumber> toList() const;
  [[nodiscard]] inline const QSet<VNumber>& toSet() const;

private:
  QSet<VNumber> m_ids;
};

// Inline Implementation
inline VNumberSet::iterator VNumberSet::begin() noexcept { return m_ids.begin(); }
inline VNumberSet::iterator VNumberSet::end() noexcept { return m_ids.end(); }
inline VNumberSet::const_iterator VNumberSet::begin() const noexcept { return m_ids.begin(); }
inline VNumberSet::const_iterator VNumberSet::end() const noexcept { return m_ids.end(); }
inline VNumberSet::const_iterator VNumberSet::cbegin() const noexcept { return m_ids.cbegin(); }
inline VNumberSet::const_iterator VNumberSet::cend() const noexcept { return m_ids.cend(); }
inline bool VNumberSet::isEmpty() const { return m_ids.isEmpty(); }
inline int VNumberSet::size() const { return m_ids.size(); }
inline bool VNumberSet::contains( VNumber id ) const { return m_ids.contains( id ); }
inline bool VNumberSet::add( VNumber id ) {
  if( id == ID_INVALID || m_ids.contains( id ) )
    return false;
  m_ids.insert( id );
  return true;
}
inline bool VNumberSet::remove( VNumber id ) { return m_ids.remove( id ); }
inline int VNumberSet::add( const VNumberSet& other ) {
  const int initial_size = m_ids.size();
  m_ids.unite( other.m_ids );
  return m_ids.size() - initial_size;
}
inline int VNumberSet::remove( const VNumberSet& other ) {
  const int initial_size = m_ids.size();
  m_ids.subtract( other.m_ids );
  return initial_size - m_ids.size();
}
inline void VNumberSet::intersect( const VNumberSet& other ) { m_ids.intersect( other.m_ids ); }
inline void VNumberSet::clear() { m_ids.clear(); }
inline void VNumberSet::ensureLocalUser() { add( ID_LOCAL_USER ); }
inline QList<VNumber> VNumberSet::toList() const { return m_ids.values(); }
inline const QSet<VNumber>& VNumberSet::toSet() const { return m_ids; }

Q_DECLARE_METATYPE( VNumberSet )

#endif // MM_VNUMBER_SET_H
