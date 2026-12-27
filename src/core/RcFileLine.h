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

#ifndef MM_RCFILELINE_H
#define MM_RCFILELINE_H

#include <QString>

/**
 * @struct RcFileLine
 * @brief One key written in beebeep.rc, and what this version made of it: the log says one per key, in the file's order.
 */
struct RcFileLine
{
  /** @brief What this version made of the key. */
  enum class Verdict
  {
    Used,         /**< A key of this version, read as written. */
    UsedAs,       /**< A 5.x key, read as `otherKey`. */
    NewKeyWins,   /**< A 5.x key whose `otherKey` the same file also sets: that one is read. */
    NotUsedAlone, /**< A 5.x key that meant something only with `otherKey`, which the file does not set. */
    NotUsed,      /**< A 5.x key this version has a counterpart for, which the rc cannot set yet. */
    NoMeaning,    /**< A 5.x key with nothing here it could set. */
    Unknown       /**< No reader of this version takes it, and no 5.x client read it (or the file is not a 5.x one). */
  };

  QString section;  /**< As written; "Plugins/<id>" for a plugin's own. */
  QString key;      /**< As written. */
  QString value;    /**< As written, a list joined by ", ". */
  Verdict verdict{ Verdict::Unknown };
  bool isJoined{ false }; /**< Its line ends with a backslash, which joins it with the next: `value` may hold that one too. */
  QString otherKey; /**< "Section/Key": the new key for UsedAs and NewKeyWins, the 5.x partner for NotUsedAlone; empty otherwise. */
};

#endif // MM_RCFILELINE_H
