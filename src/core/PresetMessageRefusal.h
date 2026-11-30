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

#ifndef MM_PRESETMESSAGEREFUSAL_H
#define MM_PRESETMESSAGEREFUSAL_H

/**
 * @brief Why a preset message could not be added, changed, moved or sent -- local only, never serialized.
 *
 * **A reason, never a bool**: the management screen says what to change,
 * the console answers with it.
 */
enum class PresetMessageRefusal
{
  None,
  EmptyText,   /**< The text is blank: nothing would be sent. */
  TextTooLong, /**< Over a chat message's own limit: it could never be sent. */
  NameTooLong, /**< The name, once cleaned, over TextRules::c_maxPresetMessageNameLength visible characters. */
  ListFull,    /**< TextRules::c_maxPresetMessages are kept already. */
  UnknownId,   /**< No preset message has that id. */
  NumPresetMessageRefusals /**< Sentinel one past the last reason -- iteration only, never a reason. */
};

#endif // MM_PRESETMESSAGEREFUSAL_H
