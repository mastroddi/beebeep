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
#ifndef MM_DISPLAYNAMERULE_H
#define MM_DISPLAYNAMERULE_H

#include "DirectoryNames.h"

#include <QString>

class UserProfile;

/**
 * @class DisplayNameRule
 * @brief The administrator's `[Identity]` keys on the local user's display name: where it comes from, and whether the person may change it.
 *
 * Two choices, one from the other free. `DisplayNameSource` is the
 * source(): `Account` the system account's name, exactly as it is;
 * `FullName` the profile's first and last name, in order(); `Directory`
 * the name the Windows domain gives the signed-in user (`NameDisplay`), as
 * the domain writes it; `Smart`, the default, the best name there is: in a
 * verified domain the name it gives, its display name or else the first
 * and last one, and anywhere else none, the account's name tidied being
 * what a first run proposes. `AllowDisplayNameChange` is
 * isChangeAllowed(). A source that has no name falls back: the domain to
 * the last name it gave, then all but `Smart` to the account's.
 *
 * **The domain answers in its own time** (takeDirectoryNames()): until
 * then its last name is the one shown, and where it never gave one the
 * rule gives none, so the name there is stays. **Deliberately
 * never the identity**: account and domain still derive who this is; only
 * the shown name follows. LocalDisplayName applies it.
 */
class DisplayNameRule
{
public:
  /** @brief Where the name comes from; the rc's words, never serialized as numbers. */
  enum class Source { Smart, Account, FullName, Directory };

  /** @brief How a full name is composed; `FullName` only. */
  enum class Order { FirstLast, LastFirst };

  /**
   * @param source Where the name comes from.
   * @param order How a full name is composed.
   * @param order_set Whether the rc names the order.
   */
  explicit DisplayNameRule( Source source = Source::Smart, Order order = Order::FirstLast, bool order_set = false ) noexcept;

  [[nodiscard]] Source source() const noexcept;
  [[nodiscard]] Order order() const noexcept;

  /** @brief Whether the rc names the order. */
  [[nodiscard]] bool isOrderSet() const noexcept;

  /** @brief Whether the person may change the name: `AllowDisplayNameChange`, true unless the rc says false. */
  [[nodiscard]] bool isChangeAllowed() const noexcept;
  void setChangeAllowed( bool allowed ) noexcept;

  /** @brief The system account's name, read at start: `Account`'s name and everyone's fallback; empty on a phone. */
  [[nodiscard]] const QString& accountName() const noexcept;
  void setAccountName( const QString& account_name );

  /** @brief Whether the domain is asked: `Directory` always, `Smart` in a verified domain only. */
  [[nodiscard]] bool asksDirectory() const noexcept;

  /** @brief Whether the account verifiably belongs to a domain (LocalIdentity::OsAccountInfo::domainVerified), read at start. */
  void setInVerifiedDomain( bool in_verified_domain ) noexcept;

  /** @brief The domain's answer, whatever it holds: from now on a name missing is missing. */
  void takeDirectoryNames( const DirectoryNames& names );

  /** @brief The name this source takes from what the domain answered; empty where it gave none, or with another source. */
  [[nodiscard]] QString directoryName() const;

  /** @brief The last name the domain gave this account: shown while it does not answer. */
  void setLastDirectoryName( const QString& directory_name );

  /** @brief The name the rule gives for profile, its fallback included, cleaned and within the name's length; empty when it gives none, and the name there is stays. */
  [[nodiscard]] QString nameFor( const UserProfile& profile ) const;

  /** @brief Why nameFor() is not the source's own name, in words for the log; empty while it is, or where the source asks nobody. */
  [[nodiscard]] QString fallbackReason( const UserProfile& profile ) const;

  /** @brief "smart", "account", "fullname" or "directory". */
  [[nodiscard]] static QString sourceWord( Source source );

  /** @brief "firstLast" or "lastFirst". */
  [[nodiscard]] static QString orderWord( Order order );

private:
  /** @brief What the source itself gives for profile, cleaned; empty when it has none. */
  [[nodiscard]] QString sourceName( const UserProfile& profile ) const;

  Source m_source;
  Order m_order;
  bool m_orderSet;
  bool m_changeAllowed{ true };
  QString m_accountName;
  bool m_inVerifiedDomain{ false };
  bool m_directoryAnswered{ false };
  DirectoryNames m_directoryNames;
  QString m_lastDirectoryName;
};

#endif // MM_DISPLAYNAMERULE_H
