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


#ifndef MM_SCREENSHAREVIEWERTILES_H
#define MM_SCREENSHAREVIEWERTILES_H

#include <QHash>
#include <QList>

/**
 * @struct ScreenShareViewerTiles
 * @brief What one viewer holds, as the sharer's encoder knows it: a hash per tile, which are lossy and since when, its cache slots, its pointer shape.
 *
 * **Exact without a round trip** because TCP delivers in order and the
 * sharer names every cache slot (NX's rule): after a frame is sent, the
 * viewer holds what it says, and a keyframe starts it over. A plain data
 * holder; ScreenShareEncoder decides.
 */
struct ScreenShareViewerTiles
{
  quint32 codecs{ 0 };
  int slotCount{ 0 };              ///< How many tiles its cache takes (its cacheBytes over a whole tile's bytes); 0: no cache references.
  QList<quint64> held;             ///< Per tile, the hash of what it holds; 0 for nothing known.
  QList<bool> lossy;               ///< Per tile, held at the moving quality: refreshed once it stops changing.
  QList<qint64> heldSinceMsecs;    ///< Per tile, when what it holds was sent.
  quint64 cursorShapeSerial{ 0 };  ///< The pointer shape it has (ScreenShareSourceInterface::cursorShapeSerial()); 0 for none.
  QHash<quint64, qint32> slotOfHash; ///< Its cache: which slot holds a tile of that hash.
  QHash<qint32, quint64> hashOfSlot;
  QHash<qint32, bool> slotLossy;
  QList<qint32> slotsByUse;        ///< The least recently used first: the next to be overwritten once every slot is taken.
};

#endif // MM_SCREENSHAREVIEWERTILES_H
