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

#ifndef MM_EFFORTLEVEL_H
#define MM_EFFORTLEVEL_H

#include <QMetaType>
#include <QString>

/**
 * @enum EffortLevel
 * @brief How much this node pays for itself on the network: its keepalive budget and its connection budget.
 *
 * Settings > Network's "Normal" / "High" / "Max", default Normal. **Not
 * a size tier the node detects**: three sizes of budget a person
 * chooses, inside each of which the formulas stay continuous -- a LAN
 * of 30 behaves the same at all three. **Only what the node pays for
 * itself**: never the collective costs (the dial cap, the answer
 * jitter), which are not a user preference.
 *
 * Persisted (`[Network] EffortLevel`) and read back from untrusted
 * text, so explicit values, append-only, and a trailing sentinel for
 * the range check.
 */
enum class EffortLevel : quint8
{
  Normal = 0, /**< 25 keepalive packets/s, 100 connections: sized well inside what an idle workstation should spend. */
  High = 1,   /**< 60 packets/s, 200 connections. */
  Max = 2,    /**< 240 packets/s, 300 connections: the most one node is known to hold comfortably, never beyond. */
  NumEffortLevels
};

namespace EffortLevels
{

/** @brief The level's name as settings, the console and logs spell it: "Normal", "High", "Max". */
[[nodiscard]] QString toString( EffortLevel level );

/**
 * @brief Parses a level from its name (case-insensitive) or its number.
 * @param text "Normal"/"High"/"Max" or "0"/"1"/"2".
 * @param ok Optional; false for anything else.
 * @return The level, or Normal when text is not one.
 */
[[nodiscard]] EffortLevel fromString( const QString& text, bool* ok = nullptr );

/**
 * @brief The keepalive budget, in packets per second, the level presets.
 *
 * **One table, deliberately not six more parameters**: the level is only
 * a preset over the two budgets, and those are parameters of their own
 * (`keepaliveBudgetPacketsPerSecond`, `connectionBudget`), so any value
 * is reachable without renaming a level.
 */
[[nodiscard]] int keepaliveBudgetFor( EffortLevel level ) noexcept;

/** @brief The connection budget the level presets -- stored and reported, enforced by nothing yet (an idle close, not built yet, will read it). */
[[nodiscard]] int connectionBudgetFor( EffortLevel level ) noexcept;

} // namespace EffortLevels

Q_DECLARE_METATYPE( EffortLevel )

#endif // MM_EFFORTLEVEL_H
