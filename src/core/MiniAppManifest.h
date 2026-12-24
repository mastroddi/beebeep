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


#ifndef MM_MINIAPPMANIFEST_H
#define MM_MINIAPPMANIFEST_H

#include "MiniAppInfo.h"
#include "PluginManifest.h"

#include <QByteArray>
#include <QDate>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>

/**
 * @class MiniAppManifest
 * @brief The `manifest.json` of a mini-app bundle, read and checked: what a bundle is before any of its files is opened.
 *
 * `{ "id", "name": { "en": ..., "it": ... }, "version", "category", "sdk",
 * "modes": [...], "bundle": { "entry", "files": { path: sha256 } } }`. The
 * loader gives it the manifest's bytes **after** their signature was
 * checked, so what is parsed is exactly what was signed; the file list it
 * returns is what MiniAppBundle::load() reads and checks when a session
 * opens, so one signature covers every file of the bundle.
 *
 * **The modes are data, and only the fields a page can use are accepted**:
 * pace, players, required path, `persistent`, `headerAction`, `inChatMenu`, `iconName`.
 * `needsLiveChannel`, `rings`, `needsMicrophone` and `capturesScreen` are
 * refused when present -- a page has no live channel, no ring and no
 * microphone, and capturing the screen is a native act. **What a person
 * reads of it**, every field optional and checked here for its form: `icon`
 * (a listed `.png`), `author { name, url }`, `description` by language,
 * `homepage`, `license` (SPDX), `released` (YYYY-MM-DD, never compared with
 * this computer's clock) and `screenshot { file, caption }` (a listed
 * `.webp`); info() gives them in one language. **Names are per
 * language** (`en` required): a bundle has no `.qm`, and the picker and the
 * invitation card show its name before any page runs; toPluginManifest()
 * chooses one for the language BeeBEEP runs in. Unknown keys are ignored:
 * fields only grow.
 */
class MiniAppManifest
{
public:
  /** @brief The version of `beebeep.js`'s command set this BeeBEEP offers a page: a bundle written for a newer one is refused with "update BeeBEEP", never run half-way. */
  static constexpr int c_supportedSdk = 1;

  /** @brief At most this many modes: a decode bound, as the external form's. */
  static constexpr int c_maxModes = 32;

  /** @brief A description or a caption: at most this many characters (Unicode code points) per language, one line for the site and the info card. */
  static constexpr int c_maxDescriptionChars = 120;

  /** @brief The author's name: at most this many characters. */
  static constexpr int c_maxAuthorNameChars = 64;

  /** @brief The icon's side, in pixels: a PNG of exactly c_iconSide x c_iconSide. */
  static constexpr int c_iconSide = 256;

  /** @brief The icon's file at most this many bytes: a palette PNG of a flat drawing is 5-12 KB, and a bundle crosses Bluetooth LE at a few KB/s. */
  static constexpr int c_iconMaxBytes = 24 * 1024;

  /** @brief The screenshot's file at most this many bytes, as the bundle checker requires: a phone-shaped WebP of 270 x 584 is 6-15 KB. */
  static constexpr int c_screenshotMaxBytes = 24 * 1024;

  /** @brief One mode as the manifest declares it: the PluginMode with its English name, and the names in every language the file gives. */
  struct Mode
  {
    PluginMode mode;
    QMap<QString, QString> names; /**< Language (`en`, `it`, `pt_BR`) -> name. */
  };

  MiniAppManifest() = default;

  /**
   * @brief Parses bytes as a bundle's manifest.
   * @param bytes The manifest.json as shipped; untrusted.
   * @param error Set to why, in English, when the result is invalid.
   * @return The manifest, or an invalid one: not JSON, an id that breaks PluginId::isValid(), a version below 1, no `en` name, an unknown category,
   *         no `bundle` object, an entry that is not one of the files nor an `.html`, a path or type a bundle may not carry (MiniAppBundle), a hash that is not 64 hex digits, a mode that is wrong or asks for what a page cannot have.
   *         **An `sdk` above c_supportedSdk is read no further**: the id, the names, the version and the sdk alone, valid, so the caller says
   *         "update BeeBEEP" (isSdkSupported() false) whatever names of a later command set the rest uses. Hence the rule: a new value of
   *         any manifest enum, or a new file type, comes with a new sdk.
   */
  [[nodiscard]] static MiniAppManifest fromJson( const QByteArray& bytes, QString* error = nullptr );

