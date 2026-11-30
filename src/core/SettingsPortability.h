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


#ifndef MM_SETTINGSPORTABILITY_H
#define MM_SETTINGSPORTABILITY_H

#include <QString>
#include <QStringList>
#include <QVariantMap>

class QSettings;

/**
 * @class SettingsPortability
 * @brief Which keys of `beebeep6.ini` are the person's and travel in a backup, and which belong to this computer and stay.
 *
 * One table names every key the product writes, by its exact name or by its
 * group (a prefix "Group/", which also covers the keys a `*ConfigStore` or a
 * concatenation builds at run time); the most specific row wins. A backup
 * takes travelling() of the live file and gives it to apply() on another:
 * the target ends as the backup's person had it -- a travelling key the
 * backup does not carry is removed (that person had the default) -- while
 * what belongs to the target computer is never touched. The gate
 * `scripts/check_settings_keys.py` fails for a key in the sources that no row
 * names.
 *
 * **Deliberately never the master secret** (`[BeeBEEP]`, Kind::Never): a
 * portable copy, or a computer with no keyring, keeps the key that unlocks
 * `beebeep.secrets` in this very file. In a backup it would ship the key
 * beside the data it seals, and written onto another folder it would replace
 * that folder's own -- the secrets travel decrypted and are sealed again
 * under the target's master. apply() never writes, overwrites or removes it,
 * and reports a backup that carries one.
 *
 * **The compact message ids** (`Mesh/NextMessageId/<uuid>`,
 * Kind::TravelsNeverLower): the 32-bit ceiling of the ids reserved for one
 * recipient. The recipient stores the message under a uuid made of the pair
 * and that id, so an id it already holds would be taken for that message
 * again. Every reservation starts at max( the guarded clock's seconds, the
 * kept ceiling ) (CompactMessageIdCounter), so a backup restored on a fresh
 * computer starts at the clock, above every id the original sent since at
 * one a second. The ceiling still travels, and apply() never lowers it, for
 * the one case the clock does not cover: a burst of more than one message a
 * second to one recipient runs ahead of the clock by that many seconds, and
 * the kept ceiling holds that lead.
 */
class SettingsPortability
{
public:
  /** @brief What a backup does with one key. */
  enum class Kind
  {
    Travels,           /**< The person's: exported; on a restore written over the target's, and removed there when the backup has none. */
    TravelsNeverLower, /**< A counter that only grows: exported; on a restore the higher of the two, never removed. */
    Stays,             /**< This computer's: not exported; on a restore never touched, and dropped from a backup that carries it. */
    Never,             /**< A secret's place: not exported; on a restore never touched, and a backup that carries it is reported. */
    Unknown            /**< No row names it: not exported; on a restore dropped and reported. */
  };

  SettingsPortability() = delete;

  /** @return The kind of key: the row of its exact name, or of its longest group prefix; Unknown when none names it. */
  [[nodiscard]] static Kind kindOf( const QString& key );

  /** @return Every key of settings whose kind is Travels or TravelsNeverLower, with its value: what a backup carries. */
  [[nodiscard]] static QVariantMap travelling( const QSettings& settings );

  /**
   * @brief Makes target hold the backup's travelling keys, as the backup's person had them.
   *
   * Removes every Travels key of target that keys does not carry, writes every
   * Travels key of keys, and every TravelsNeverLower one unless target holds a
   * higher or equal number; never writes, overwrites or removes a Stays, Never
   * or Unknown key of target.
   * @param keys What travelling() gave on the backup's side.
   * @param target The settings file restored into.
   * @return The keys of keys that were not written because no row lets them travel (Stays, Never, Unknown).
   */
  [[nodiscard]] static QStringList apply( const QVariantMap& keys, QSettings& target );
};

#endif // MM_SETTINGSPORTABILITY_H
