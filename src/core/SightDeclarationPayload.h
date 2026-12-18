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

#ifndef MM_SIGHTDECLARATIONPAYLOAD_H
#define MM_SIGHTDECLARATIONPAYLOAD_H

#include "NodeClass.h"

#include <QByteArray>
#include <QList>

/**
 * @class SightDeclarationPayload
 * @brief Network payload of a Message::Type::SightDeclaration: what a peer declares of itself before anything else of it is told -- its node class and its circles as tokens.
 *
 * The first and only message a link carries before our verdict on the peer
 * (the handshake aside): the receiver judges from it whether it accepts the
 * sender, and only then sends its preferences and the rest. The tokens are
 * CircleLinkToken's, bound to the two ends and their keys, under a salt
 * of this declaration's own that travels with them, always
 * CircleLinkToken::c_count of them.
 *
 * **Read entry by entry, never refused for its count**: tokens past
 * c_maxTokens are skipped, a short list is judged as it is; only a
 * truncated stream refuses the payload. Format 1, fields only grow.
 */
class SightDeclarationPayload
{
public:
  /** @brief The most tokens read; the writer writes at most this many. */
  static constexpr int c_maxTokens = 10;

  /** @brief The bytes of a token. */
  static constexpr int c_tokenSize = 8;

  /** @brief The bytes of the salt its tokens were made under (CircleLinkToken::c_saltSize). */
  static constexpr int c_saltSize = 16;

  SightDeclarationPayload() = default;
  /** @brief A declaration of tokens made under salt; one of another size is written as zeros, and its tokens match nothing. */
  SightDeclarationPayload( NodeClass node_class, const QByteArray& salt, const QList<QByteArray>& tokens );

  [[nodiscard]] NodeClass nodeClass() const noexcept { return m_nodeClass; }
  [[nodiscard]] const QByteArray& salt() const noexcept { return m_salt; }
  [[nodiscard]] const QList<QByteArray>& tokens() const noexcept { return m_tokens; }

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads bytes; ok false only for a truncated stream or an empty one.
   */
  [[nodiscard]] static SightDeclarationPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  NodeClass m_nodeClass = NodeClass::Standard;
  QByteArray m_salt{ c_saltSize, '\0' };
  QList<QByteArray> m_tokens;
};

#endif // MM_SIGHTDECLARATIONPAYLOAD_H