  /** @brief The `sdk` of a manifest's bytes, read alone before anything else; 0 when they hold none that reads. */
  [[nodiscard]] static int sdkOf( const QByteArray& bytes );

  [[nodiscard]] bool isValid() const noexcept { return !m_id.isEmpty(); }
  [[nodiscard]] const QString& id() const noexcept { return m_id; }
  [[nodiscard]] quint32 version() const noexcept { return m_version; }
  [[nodiscard]] PluginManifest::Category category() const noexcept { return m_category; }
  /** @brief The version of the command set the bundle was written for (never below 1). */
  [[nodiscard]] int sdk() const noexcept { return m_sdk; }
  /** @brief True when this BeeBEEP offers the page what it needs (sdk() <= c_supportedSdk). */
  [[nodiscard]] bool isSdkSupported() const noexcept { return m_sdk <= c_supportedSdk; }
  [[nodiscard]] const QString& entry() const noexcept { return m_entry; }
  /** @brief Bundle-relative path -> SHA-256 (32 bytes): every file the bundle serves, the signed list. */
  [[nodiscard]] const QHash<QString, QByteArray>& files() const noexcept { return m_files; }
  [[nodiscard]] const QString& storeUrl() const noexcept { return m_storeUrl; }
  /** @brief The icon's bundle path (one of files(), a `.png`); empty for none. */
  [[nodiscard]] const QString& iconPath() const noexcept { return m_iconPath; }
  /** @brief The screenshot's bundle path (one of files(), a `.webp`); empty for none. */
  [[nodiscard]] const QString& screenshotPath() const noexcept { return m_screenshotPath; }
  [[nodiscard]] const QMap<QString, QString>& names() const noexcept { return m_names; }
  [[nodiscard]] const QList<Mode>& modes() const noexcept { return m_modes; }

  /** @brief The bundle's name in language (`it`, `pt_BR`): the exact one, then the language part alone, then English. */
  [[nodiscard]] QString nameFor( const QString& language ) const;

  /** @brief The PluginManifest a MiniAppPlugin declares: names chosen for language, no icon, no session screen of its own here. */
  [[nodiscard]] PluginManifest toPluginManifest( const QString& language ) const;

  /** @brief What the manifest says of the bundle for a person, its texts in language (as nameFor() picks); the icon's bytes left to the loader. */
  [[nodiscard]] MiniAppInfo info( const QString& language ) const;

  /** @brief The word of names for language in names: the exact key, the part before `_` or `-`, then `en`; empty when names is empty. */
  [[nodiscard]] static QString pickName( const QMap<QString, QString>& names, const QString& language );

private:
  /** @brief Reads into manifest the fields a person reads (icon, author, description, homepage, license, released, screenshot), its files already read; false with *why set on a bad one. */
  static bool readFace( const QJsonObject& json, MiniAppManifest* manifest, QString* why );

  QString m_id;
  quint32 m_version{ 0 };
  PluginManifest::Category m_category{ PluginManifest::Category::Game };
  int m_sdk{ 1 };
  QString m_entry;
  QHash<QString, QByteArray> m_files;
  QString m_storeUrl;
  QMap<QString, QString> m_names;
  QList<Mode> m_modes;
  QString m_iconPath;
  QString m_authorName;
  QString m_authorUrl;
  QMap<QString, QString> m_descriptions;
  QString m_homepage;
  QString m_license;
  QDate m_released;
  QString m_screenshotPath;
  QMap<QString, QString> m_screenshotCaptions;
};

#endif // MM_MINIAPPMANIFEST_H
