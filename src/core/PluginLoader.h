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


#ifndef MM_PLUGINLOADER_H
#define MM_PLUGINLOADER_H

#include "ExternalPlugin.h"
#include "PluginInterface.h"
#include "PluginLoadNotice.h"
#include "PluginManifestFile.h"
#include "PluginPolicy.h"
#include "PluginTranslationSource.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

class ExternalAppLauncherInterface;
class MiniAppManifest;
struct MiniAppInfo;
class MiniAppServer;
class PluginBridgeServer;
class PluginHost;
class PluginInterface;
class QPluginLoader;
class QTranslator;

/**
 * @class PluginLoader
 * @brief Finds the plugin libraries in the plugin folders, checks each one before opening it, and hands the ones that pass to PluginHost.
 *
 * One plugin is one subfolder of a root (`plugins/` beside the
 * executable -- `Contents/Resources/plugins/` in a macOS bundle, its
 * library under `Contents/PlugIns/<name>/` -- and `plugins/` under the
 * data folder) holding `manifest.json`, the library, its
 * `<library>.sig` and its `.qm` files. A subfolder without a manifest is not a plugin and is skipped
 * in silence -- Qt's own `plugins/` beside the executable has such
 * subfolders. The checks, in this order, each one before the next costs
 * anything: the policy (`enabled`, then the manifest's category against
 * `disabledCategories` -- **a disabled category's library is never
 * opened and gets no notice**, as the administrator's category switch
 * wants); the signature (pure Ed25519 over the library's bytes,
 * `<library>.sig`, PluginSigningKey.h, unless `allowUnsigned`); the IID
 * from the library's metadata (another interface version is refused
 * before any of its code runs); the manifest compiled into the library
 * against the one on disk (id, version, category); then the plugin's
 * own translation is installed, the library instantiated, its
 * manifest() compared again and the plugin registered. What is refused
 * for a reason the user should know is a PluginLoadNotice, given to the
 * host (PluginHost::addLoadNotice()).
 *
 * **A translation is installed on the application's thread alone**:
 * QCoreApplication::installTranslator() sends the application an event,
 * which only its own thread may do (a Debug Qt asserts). A loader on
 * another thread -- the application's, on Core's -- leaves them to its
 * caller: translationSources() there, installTranslation() for each on
 * the application's thread, then loadAll() there under
 * setTranslationsByCaller(); a loader on the application's thread (the
 * tests) installs them itself.
 *
 * **The bundle form**: a manifest with a `"bundle"` object (MiniAppManifest)
 * is a mini-app, an HTML5 page BeeBEEP serves, and no code of it runs in
 * this process. Its signature is `manifest.json.sig`, pure Ed25519 over the
 * manifest's bytes, which list every file's SHA-256 -- one signature
 * covers the whole bundle; the files are read and checked when a session
 * opens, never at load. **Which copy wins differs from a library's**: the
 * highest version among the copies that pass the checks, the earlier
 * root's on a tie, so a newer game in the data folder replaces the
 * package's without an app update while an older copy never shadows a
 * newer one. **A newer copy replaces the older in place** (replaceBundle()):
 * the registered MiniAppPlugin takes the new manifest and files, so no
 * session of the game ends -- an unregister would end them all, for every
 * participant. A third root, scanBundledFolder(), is the app's own resources
 * (the phones' games), unsigned for the static plugins' reason: the app is
 * signed as a whole.
 *
 * **Owns what it loads**: the QPluginLoader (which owns the instance),
 * the translator; unloadAll() unregisters every plugin from the host
 * **first** -- the host then deletes the plugin's sessions, whose code is
 * in the library -- and unloads the library after. The static form of the
 * same plugins (Q_IMPORT_PLUGIN, mobile) takes the same path from the IID
 * check on through loadStaticPlugins().
 */
class PluginCopyFolder;

class PluginLoader : public QObject
{
  Q_OBJECT
public:
  explicit PluginLoader( PluginHost& host, QObject* parent = nullptr );
  ~PluginLoader() override;

  PluginLoader( const PluginLoader& ) = delete;
  PluginLoader& operator=( const PluginLoader& ) = delete;
  PluginLoader( PluginLoader&& ) = delete;
  PluginLoader& operator=( PluginLoader&& ) = delete;

