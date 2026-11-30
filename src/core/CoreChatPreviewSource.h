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
#ifndef MM_CORECHATPREVIEWSOURCE_H
#define MM_CORECHATPREVIEWSOURCE_H

#include "ChatPreviewSource.h"

class Core;

/**
 * @class CoreChatPreviewSource
 * @brief A ChatPreviewSource that reads Core itself: for a caller on Core's thread.
 *
 * **Deliberately in the core library**: an interface class that still
 * holds Core uses it, so that the preview's own code never includes
 * Core.h. It goes when its last caller reads the published state.
 */
class CoreChatPreviewSource : public ChatPreviewSource
{
public:
  /** @param core Must outlive this object. */
  explicit CoreChatPreviewSource( const Core& core ) noexcept;

  [[nodiscard]] User findUser( VNumber user_id ) const override;
  [[nodiscard]] Group findGroupByUuid( const QUuid& group_uuid ) const override;
  [[nodiscard]] std::optional<PluginManifest> findPluginManifest( const QString& plugin_id ) const override;
  [[nodiscard]] PluginSession findPluginSession( const QUuid& session_id ) const override;

private:
  const Core& m_core;
};

#endif // MM_CORECHATPREVIEWSOURCE_H
