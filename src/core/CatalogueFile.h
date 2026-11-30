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

#ifndef MM_CATALOGUEFILE_H
#define MM_CATALOGUEFILE_H

#include "CatalogueEntry.h"

#include <QByteArray>
#include <QList>

/**
 * @class CatalogueFile
 * @brief One `catalogue.json` with its signature, verified and read: the list of what the site offers to install.
 *
 * Refuses the whole on the first failure, in this order: the size; the
 * pure Ed25519 signature over the exact bytes, **before a byte is parsed**;
 * `kind` (a bundle's manifest or `latest.json`, signed by the same key,
 * never passes for a catalogue); `format`; `serial`, a whole number above 0
 * and not lower than the highest accepted, never a date.
 *
 * **A bad entry is dropped, not the file**: one bundle's mistake must not
 * empty the screen. **Fields only grow**: unknown keys are ignored, the
 * file's and each entry's, and a later `format` is read as far as it is
 * understood. A `null` field is an absent one, as `bundle_archive.py` writes
 * for what a manifest does not say.
 */
class CatalogueFile
{
public:
  /** @brief Why a file was refused. Never on the wire, never stored. */
  enum class Refusal : quint8
  {
    None = 0,         /**< Read. */
    TooLong = 1,      /**< The file or its signature over its ceiling. */
    BadSignature = 2, /**< Not signed by the key: including no signature at all. */
    NotACatalogue = 3, /**< Signed, but not JSON of this `kind` and a `format`. */
    BadSerial = 4,    /**< `serial` is not a whole number above 0. */
    OlderSerial = 5   /**< Lower than the highest accepted: an older copy replayed. */
  };

  /** @brief The `kind` this file carries, for ever. */
  static constexpr char c_kind[] = "net.beebeep.catalogue";
  /** @brief The most bytes read of the file. */
  static constexpr qsizetype c_maxBytes = 256 * 1024;
  /** @brief The most bytes read of the signature. */
  static constexpr qsizetype c_maxSignatureBytes = 256;
  /** @brief The most entries kept; those after it are dropped. */
  static constexpr int c_maxEntries = 512;

  /**
   * @brief Verifies and reads one file.
   * @param bytes The file, exactly as signed.
   * @param signature Its `.sig`.
   * @param public_key The Ed25519 key it must be signed by.
   * @param highest_serial The highest serial accepted before; 0 for none.
   * @param max_bundle_bytes `[Plugins] bundleMaxBytes`: an entry claiming more is dropped.
   * @param refusal Set to why it was refused, Refusal::None when read. May be null.
   * @return The file read; a default one when refused.
   */
  [[nodiscard]] static CatalogueFile read( const QByteArray& bytes, const QByteArray& signature, const QByteArray& public_key, qint64 highest_serial, qint64 max_bundle_bytes, Refusal* refusal );

  /** @brief The file's serial; 0 for a refused one. */
  [[nodiscard]] inline qint64 serial() const noexcept;

  /** @brief The entries that passed, in the file's order, one per id: the highest version. */
  [[nodiscard]] inline const QList<CatalogueEntry>& entries() const noexcept;

private:
  qint64 m_serial{ 0 };
  QList<CatalogueEntry> m_entries;
};

inline qint64 CatalogueFile::serial() const noexcept { return m_serial; }
inline const QList<CatalogueEntry>& CatalogueFile::entries() const noexcept { return m_entries; }

#endif // MM_CATALOGUEFILE_H
