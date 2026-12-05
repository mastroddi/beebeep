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

#ifndef MM_CHATMESSAGEATTACHMENT_H
#define MM_CHATMESSAGEATTACHMENT_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QMetaType>
#include <QString>

#include <algorithm>

/**
 * @struct ChatMessageAttachment
 * @brief The file, if any, carried by a ChatMessage.
 *
 * Plain data holder with no invariants of its own to protect (a
 * bare-field struct). An empty fileName is this struct's own "no
 * attachment" marker -- no separate presence flag -- the same
 * null-as-marker idiom ChatMessagePayload::groupUuid() already uses for
 * "not a group chat".
 *
 * **contentHash is a real SHA-256 digest of the complete file, computed
 * once before the file is ever offered -- never a metadata
 * fingerprint** (name/size/modified-date), unlike the old BeeBEEP
 * codebase's own `fileInfoHash()`. This is the attachment's actual
 * resume/dedup identity: a receiver with a completed or
 * partially-downloaded transfer sharing this exact hash can reuse or
 * resume it without any other coordination, even across an app restart.
 * The transfer's own live progress (byte offset, state, local path) is
 * deliberately not part of this struct -- see FileTransferRecord, keyed
 * by this ChatMessage's own messageUuid(), not duplicated here.
 *
 * **isVoiceMessage/durationMs**: a voice note recorded in-app is
 * otherwise an ordinary attachment, riding the exact same
 * offer/accept/transfer machinery as any file -- these two fields are
 * the only thing that distinguishes it. isVoiceMessage is deliberately
 * an explicit flag, never inferred from
 * `mimeType.startsWith("audio/")`: a user can also attach a real audio
 * file (a podcast clip, an MP3) via the ordinary "send a file" action,
 * which must keep rendering as a generic file block, never as a
 * voice-note player. durationMs is meaningless (always 0) unless
 * isVoiceMessage is true.
 *
 * **waveform is computed by the sender and shipped with the offer**: up
 * to c_maxVoiceWaveformBars already perceptually-scaled amplitudes, one
 * byte each (0 silent, 255 loudest), so a receiver draws the bubble's
 * real shape immediately -- before the audio itself has finished
 * transferring -- and never has to decode anything to get it. Empty for
 * a non-voice attachment, a voice note whose extraction failed, or one
 * sent without one (the console); the bubble draws flat bars then, never
 * a made-up shape.
 *
 * **reducedForBluetooth**: the file is a photo the sender made smaller to
 * fit a Bluetooth link -- the original stays on the sender's device --
 * so both bubbles say so. Told by the sender, never guessed from the
 * file.
 */
struct ChatMessageAttachment
{
  /** Upper bound on waveform's size -- anything larger arriving from a peer is dropped on decode, see ChatMessagePayload::fromByteArray(). */
  static constexpr int c_maxVoiceWaveformBars = 64;

  /**
   * The longest voice note this build records (VoiceRecorder::maxDurationSeconds()): five minutes.
   * **Deliberately short enough for Bluetooth**: 300 s at the default 24 kbit/s
   * (VoiceRecorder::c_defaultBitrateBps) is about 900 KB, so a note recorded
   * for the LAN still fits Core::c_maxBluetoothFileTransferBytes (1 MiB) when
   * the network drops and only Bluetooth is left; at the Bluetooth rate
   * (16 kbit/s) it is about 600 KB. Saying more takes a new note.
   */
  static constexpr int c_maxVoiceMessageSeconds = 300;

  /**
   * The largest voice note a 6.x peer can send: c_maxVoiceMessageSeconds at
   * Opus's own ceiling of 510 kbit/s is about 19 MB; 24 MiB with the
   * container. **A larger one is an ordinary file** on arrival: never
   * downloaded by itself, never read whole into memory for the vault, it
   * waits for the person like any file.
   */
  static constexpr FileSizeType c_maxVoiceMessageBytes = FileSizeType( 24 ) * 1024 * 1024;

  /**
   * The same for a 5.x peer, whose own setting goes up to 900 s and which
   * may record into WAV: **64 MiB**, held whole in memory on its way into
   * the vault. A 5.x note defaults to 120 s (its `VoiceMessage
   * MaxDuration`), about 22 MB of WAV at 48 kHz stereo 16-bit; 64 MiB is
   * about 5.8 minutes of it, which an rc can still pass. A larger one is
   * an ordinary file, received as a person's file is, never read into
   * memory.
   */
  static constexpr FileSizeType c_maxLegacyVoiceMessageBytes = FileSizeType( 64 ) * 1024 * 1024;

  QString fileName;
  FileSizeType fileSize{ 0 };
  QByteArray contentHash;
  QString mimeType;
  bool isVoiceMessage{ false };
  qint64 durationMs{ 0 };
  QByteArray waveform;
  bool reducedForBluetooth{ false };

  /**
   * @brief This voice note now holds converted's audio: its name, size and length, its MIME type and waveform when it has them.
   *
   * **The length is always converted's**, 0 included: on a 5.x's note it
   * is what this side measured from the bytes, and the 5.x's own word for
   * it is never shown (a WAV may say anything).
   *
   * **Its content hash is kept**: on a note received from a 5.x it is the
   * row's identity, which a later offer of the same note is matched by and
   * which names the note in the vault, whatever bytes it holds.
   */
  void takeConvertedVoice( const ChatMessageAttachment& converted )
  {
    fileName = converted.fileName;
    if( !converted.mimeType.isEmpty() )
      mimeType = converted.mimeType;
    fileSize = converted.fileSize;
    if( !converted.waveform.isEmpty() )
      waveform = converted.waveform.left( c_maxVoiceWaveformBars );
    durationMs = std::max<qint64>( 0, converted.durationMs );
  }
};

Q_DECLARE_METATYPE( ChatMessageAttachment )

#endif // MM_CHATMESSAGEATTACHMENT_H
