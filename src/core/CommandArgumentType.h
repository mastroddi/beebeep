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


#ifndef MM_COMMANDARGUMENTTYPE_H
#define MM_COMMANDARGUMENTTYPE_H

#include <QString>

/**
 * @brief The JSON type a command argument takes, as `help` prints it -- what a generated tool schema reads.
 *
 * **`Unspecified` prints nothing**: a surface that does not type its
 * arguments (the plugin bridge today) keeps its `help` as it was. `Any` is
 * an argument that genuinely takes more than one JSON type (a value given
 * as a number or as its text form).
 *
 * **No explicit values**: the type crosses the process boundary as its word
 * (commandArgumentTypeWord()), never as a number.
 */
enum class CommandArgumentType
{
  Unspecified,
  String,
  Int,
  Bool,
  Array,
  Object,
  Any
};

/** @brief "string", "int", "bool", "array", "object", "any"; empty for Unspecified. */
[[nodiscard]] inline QString commandArgumentTypeWord( CommandArgumentType type )
{
  switch( type )
  {
  case CommandArgumentType::String:
    return QStringLiteral( "string" );
  case CommandArgumentType::Int:
    return QStringLiteral( "int" );
  case CommandArgumentType::Bool:
    return QStringLiteral( "bool" );
  case CommandArgumentType::Array:
    return QStringLiteral( "array" );
  case CommandArgumentType::Object:
    return QStringLiteral( "object" );
  case CommandArgumentType::Any:
    return QStringLiteral( "any" );
  case CommandArgumentType::Unspecified:
    break;
  }
  return QString();
}

#endif // MM_COMMANDARGUMENTTYPE_H
