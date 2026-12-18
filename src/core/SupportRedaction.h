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


#ifndef MM_SUPPORTREDACTION_H
#define MM_SUPPORTREDACTION_H

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

/**
 * @class SupportRedaction
 * @brief The one rule for what the support file never carries: secrets, and the person's own profile beyond their name.
 *
 * Every settings file and every JSON object the support file holds goes through here, so the rule lives once.
 *
 * - **A secret by its name**: a key whose last part holds `password`, `secret`, `private`, `key` or `token` (any case) keeps its
 *   name, its value becomes `<removed>`. **Deliberately by name, not by a list of keys**: a key added later and named for what
 *   it is -- `Foo/ApiToken` -- is removed with no change here; a name caught too widely (a public key) costs a support reader
 *   nothing. The OS keyring is never read at all. **In JSON a number or a bool under such a name stays**: no secret of ours is
 *   one, and a counter named for a key is what a support reader looks for. A settings file holds text only, so there
 *   every such value goes.
 * - **The profile's personal fields** -- first and last name, email, phone, birth date, location, the free text -- become
 *   `<set>` or `<empty>`: whether one is filled can matter to a problem, its content never does. The display name stays: the
 *   log names people by it anyway.
 * - **An address keeps its host alone**: in a settings file, a value that is an address (`https://host/...`), under any key, is
 *   shown as `https://host/<removed>`: the folder of an administrator's `Source` may be one they keep to themselves.
 */
class SupportRedaction
{
public:
  SupportRedaction() = delete;

  /** @brief What a key's value becomes in the support file. */
  enum class Rule
  {
    Keep,
    Remove,       ///< the value written as `<removed>`
    SayIfFilled   ///< the value written as `<set>` or `<empty>`
  };

  /** @brief The rule for key: a settings key (`Group/Name`) or a JSON member's name. */
  [[nodiscard]] static Rule ruleFor( const QString& key );

  /** @brief value as a settings key's is shown, under ruleFor( key ): as written, `<removed>`, `<set>` or `<empty>`, on one line; an address with its host alone. */
  [[nodiscard]] static QString shownValue( const QString& key, const QVariant& value );

  /**
   * @brief An INI settings file (beebeep6.ini, beebeep.rc) as text, one `Group/Key = value` per line in key order, each value under
   * ruleFor(); empty when the file cannot be read.
   */
  [[nodiscard]] static QByteArray cleanedSettings( const QString& file_path );

  /** @brief object with every member, at any depth, under ruleFor(); a number or a bool is kept under Rule::Remove. */
  [[nodiscard]] static QJsonObject cleanedJson( const QJsonObject& object );

  /** @brief array with every object in it, at any depth, under ruleFor(). */
  [[nodiscard]] static QJsonArray cleanedJson( const QJsonArray& array );

  static constexpr const char* c_removed = "<removed>";
  static constexpr const char* c_set = "<set>";
  static constexpr const char* c_empty = "<empty>";
};

#endif // MM_SUPPORTREDACTION_H