  /** @brief The administrator's switch, read before scanning (RcPolicy::pluginPolicy()). Default: plugins on, signatures required, no external app (PluginPolicy). */
  void setPolicy( const PluginPolicy& policy );
  [[nodiscard]] inline const PluginPolicy& policy() const noexcept;

  /** @brief The raw 32-byte Ed25519 public key signatures are verified against; PluginSigningKey.h's by default. A test's seam. */
  void setSigningPublicKey( const QByteArray& public_key );

  /** @brief The language whose `<name>_<language>.qm` is installed from each plugin's folder, `<name>` the id's last component as the library's (TranslationLoader::language()); empty installs none. */
  void setLanguage( const QString& language );

  /**
   * @brief True: the caller installs the plugins' translations (translationSources(), installTranslation()) and the loader never does.
   *
   * For a loader on a thread other than the application's. False, the default: the loader installs each one itself, before
   * the instance, and must then run on the application's thread -- on another it installs none, with a warning.
   */
  void setTranslationsByCaller( bool by_caller );

  /** @brief The web server a mini-app bundle's pages are served by (with the bridge of setBridge()); without it a bundle's manifest is skipped with a debug line. Outlives the loader's plugins: unloadAll() runs first. */
  void setMiniAppServer( MiniAppServer* server );

  /**
   * @brief Where external plugins' sessions go: the bridge and the launcher their endpoints use.
   *
   * Without them (the tests of libraries, a build that wants none) an external manifest is skipped with a debug line. Both
   * outlive the loader's plugins: unloadAll() runs first.
   */
  void setBridge( PluginBridgeServer* server, ExternalAppLauncherInterface* launcher );

  /**
   * @brief Loads every plugin subfolder of root_folder (a missing or empty root loads nothing, in silence).
   *
   * The library of `root_folder/<name>` is looked for in `library_root_folder/<name>` when that is given, in the plugin's own
   * folder otherwise; the manifest, `<library>.sig` and the `.qm` files stay in the plugin's folder either way. **Why**: a
   * macOS bundle keeps code and data apart -- the libraries under `Contents/PlugIns`, everything else under
   * `Contents/Resources` -- or its code signature cannot seal it.
   * @return How many plugins were registered from it.
   */
  int scanFolder( const QString& root_folder, const QString& library_root_folder = QString() );

  /**
   * @brief Loads the mini-app bundles of root_folder, the application's own resources (`:/miniapps`): signed as part of the app, so no `.sig` is looked for.
   *
   * A folder that is no bundle (a library, an external manifest) is skipped in silence: there is no code to open from a resource. The category switch and the version rule apply as for any root.
   * @return How many bundles were registered from it.
   */
  int scanBundledFolder( const QString& root_folder );

  /**
   * @brief Scans both plugin roots, in the order the policy says: application_plugins_folder (beside the executable) first, or data_plugins_folder first under `dataFolderFirst`.
   *
   * The first copy of an id wins; a later one is skipped with a warning naming both and listed (PluginHost::skippedPlugins(),
   * Reason::Shadowed). **Deliberately the package's copy first by default**: the folder beside the executable is written by
   * the installation only, the data folder by anything running as the user, and a signature proves the code is ours, not
   * that it is the latest. `dataFolderFirst` (the rc only) lets a developer try a new build of a packaged plugin without
   * reinstalling; the signature rule is the same either way. application_libraries_folder, when given, is where the
   * application folder's libraries are (scanFolder()'s library_root_folder); the data folder keeps each library beside its
   * manifest. bundled_folder, when given, is scanBundledFolder()'s root, scanned right after the application folder (the
   * package's), so on a tie of versions a bundle's package copy wins over the data folder's.
   * @return How many plugins were registered from all.
   */
  int scanPluginFolders( const QString& application_plugins_folder, const QString& data_plugins_folder,
                         const QString& application_libraries_folder = QString(), const QString& bundled_folder = QString() );

  /**
   * @brief Registers the plugins linked into this executable (QPluginLoader::staticPlugins(), the mobile form) that pass the same checks from the IID on.
   *
   * A static plugin has no folder: its `.qm` is looked for under `:/plugins/<name>/`, `<name>` the id's last component.
   * @return How many plugins were registered.
   */
  int loadStaticPlugins();

