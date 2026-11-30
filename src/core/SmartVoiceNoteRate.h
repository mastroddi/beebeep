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

#ifndef MM_SMARTVOICENOTERATE_H
#define MM_SMARTVOICENOTERATE_H

struct MeshConfig;

/**
 * @class SmartVoiceNoteRate
 * @brief Decides the bit rate a voice note is recorded at: the person's, or the lower Bluetooth one when a recipient is reached over Bluetooth only.
 *
 * Core states the facts -- the rate the person configured, and whether any
 * recipient of the chat (the peer, a group's member, anybody for the BEEP)
 * has Bluetooth as its only link right now -- and this class gives the
 * rate; the recorder encodes at it.
 *
 * **Fixed when the recording starts**: a link that changes while the
 * person speaks changes nothing. The note plays the same over whatever
 * link carries it later -- one recorded low and sent over the LAN is only
 * smaller -- so nothing is re-encoded and the Ogg stream never switches
 * rate halfway.
 *
 * **Never above the person's rate**: the Bluetooth rate only lowers it.
 * Over Bluetooth airtime is what counts -- a third less at 16 kbit/s than
 * at 24, on each hop of the mesh -- while Opus at 16 kbit/s still carries
 * wideband speech: nothing a person would miss, nothing said on screen.
 */
class SmartVoiceNoteRate
{
public:
  /**
   * @struct Facts
   * @brief What Core knows when it is asked.
   *
   * **Deliberately bare camelCase fields**: a plain data holder.
   */
  struct Facts
  {
    int configuredBitrateBps{ 0 };       /**< The person's rate, `VoiceMessage/BitrateBps`. */
    bool recipientOverBluetooth{ false }; /**< A recipient has Bluetooth as its only link now (Core::isOverBluetooth()). */
  };

  /** @brief The rate to record at, in bit/s. */
  [[nodiscard]] static int decide( const Facts& facts, const MeshConfig& mesh_config ) noexcept;
};

#endif // MM_SMARTVOICENOTERATE_H
