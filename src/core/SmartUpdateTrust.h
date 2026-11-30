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

#ifndef MM_SMARTUPDATETRUST_H
#define MM_SMARTUPDATETRUST_H

#include "ReleaseFile.h"
#include "UpdateFileSigner.h"
#include "UpdateTrust.h"

#include <QString>

/**
 * @class SmartUpdateTrust
 * @brief Decides whether a signed update file is accepted, from which key signed it, and what the check keeps afterwards.
 *
 * **The two keys do not have the same powers**, because they are not
 * kept the same way: the online key (the plugins') sits on build
 * machines, the offline one on the maintainer's stick.
 *
 * | | online key | offline key |
 * |---|---|---|
 * | an ordinary file (serial >= floor) | yes | yes |
 * | a page off beebeep.net (https only) | no: refused whole | yes |
 * | lower the floor (`floorReset` above the kept one) | ignored | yes, once per number |
 * | end the online key's trust (`onlineKeyRevoked`) | ignored | yes, for good |
 * | trusted after a revocation | no | yes |
 *
 * **A reset is never replayable**: a file lowers the floor only when its
 * `floorReset` is above the highest one obeyed, which it then becomes --
 * so an old recovery file served again cannot bring older files back.
 * An offline-signed file without one, or with one not above it, is an
 * ordinary file. Pure, so every row is a test.
 */
class SmartUpdateTrust
{
public:
  /** @brief The decision on one file. */
  struct Verdict
  {
    bool accepted{ false }; ///< The file is read: its version may be noted.
    UpdateTrust next;       ///< What to keep: the trust before, changed only by an accepted file.
    QString why;            ///< For the log, English: why it was refused, or what it changed.
  };

  /**
   * @brief Judges \p file, signed by \p signer, against what \p kept.
   * @param signer Which keys verified over the bytes as fetched.
   * @param file The file read (ReleaseFile::fromJson() accepted it).
   * @param kept The trust kept so far.
   */
  [[nodiscard]] static Verdict judge( UpdateFileSigner signer, const ReleaseFile& file, const UpdateTrust& kept );
};

#endif // MM_SMARTUPDATETRUST_H