  /**
   * @brief Loads every plugin there is, in the order whose first copy of an id wins: the static plugins linked into the executable, then both folders as scanPluginFolders() orders them.
   *
   * **Deliberately the static ones first**: they are part of the signed package (the phones' call plugin), so a folder copy
   * with the same id -- a library or an external manifest -- never shadows them; it is skipped with a warning, as any duplicate.
   * Only the two folders' order is open to change, never ahead of the static ones.
   * @return How many plugins were registered.
   */
  int loadAll( const QString& application_plugins_folder, const QString& data_plugins_folder,
               const QString& application_libraries_folder = QString(), const QString& bundled_folder = QString() );

  /**
   * @brief Where the translations of the plugins loadAll() would instantiate are, in its order, the first copy of an id alone: a static plugin's, a library's that passes every check before its instance. Registers nothing.
   *
   * A bundle or an external plugin has no translator to install (a bundle names itself from its manifest), so no folder of
   * bundles is read. **Deliberately the library's checks, signature included**: a `.qm` can replace any text of the
   * application, not only the plugin's own. They run again in loadAll(), which gives the notices; here they are silent. A
   * copy that a bundle or an external plugin of the same id shadows may be listed: loadedTranslationSources() says which
   * translators are in use.
   * @return Empty when plugins are off or no language is set.
   */
  [[nodiscard]] QList<PluginTranslationSource> translationSources( const QString& application_plugins_folder, const QString& data_plugins_folder,
                                                                   const QString& application_libraries_folder = QString() ) const;

  /**
   * @brief The translation of source for language, installed on the application; null when there is none. On the application's thread alone.
   *
   * **A signed plugin's `.qm` is signed too** (source.signingPublicKey not
   * empty): the file is read once, `<file>.qm.sig` checked over those bytes,
   * and the same bytes loaded (PluginTranslator). An unsigned or badly
   * signed one is ignored with a warning, never fatal: the plugin loads in
   * its source language.
   */
  [[nodiscard]] static std::unique_ptr<QTranslator> installTranslation( const QString& language, const PluginTranslationSource& source );

  /** @brief The translation sources of the loaded plugins that may have one (the static ones and the libraries), in load order. */
  [[nodiscard]] QList<PluginTranslationSource> loadedTranslationSources() const;

  /**
   * @brief Registers the bundle folder folder (a plugin subfolder with its manifest, signature and files), through the same checks and the same version rule as a scan: for a bundle just installed.
   * @return True when it was registered; false (with a notice kept, or a debug line for a skip) otherwise.
   */
  bool registerBundleFolder( const QString& folder );

  /** @brief True when signature (64 raw bytes) is a valid signature of manifest_bytes under the plugin signing key; a bundle's, read from a file or an archive. */
  [[nodiscard]] bool isManifestSignatureValid( const QByteArray& manifest_bytes, const QByteArray& signature ) const;
  /** @brief The same check under public_key: for a worker thread, which reads nothing of the loader. */
  [[nodiscard]] static bool isManifestSignatureValid( const QByteArray& public_key, const QByteArray& manifest_bytes, const QByteArray& signature );
  /** @brief The plugin signing key the signatures are checked under (setSigningPublicKey()'s, or the built-in one). */
  [[nodiscard]] const QByteArray& signingPublicKey() const noexcept { return m_signingPublicKey; }

  /** @brief The version of the loaded bundle plugin_id; 0 when none is loaded or it is another form (a library, an external app). */
  [[nodiscard]] quint32 loadedBundleVersion( const QString& plugin_id ) const;

  /**
   * @brief Unregisters the loaded bundle plugin_id (its folder being removed), then registers again the copies of it the version
   * rule had skipped -- the package's, an older one -- through the same checks, the highest version winning.
   * @return False when plugin_id is no bundle this loader registered.
   */
  bool unloadBundle( const QString& plugin_id );

  /** @brief Unregisters every loaded plugin from the host, removes its translator and unloads its library. Called by the destructor. */
  void unloadAll();

  /** @brief The ids of the plugins this loader registered, in load order. */
  [[nodiscard]] QStringList loadedPluginIds() const;

  /** @brief The file plugin_id's library was loaded from: its own path, or its verified private copy (privateLibraryCopy()); empty for a static plugin, a bundle, an external one or an id not loaded. */
  [[nodiscard]] QString loadedLibraryPath( const QString& plugin_id ) const;

