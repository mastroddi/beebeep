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

#ifndef MM_USERAVATARIMAGEPROVIDER_H
#define MM_USERAVATARIMAGEPROVIDER_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QCache>
#include <QImage>
#include <QQuickImageProvider>

class CoreClient;
class UserMedia;

/**
 * @class UserAvatarImageProvider
 * @brief Bridges a real User/Group avatar (or, absent one, a generated placeholder: a person's initials, a group's people glyph) to QML's Image element.
 *
 * Given an id, it looks up whichever entity owns it (`Group` first, then
 * `User` -- see requestImage()'s own comment on why that order is safe)
 * and renders its real avatar image if one exists (a local edit via
 * `Core::updateLocalAvatar()`, one synced from a peer, a group's), as
 * the users Core published last hold it,
 * falling back otherwise to `Avatar::generate()`'s initials for a person and
 * `Avatar::generateGroup()`'s people glyph for a group, so that a group is
 * never drawn as a person.
 *
 * Registered once, under the "useravatar" scheme, in `src/app/Main.cpp` via
 * `QQmlApplicationEngine::addImageProvider()` -- the engine takes
 * ownership from that point on.
 *
 * **Needs a `CoreClient&`** (a real lookup, not just rendering
 * already-known-to-QML display-name/color strings) -- constructed
 * in `src/app/Main.cpp` alongside the other interface objects, not
 * before `startServices()` succeeds. Each request takes the published
 * state shared (CoreClient::sharedState()), so a publication applied
 * meanwhile never changes what it reads.
 *
 * id format: `"<numericId>/<versionMs>/<percent-encoded fallbackDisplayName>/<percent-encoded fallbackColorHex>"`,
 * built by `src/qml/components/AvatarImage.qml`, optionally followed by
 * `"/<share>"`: the percent of the square the avatar takes, centred in a
 * transparent margin (50 to 99; anything else, the whole square) -- the
 * avatar tab's icon, the same box as every tab's icon with a smaller face. `versionMs` is never
 * parsed here -- its only job is making the URL string itself change
 * whenever the underlying avatar does (`lastModified().toMSecsSinceEpoch()`,
 * exposed as a role/property by every model that already has a
 * `userId`/`chatId` -- see e.g. `UserListModel::AvatarVersionRole`), which
 * is what actually makes QML re-invoke requestImage() instead of serving a
 * cached image forever; `QQuickImageProvider` has no other way to be told
 * "this id's own data changed."
 *
 * **Decodes here, once per picture**: core keeps avatars as PNG bytes and
 * never decodes them (see PngImage), so this is where they become pixels. A
 * QCache keyed by the avatar's hash holds the decoded images, so one picture
 * shown at several sizes (list, header, detail, tray) is decoded once; a new
 * avatar has a new hash, so nothing is ever invalidated by hand. The bytes'
 * `IHDR` was already bounded to 512x512 by core, so a decode is never a
 * decompression bomb. **Deliberately synchronous** (no `Image.asynchronous`):
 * an asynchronous request would run off the GUI thread, and the decoded
 * pictures' cache is not guarded.
 */
class UserAvatarImageProvider : public QQuickImageProvider
{
public:
  /**
   * @brief Constructs the provider as an Image-type provider (both Avatar::generate() overloads return a plain QImage).
   * @param client The door to Core, whose state avatar ids are resolved against; must outlive this provider.
   */
  explicit UserAvatarImageProvider( CoreClient& client );

  /**
   * @brief Resolves id to whichever real avatar or placeholder currently applies, at the requested size.
   * @param id "<numericId>/<versionMs>/<percent-encoded fallbackDisplayName>/<percent-encoded fallbackColorHex>[/<share>[/initials|/group]]"; "initials" draws a person's generated avatar even where they set a photo, a group keeping its picture; "group" draws a group's placeholder for a group no lookup finds yet.
   * @param size Set to the returned image's actual size, per QQuickImageProvider's own contract.
   * @param requestedSize The size QML asked for; an invalid/empty size falls back to a small square default.
   */
  QImage requestImage( const QString& id, QSize* size, const QSize& requestedSize ) override;

  /** @brief The id of numeric_id's avatar for a caller in C++, which keeps no cached image: what AvatarImage.qml builds, without a version. */
  [[nodiscard]] static QString idOf( VNumber numeric_id, const QString& fallback_name, const QString& fallback_color_hex );

private:
  /** @brief The decoded picture of a Photo avatar, from m_decodedAvatars or freshly decoded into it; null if the bytes do not decode. */
  [[nodiscard]] QImage decodedAvatar( const UserMedia& avatar_media );

  CoreClient& m_client;
  QCache<QByteArray, QImage> m_decodedAvatars; ///< Keyed by UserMedia::hash(), cost in KiB.

};

#endif // MM_USERAVATARIMAGEPROVIDER_H
