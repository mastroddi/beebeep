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


#ifndef MM_NODECLASS_H
#define MM_NODECLASS_H

#include <QtGlobal>

/**
 * @brief The class a node declares in its Announce.
 *
 * **Standard is every node a person uses** ("no class claimed"); Relay
 * is the headless relay product, which has no circles and is in sight
 * of everyone (CircleSight). The field is on the wire so that later
 * versions can append classes (an always-on anchor, a light node on
 * battery) without a format change.
 * **A value a receiver does not know reads as Standard**, never as a
 * malformed datagram: it is a newer peer's class, not garbage.
 * Append-only, explicit values.
 */
enum class NodeClass : quint8
{
  Standard = 0,
  Relay = 1,
  NumNodeClasses
};

#endif // MM_NODECLASS_H