  /** @brief Every notice given to the host so far, in order: the host's own list (PluginHost::loadNotices()), kept once. */
  [[nodiscard]] const QList<PluginLoadNotice>& notices() const noexcept;

private:
  struct LoadedPlugin
  {
    QString id;
    QString path;                              /**< The library, or ":static" for a linked-in plugin. */
    PluginInterface* plugin{ nullptr };        /**< Owned by the QPluginLoader (or static), or by external below. */
    std::unique_ptr<ExternalPlugin> external;  /**< An external plugin's own object; null for a library. */
    std::unique_ptr<PluginInterface> bundle;   /**< A mini-app bundle's own object (a MiniAppPlugin); null otherwise. */
    quint32 bundleVersion{ 0 };                /**< The bundle's version, for the version rule; 0 for anything that is not a bundle. */
    bool bundled{ false };                     /**< A bundle from the app's own resources (scanBundledFolder()). */
    std::unique_ptr<QPluginLoader> loader;     /**< Null for a static plugin. */
    std::unique_ptr<QTranslator> translator;   /**< Null when the plugin has no translation for the language, or its caller installed it (setTranslationsByCaller()). */
    QString translationsFolder;                /**< Where its translation is looked for; empty for an external plugin or a bundle. */
  };

  /** @brief The plugin subfolders of root_folder: scanFolder()'s body, and scanBundledFolder()'s with bundled true. */
  int scanRoot( const QString& root_folder, const QString& library_root_folder, bool bundled );
  /** @brief scanFolder() of the data folder's plugins, each loaded only when it is this user's alone (m_onlyOursRoot). */
  int scanDataFolder( const QString& data_plugins_folder );

  /** @brief One plugin subfolder, its library in library_folder_path (the same folder outside a macOS bundle); true when a plugin was registered from it. bundled: the folder is the application's own resources, a bundle or nothing. */
  bool loadFolder( const QString& folder_path, const QString& library_folder_path, bool bundled = false );

  /** @brief The mini-app form of a manifest (its policy checks done): the signature, the manifest read, the version rule, a MiniAppPlugin registered, or refused with a notice. */
  bool loadBundle( const PluginManifestFile& header, const QString& folder_path, bool bundled );

#if defined( BEEBEEP_USE_MINI_APPS )
  /**
   * @brief What manifest says of the bundle in folder_path for a person, in the loader's language, with its icon's PNG once checked.
   *
   * **The icon is read only once its hash matches**: at most MiniAppManifest::c_iconMaxBytes are read, their SHA-256 compared with the
   * signed manifest's before anything else looks at them, then the PNG header (MiniAppManifest::c_iconSide square) -- never decoded
   * here (the interface does, MiniAppIcon). Anything wrong is no icon (the category's), a warning line and no notice: the game still plays.
   */
  [[nodiscard]] MiniAppInfo bundleInfo( const MiniAppManifest& manifest, const QString& folder_path ) const;

  /** @brief loadBundle()'s newer copy of a loaded bundle (manifest checked, signature included; is_signed: under the key, or inside the app): the loaded MiniAppPlugin becomes it in place, its sessions untouched. */
  bool replaceBundle( const MiniAppManifest& manifest, const QString& folder_path, quint32 older_version, bool is_signed );
#endif

  /** @brief The external form of a manifest (its policy checks done): an ExternalPlugin registered, or refused with a notice. */
  bool loadExternal( const PluginManifestFile& manifest, const QString& folder_path );

  /**
   * @brief A library's checks before its instance: there, signed (unless the policy allows unsigned), a Qt plugin of BeeBEEP's IID whose embedded manifest matches manifest.
   * @param refusal When not null, filled with why on a refusal.
   * @return The library's loader, not yet instantiated; null on a refusal.
   */
  [[nodiscard]] std::unique_ptr<QPluginLoader> checkedLibrary( const PluginManifestFile& manifest, const QString& library_path, const QString& signature_path,
                                                               PluginLoadNotice* refusal ) const;

  /**
   * @brief The library's bytes, read once, when signature_path (`<library>.sig`, beside the manifest) holds a valid signature of exactly them under m_signingPublicKey; empty otherwise.
   *
   * **The bytes verified are the bytes loaded**: the caller writes them to
   * privateLibraryCopy() and loads that, never the file again -- a process
   * able to write the plugin folder could swap it between a check by path
   * and the load.
   */
  [[nodiscard]] QByteArray signedLibraryBytes( const QString& library_path, const QString& signature_path ) const;

