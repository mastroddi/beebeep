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


#ifndef MM_PLUGINTRANSLATOR_H
#define MM_PLUGINTRANSLATOR_H

#include <QByteArray>
#include <QTranslator>

/**
 * @class PluginTranslator
 * @brief A QTranslator over a `.qm` already read into memory: the very bytes PluginLoader verified, kept for as long as it lives.
 *
 * **Deliberately loaded from memory, never from the file again**: a `.qm`
 * can replace any text of the application, the safety prompts included,
 * so a signed plugin's translation is read once, its signature checked
 * over those bytes, and these bytes are what the translator answers from.
 * QTranslator::load( const uchar*, int ) does not copy them, hence this
 * class, which owns them.
 */
class PluginTranslator : public QTranslator
{
  Q_OBJECT

public:
  /** @brief Takes qm_bytes; nothing is loaded until loadOwnBytes(). */
  explicit PluginTranslator( const QByteArray& qm_bytes, QObject* parent = nullptr );

  /** @brief Loads the bytes given at construction; false when they are not a translation. */
  [[nodiscard]] bool loadOwnBytes();

private:
  QByteArray m_qmBytes; /**< What load() reads from: must outlive every translate(). */
};

#endif // MM_PLUGINTRANSLATOR_H
