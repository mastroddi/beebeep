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


#ifndef MM_PLUGINBRIDGEWORDS_H
#define MM_PLUGINBRIDGEWORDS_H

#include "DeliveryClass.h"
#include "PluginParticipant.h"
#include "PluginParticipantPath.h"
#include "PluginSessionControlPayload.h"
#include "SendPriority.h"
#include "SharedImageRefusal.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>

/**
 * @namespace PluginBridgeWords
 * @brief The plugin bridge's words for BeeBEEP's enums, both ways, and the JSON shapes of a path and of the participants.
 *
 * **Words, never numbers, on the bridge**: an app written against the SDK
 * page reads `"durable"` and `"relay"`, and a value added later is a new
 * word an older app may ignore, where a number would silently mean
 * something else to it. Every word is camelCase, like the console's.
 */
namespace PluginBridgeWords
{

/** @brief "durable", "fresh", "bounded". */
[[nodiscard]] QString deliveryClassWord( DeliveryClass delivery_class );
/** @brief The class a word names, case-insensitively; false when it names none. */
[[nodiscard]] bool deliveryClassFromWord( const QString& word, DeliveryClass* delivery_class );

/** @brief "control", "chat", "media", "bulk". */
[[nodiscard]] QString priorityWord( SendPriority priority );
/** @brief The priority a word names, case-insensitively; false when it names none. */
[[nodiscard]] bool priorityFromWord( const QString& word, SendPriority* priority );

/** @brief "none", "declined", "busy", "unavailable", "expired", "ended", "error", "notHere", "noMicrophone". */
[[nodiscard]] QString reasonWord( PluginSessionControlPayload::Reason reason );
/** @brief The reason a word names, case-insensitively; false when it names none. */
[[nodiscard]] bool reasonFromWord( const QString& word, PluginSessionControlPayload::Reason* reason );

/** @brief A refused shared image's `code`: "none", "imageNotOffered", "imageTooLarge", "imageNotSupported", "imageBusy". */
[[nodiscard]] QString imageRefusalWord( SharedImageRefusal refusal );
/** @brief The refusal a word names, case-insensitively; None when it names none. */
[[nodiscard]] SharedImageRefusal imageRefusalFromWord( const QString& word );
/** @brief A refused shared image's `error`, in English as every error of the bridge. */
[[nodiscard]] QString imageRefusalText( SharedImageRefusal refusal );

/** @brief {kind: "none"|"direct"|"relay"|"bluetooth", hopCount, rttMsecs (null when unknown), channel: "none"|"probing"|"udp"|"tcp"}. */
[[nodiscard]] QJsonObject pathToJson( const PluginParticipantPath& path );

/** @brief [{userId, displayName}], in the session's order. */
[[nodiscard]] QJsonArray participantsToJson( const QList<PluginParticipant>& participants );

} // namespace PluginBridgeWords

#endif // MM_PLUGINBRIDGEWORDS_H