  /**
   * @brief bytes written as a library of file_name into a folder only this user can read, one per plugin id and content; the path, or empty when it cannot be written. A copy of the same bytes is reused, never rewritten.
   *
   * The folder (a PluginCopyFolder, owner-only) lives as long as this loader:
   * a loaded library is never deleted under the process.
   */
  [[nodiscard]] QString privateLibraryCopy( const QString& plugin_id, const QString& file_name, const QByteArray& bytes ) const;

  /** @brief True when library_path lies in one of the application's own plugin folders (noteApplicationFolders()): one only an administrator writes. */
  [[nodiscard]] bool isInApplicationFolder( const QString& library_path ) const;

  /** @brief Remembers the application's plugin folders, as scanPluginFolders() and translationSources() are given them: where a library loads in place. */
  void noteApplicationFolders( const QString& application_plugins_folder, const QString& application_libraries_folder ) const;

  /** @brief True when signature_path holds a valid signature of signed_bytes (a bundle's manifest, already read) under m_signingPublicKey. */
  [[nodiscard]] bool isSignatureOf( const QByteArray& signed_bytes, const QString& signature_path ) const;

  /** @brief The plugin's translation for m_language from translations_folder, installed on the application by the loader itself; null when there is none, when the caller installs them, or off the application's thread. */
  [[nodiscard]] std::unique_ptr<QTranslator> ownTranslation( const QString& plugin_id, const QString& translations_folder ) const;

  /** @brief The source of plugin_id's translation in folder, with the key its `.qm` must be signed with: the library's rule (signed unless AllowUnsigned, always for a reserved id), none for a static plugin's resources. */
  [[nodiscard]] PluginTranslationSource translationSourceFor( const QString& plugin_id, const QString& folder ) const;

  /**
   * @brief The last steps every form shares: the instance's manifest() against the expected one, registration with the host, bookkeeping.
   * @return True when registered; the caller unloads on false.
   */
  bool adopt( PluginInterface* plugin, const PluginManifestFile& expected, const QString& path, const QString& translations_folder,
              std::unique_ptr<QPluginLoader> loader, std::unique_ptr<QTranslator> translator );

  /** @brief Records a refusal the user should know about: logged, kept, given to the host. */
  void notice( PluginLoadNotice::Reason reason, const QString& path, const TranslatableText& text );

  /** @brief True when an already loaded plugin has plugin_id. */
  [[nodiscard]] bool isLoaded( const QString& plugin_id ) const;

  /** @brief A second copy of an already loaded plugin_id, from skipped_origin (a folder, or ":static"): warned about with both origins, and listed as skipped. */
  void skipShadowed( const QString& plugin_id, const QString& skipped_origin );

  /** A bundle the version rule skipped for a copy of the same id: registered again when that copy is uninstalled (unloadBundle()). */
  struct ShadowedBundle
  {
    QString folder;
    bool bundled{ false };
  };

  PluginHost& m_host;
  QHash<QString, QList<ShadowedBundle>> m_shadowedBundles; /**< By id; bounded by the plugin folders' contents. */
  PluginPolicy m_policy;
  QString m_onlyOursRoot; /**< While scanDataFolder() runs: the data folder every plugin folder must be this user's alone under. */
  QByteArray m_signingPublicKey;
  QString m_language;
  bool m_translationsByCaller{ false };
  PluginBridgeServer* mp_bridgeServer{ nullptr };
  MiniAppServer* mp_miniAppServer{ nullptr };
  ExternalAppLauncherInterface* mp_launcher{ nullptr };
  /** Where the verified copies of signed libraries are loaded from (privateLibraryCopy()); made on the first one. Declared before m_loaded: removed after every library is gone. */
  mutable std::unique_ptr<PluginCopyFolder> mp_privateLibraryFolder;
  /** The application's plugin folders, cleaned and absolute (noteApplicationFolders()); a library there loads in place. Two at most. */
  mutable QStringList m_applicationFolders;
  std::vector<LoadedPlugin> m_loaded;         /**< Bounded by the plugin folders' contents; a vector since the record holds unique_ptrs (QList wants copies). */
};

inline const PluginPolicy& PluginLoader::policy() const noexcept { return m_policy; }

#endif // MM_PLUGINLOADER_H
