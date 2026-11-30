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

#ifndef MM_PRESETMESSAGE_H
#define MM_PRESETMESSAGE_H

#include "CoreTypes.h"

#include <QJsonObject>
#include <QList>
#include <QMetaType>
#include <QString>

/**
 * @struct PresetMessage
 * @brief A ready-made text the user writes once and sends again with a tap, with an optional short name.
 *
 * Plain data holder, local, never on the wire: sent, it becomes an
 * ordinary chat message. **A VNumber id, not a QUuid**: a preset never
 * leaves this installation -- not on the wire, not to another device --
 * so it needs no id another node could read; PresetMessageList mints it.
 * **The name is a label, never a key**: two presets may share a name or
 * a text. The order is the list's, not a field. **Persisted in its own
 * encrypted table**, preset_messages: a preset may hold an IBAN, a phone
 * number, an address.
 */
struct PresetMessage
{
  VNumber id = ID_INVALID; /**< Minted by PresetMessageList; ID_INVALID until then (an imported one). */
  QString name;            /**< Optional, one line; empty for none. */
  QString text;            /**< What is sent, exactly as written. */

  /** @brief What every list shows for it: the name when there is one, else the text's first line. */
  [[nodiscard]] QString label() const;
  [[nodiscard]] bool operator==( const PresetMessage& other ) const = default;

  /** @brief The name and the text, as the preset_messages row's encrypted payload holds them. */
  [[nodiscard]] QJsonObject toJsonObject() const;
  /** @brief The name and the text from toJsonObject()'s shape; the id is the row's column, left to the caller. */
  [[nodiscard]] static PresetMessage fromJsonObject( const QJsonObject& json );
};

Q_DECLARE_METATYPE( PresetMessage )

#endif // MM_PRESETMESSAGE_H
