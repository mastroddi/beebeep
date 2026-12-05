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


#include "PluginLoader.h"
#include "PluginCopyFolder.h"
#include "Ed25519Utils.h"
#include "Log.h"
#include "LogText.h"
#include "PrivateFolder.h"
#include "PluginHost.h"
#include "PluginId.h"
#include "PluginInterface.h"
#include "PluginSigningKey.h"
#include "PluginTranslator.h"
#include "PngImage.h"

#if defined( BEEBEEP_USE_MINI_APPS )
#include "MiniAppManifest.h"
#include "MiniAppPlugin.h"
#endif

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QLocale>
#include <QPluginLoader>
#include <QSet>
#include <QSize>
#include <QStaticPlugin>
#include <QThread>
#include <QTranslator>

#include <algorithm>

namespace
{
constexpr auto c_signatureSuffix = ".sig";
constexpr auto c_staticPath = ":static";
constexpr auto c_staticTranslationsRoot = ":/plugins/";
constexpr auto c_iidKey = "IID";
constexpr auto c_metaDataKey = "MetaData";

/**
 * @brief The `<name>_<language>.qm` in folder that QTranslator's QLocale overload would pick for language: each of the locale's UI languages, then each shorter form of it (`pt_BR`, `pt`); empty when none exists.
 */
QString translationFilePath( const QString& language, const QString& name, const QString& folder )
{
  const QDir dir( folder );
  for( QString candidate : QLocale( language ).uiLanguages( QLocale::TagSeparator::Underscore ) )
  {
    for( const QString& spelling : { candidate, candidate.toLower() } )
    {
      QString tag = spelling;
      while( !tag.isEmpty() )
      {
        const QString path = dir.filePath( name + QLatin1Char( '_' ) + tag + QStringLiteral( ".qm" ) );
        if( QFileInfo( path ).isFile() )
          return path;
        const qsizetype cut = tag.lastIndexOf( QLatin1Char( '_' ) );
        tag = cut > 0 ? tag.left( cut ) : QString();
      }
    }
  }
  return QString();
}

/** @brief The subfolders of root that may hold a plugin, by name: never one whose name has a leading dot (see scanRoot()). */
QStringList pluginSubfolders( const QDir& root )
{
  // Hidden ones listed too, so that the one rule below decides on every platform: a leading dot hides a folder on Linux and macOS,
  // and nothing on Windows.
  QStringList subfolders = root.entryList( QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::Readable, QDir::Name );
  subfolders.removeIf( []( const QString& subfolder ) { return subfolder.startsWith( QLatin1Char( '.' ) ); } );
  return subfolders;
}
}

PluginLoader::PluginLoader( PluginHost& host, QObject* parent )
  : QObject( parent )
  , m_host( host )
  , m_signingPublicKey( reinterpret_cast<const char*>( c_pluginSigningPublicKey ), static_cast<qsizetype>( sizeof( c_pluginSigningPublicKey ) ) )
{
  setObjectName( QStringLiteral( "PluginLoader" ) );
}

PluginLoader::~PluginLoader()
{
  unloadAll();
}

void PluginLoader::setPolicy( const PluginPolicy& policy )
{
  m_policy = policy;
}

void PluginLoader::setSigningPublicKey( const QByteArray& public_key )
{
  m_signingPublicKey = public_key;
}

void PluginLoader::setBridge( PluginBridgeServer* server, ExternalAppLauncherInterface* launcher )
{
  mp_bridgeServer = server;
  mp_launcher = launcher;
}

void PluginLoader::setMiniAppServer( MiniAppServer* server )
{
  mp_miniAppServer = server;
}

void PluginLoader::setLanguage( const QString& language )
{
  m_language = language;
}

void PluginLoader::setTranslationsByCaller( bool by_caller )
{
  m_translationsByCaller = by_caller;
}

int PluginLoader::scanFolder( const QString& root_folder, const QString& library_root_folder )
{
  return scanRoot( root_folder, library_root_folder, false );
}

int PluginLoader::scanBundledFolder( const QString& root_folder )
{
  return scanRoot( root_folder, QString(), true );
}

int PluginLoader::scanRoot( const QString& root_folder, const QString& library_root_folder, bool bundled )
{
  if( !m_policy.enabled )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "plugins are disabled by policy -- not scanning" << LogText::ownPath( root_folder );
    return 0;
  }
  const QDir root( root_folder );
  if( !root.exists() )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "no plugin folder at" << LogText::ownPath( root_folder );
    return 0;
  }

  int registered = 0;
  // **Never a plugin**: a name with a leading dot is a folder of BeeBEEP's own work (the installer's `.installing-*` and
  // `.replaced-*`, a crash's leftover holding a whole signed bundle) or a tool's -- loaded, it would be a copy of a game from a
  // folder nobody knows, possibly winning by its version over the real one. pluginSubfolders() leaves them out.
  const QStringList subfolders = pluginSubfolders( root );
  const QDir library_root( library_root_folder.isEmpty() ? root_folder : library_root_folder );
  for( const QString& subfolder : subfolders )
  {
    if( loadFolder( root.filePath( subfolder ), library_root.filePath( subfolder ), bundled ) )
      ++registered;
  }
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "scanned" << LogText::ownPath( root_folder ) << "--" << registered << "plugin(s) registered from" << subfolders.size() << "folder(s)";
  return registered;
}

int PluginLoader::scanPluginFolders( const QString& application_plugins_folder, const QString& data_plugins_folder,
                                     const QString& application_libraries_folder, const QString& bundled_folder )
{
  if( m_policy.dataFolderFirst )
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "the data folder's plugins first (beebeep.rc [Plugins] DataFolderFirst)";
  noteApplicationFolders( application_plugins_folder, application_libraries_folder );
  // One statement each: the order is the rule (operands of + are unsequenced).
  int registered = 0;
  if( m_policy.dataFolderFirst )
  {
    registered += scanDataFolder( data_plugins_folder );
    registered += scanFolder( application_plugins_folder, application_libraries_folder );
    if( !bundled_folder.isEmpty() )
      registered += scanBundledFolder( bundled_folder );
  }
  else
  {
    registered += scanFolder( application_plugins_folder, application_libraries_folder );
    if( !bundled_folder.isEmpty() )
      registered += scanBundledFolder( bundled_folder );
    registered += scanDataFolder( data_plugins_folder );
  }
  return registered;
}

int PluginLoader::scanDataFolder( const QString& data_plugins_folder )
{
  // **Deliberately the data folder's alone**: anything running as anyone could have written there if a folder on the
  // way were open to them, and a plugin runs inside BeeBEEP. The folder beside the executable is the installation's.
  m_onlyOursRoot = QFileInfo( data_plugins_folder ).absolutePath();
  const int registered = scanFolder( data_plugins_folder );
  m_onlyOursRoot.clear();
  return registered;
}

bool PluginLoader::loadFolder( const QString& folder_path, const QString& library_folder_path, bool bundled )
{
  const QDir folder( folder_path );
  const QString manifest_path = folder.filePath( PluginManifestFile::c_fileName );
  if( !QFileInfo::exists( manifest_path ) )
    return false; // not a plugin folder (Qt's own plugins/ beside the executable has these): silence
  if( !m_onlyOursRoot.isEmpty() && !PrivateFolder::isTreeOnlyOurs( folder_path, m_onlyOursRoot ) )
  {
    notice( PluginLoadNotice::Reason::NotOurs, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin in %1 was not loaded: it, or a folder above it, can be changed by another account of this computer." ), { folder_path } ) );
    return false;
  }

  QString error;
  const PluginManifestFile manifest = PluginManifestFile::read( manifest_path, &error );
  if( !manifest.isValid() )
  {
    notice( PluginLoadNotice::Reason::ManifestUnreadable, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin in %1 was not loaded: its manifest cannot be read (%2)." ), { folder_path, error } ) );
    return false;
  }
  // A later command set's category may be one this build cannot tell the
  // policy of: what it needs is a newer BeeBEEP, whatever the policy.
  if( manifest.isCategoryUnknown() )
  {
    notice( PluginLoadNotice::Reason::SdkTooNew, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 needs a newer BeeBEEP: update BeeBEEP to use it." ), { manifest.name() } ) );
    return false;
  }
  if( !m_policy.allows( manifest.category() ) )
  {
    // Never opened, never mentioned: the office rule.
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "plugin" << manifest.id() << "in" << LogText::ownPath( folder_path ) << "is of a disabled category -- not opened";
    return false;
  }
  if( manifest.isBundle() )
    return loadBundle( manifest, folder_path, bundled ); // its own duplicate rule: the highest version wins
  if( bundled )
    return false; // the application's resources hold bundles only: a library cannot be opened from a resource
  if( isLoaded( manifest.id() ) )
  {
    skipShadowed( manifest.id(), folder.absolutePath() );
    return false;
  }
  if( manifest.isExternal() )
    return loadExternal( manifest, folder_path );

  const QString library_path = QDir( library_folder_path ).filePath( manifest.library() );
  PluginLoadNotice refusal;
  std::unique_ptr<QPluginLoader> loader = checkedLibrary( manifest, library_path, folder.filePath( manifest.library() + QLatin1String( c_signatureSuffix ) ), &refusal );
  if( !loader )
  {
    notice( refusal.reason, refusal.path, refusal.text );
    return false;
  }

  // Before the instance: manifest() may name its modes through tr().
  std::unique_ptr<QTranslator> translator = ownTranslation( manifest.id(), folder_path );
  QObject* root = loader->instance();
  PluginInterface* plugin = root != nullptr ? qobject_cast<PluginInterface*>( root ) : nullptr;
  if( plugin == nullptr )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::NotAPlugin, library_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: %2" ), { manifest.id(), loader->errorString() } ) );
    if( translator )
      QCoreApplication::removeTranslator( translator.get() );
    loader->unload();
    return false;
  }
  return adopt( plugin, manifest, library_path, folder_path, std::move( loader ), std::move( translator ) );
}

bool PluginLoader::loadExternal( const PluginManifestFile& manifest, const QString& folder_path )
{
  if( !m_policy.allowExternal )
  {
    // Off unless the administrator switched them on: silent like a disabled category (no news to the user), yet visible to a console check.
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "external plugin" << manifest.id() << "in" << LogText::ownPath( folder_path ) << "skipped -- external plugins are off (beebeep.rc [Plugins] AllowExternal)";
    m_host.addSkippedPlugin( PluginLoadNotice{ folder_path, PluginLoadNotice::Reason::ExternalDisabled, TranslatableText::plain( QStringLiteral( "skipped: external plugins are off -- beebeep.rc [Plugins] AllowExternal=true turns them on" ) ) } );
    return false;
  }
  if( mp_bridgeServer == nullptr || mp_launcher == nullptr )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "external plugin" << manifest.id() << "in" << LogText::ownPath( folder_path ) << "skipped -- no plugin bridge in this process";
    return false;
  }
  // **Deliberately unsigned**: nothing of it runs inside BeeBEEP's
  // process, and what it launches runs with the user's own rights, as the
  // user could launch it; Enabled, DisabledCategories and AllowExternal
  // are the switches. So BeeBEEP's own prefix, which asks for BeeBEEP's
  // signature, is never an external app's.
  if( PluginId::isReserved( manifest.id() ) )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    //: 'BeeBEEP's own' means BeeBEEP's own plugins.
    notice( PluginLoadNotice::Reason::ReservedId, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: its id is reserved for BeeBEEP's own, which is never an external app." ), { manifest.id() } ) );
    return false;
  }
  auto external = std::make_unique<ExternalPlugin>( manifest, folder_path, *mp_bridgeServer, *mp_launcher );
  if( !m_host.registerPlugin( external.get() ) )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::Refused, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: BeeBEEP refused to register it." ), { manifest.id() } ) );
    return false;
  }
  LoadedPlugin loaded;
  loaded.id = manifest.id();
  loaded.path = folder_path;
  loaded.plugin = external.get();
  loaded.external = std::move( external );
  m_loaded.push_back( std::move( loaded ) );
  m_host.setPluginOrigin( manifest.id(), QDir( folder_path ).absolutePath() );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "registered external plugin" << manifest.id() << "version" << manifest.version() << "from" << LogText::ownPath( folder_path );
  return true;
}

bool PluginLoader::loadBundle( const PluginManifestFile& header, const QString& folder_path, bool bundled )
{
#if defined( BEEBEEP_USE_MINI_APPS )
  if( mp_bridgeServer == nullptr || mp_miniAppServer == nullptr )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "bundle" << header.id() << "in" << LogText::ownPath( folder_path ) << "skipped -- no mini-app server in this process";
    return false;
  }
  const QDir folder( folder_path );
  QFile manifest_file( folder.filePath( PluginManifestFile::c_fileName ) );
  if( !manifest_file.open( QIODevice::ReadOnly ) )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::ManifestUnreadable, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 was not loaded: its manifest cannot be read." ), { header.id() } ) );
    return false;
  }
  // **One read**: the bytes whose signature is checked are the bytes the manifest is parsed from, so the file list that is trusted is the one that was signed.
  const QByteArray manifest_bytes = manifest_file.readAll();
  manifest_file.close();
  // AllowUnsigned never covers BeeBEEP's own prefix; the app's resources are trusted as the app is, that prefix included. Checked
  // even where unsigned is allowed: the info card says whether it is signed.
  const bool is_signed = bundled || isSignatureOf( manifest_bytes, folder.filePath( PluginManifestFile::c_fileName + QLatin1String( c_signatureSuffix ) ) );
  if( !is_signed && ( !m_policy.allowUnsigned || PluginId::isReserved( header.id() ) ) )
  {
    if( m_policy.allowUnsigned )
      //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
      //: 'BeeBEEP's own' means BeeBEEP's own plugins.
      notice( PluginLoadNotice::Reason::ReservedId, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 was not loaded: its id is reserved for BeeBEEP's own, and it is not signed with BeeBEEP's plugin key." ), { header.id() } ) );
    else
      //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
      notice( PluginLoadNotice::Reason::Unsigned, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 was not loaded: it is not signed with BeeBEEP's plugin key." ), { header.id() } ) );
    return false;
  }
  QString error;
  const MiniAppManifest manifest = MiniAppManifest::fromJson( manifest_bytes, &error );
  if( !manifest.isValid() )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::ManifestUnreadable, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 was not loaded: its manifest cannot be read (%2)." ), { header.id(), error } ) );
    return false;
  }
  // A later command set's manifest is read no further than its sdk: no category to compare.
  if( manifest.id() != header.id() || manifest.version() != header.version() || ( manifest.isSdkSupported() && manifest.category() != header.category() ) )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::ManifestMismatch, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 was not loaded: its manifest changed while it was being read." ), { header.id() } ) );
    return false;
  }
  if( !manifest.isSdkSupported() )
  {
    notice( PluginLoadNotice::Reason::SdkTooNew, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 needs a newer BeeBEEP: update BeeBEEP to use it." ), { manifest.nameFor( m_language ) } ) );
    return false;
  }

  // The version rule: among the copies that pass the checks the highest version wins, the one loaded first on a tie.
  const QString origin = folder.absolutePath();
  if( isLoaded( manifest.id() ) )
  {
    quint32 loaded_version = 0;
    for( const LoadedPlugin& loaded : m_loaded )
    {
      if( loaded.id == manifest.id() )
        loaded_version = loaded.bundleVersion;
    }
    if( loaded_version == 0 || manifest.version() <= loaded_version )
    {
      skipShadowed( manifest.id(), origin );
      if( loaded_version != 0 )
        m_shadowedBundles[ manifest.id() ].append( ShadowedBundle{ folder_path, bundled } );
      return false;
    }
    // The copy about to be replaced in place comes back if this one is uninstalled.
    for( const LoadedPlugin& loaded : m_loaded )
    {
      if( loaded.id == manifest.id() && loaded.bundle )
        m_shadowedBundles[ manifest.id() ].append( ShadowedBundle{ loaded.path, loaded.bundled } );
    }
    if( !replaceBundle( manifest, folder_path, loaded_version, is_signed ) )
      return false;
    for( LoadedPlugin& loaded : m_loaded )
    {
      if( loaded.id == manifest.id() )
        loaded.bundled = bundled;
    }
    return true;
  }

  auto plugin = std::make_unique<MiniAppPlugin>( manifest.toPluginManifest( m_language ), bundleInfo( manifest, folder_path ), folder_path, manifest.entry(), manifest.files(), *mp_bridgeServer, *mp_miniAppServer );
  if( !m_host.registerPlugin( plugin.get() ) )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::Refused, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 was not loaded: BeeBEEP refused to register it." ), { manifest.id() } ) );
    return false;
  }
  LoadedPlugin loaded;
  loaded.id = manifest.id();
  loaded.path = folder_path;
  loaded.plugin = plugin.get();
  loaded.bundle = std::move( plugin );
  loaded.bundleVersion = manifest.version();
  loaded.bundled = bundled;
  m_loaded.push_back( std::move( loaded ) );
  m_host.setPluginOrigin( manifest.id(), origin );
  m_host.setPluginSigned( manifest.id(), is_signed );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "registered bundle" << manifest.id() << "version" << manifest.version() << "from" << LogText::ownPath( folder_path );
  return true;
#else
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "bundle" << header.id() << "in" << LogText::ownPath( folder_path ) << "skipped -- this build has no mini-app runtime";
  return false;
#endif
}

#if defined( BEEBEEP_USE_MINI_APPS )
MiniAppInfo PluginLoader::bundleInfo( const MiniAppManifest& manifest, const QString& folder_path ) const
{
  MiniAppInfo info = manifest.info( m_language );
  if( manifest.iconPath().isEmpty() )
    return info;
  const QString icon_path = QDir( folder_path ).filePath( manifest.iconPath() );
  const auto without_icon = [ this, &manifest, &icon_path, &info ]( const char* why ) -> MiniAppInfo
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "bundle" << manifest.id() << "icon" << LogText::ownPath( icon_path ) << why << "-- its category's icon instead";
    return info;
  };
  QFile icon( icon_path );
  if( !icon.open( QIODevice::ReadOnly ) )
    return without_icon( "cannot be read" );
  const QByteArray png = icon.read( MiniAppManifest::c_iconMaxBytes + 1 );
  if( png.size() > MiniAppManifest::c_iconMaxBytes )
    return without_icon( "is over the icon's bytes" );
  // The hash first: nothing looks at bytes the signed manifest does not name.
  if( QCryptographicHash::hash( png, QCryptographicHash::Sha256 ) != manifest.files().value( manifest.iconPath() ) )
    return without_icon( "is not the file whose SHA-256 the manifest lists" );
  if( PngImage::dimensions( png ) != QSize( MiniAppManifest::c_iconSide, MiniAppManifest::c_iconSide ) )
    return without_icon( "is not a PNG of 256 x 256" );
  info.iconPng = png;
  return info;
}

bool PluginLoader::replaceBundle( const MiniAppManifest& manifest, const QString& folder_path, quint32 older_version, bool is_signed )
{
  const QString origin = QDir( folder_path ).absolutePath();
  const PluginManifest next = manifest.toPluginManifest( m_language );
  if( !m_host.isRegistrable( next ) )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::Refused, folder_path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The Mini App %1 was not loaded: BeeBEEP refused to register it." ), { manifest.id() } ) );
    return false;
  }
  for( LoadedPlugin& loaded : m_loaded )
  {
    if( loaded.id != manifest.id() || !loaded.bundle )
      continue;
    // **In place, never unregistered**: unregistering ends every session of the plugin for every participant -- the chess game of
    // three weeks, the friend's table now -- while a session holds the files it opened with in memory and the next one opens the new.
    if( !static_cast<MiniAppPlugin*>( loaded.bundle.get() )->replaceBundle( next, bundleInfo( manifest, folder_path ), folder_path, manifest.entry(), manifest.files() ) )
      return false;
    const QString older_origin = m_host.pluginOrigin( manifest.id() );
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "bundle" << manifest.id() << "version" << manifest.version() << "in" << origin
                           << "replaces version" << older_version << "from" << older_origin << "in place";
    loaded.path = folder_path;
    loaded.bundleVersion = manifest.version();
    m_host.setPluginOrigin( manifest.id(), origin );
    m_host.setPluginSigned( manifest.id(), is_signed );
    m_host.addSkippedPlugin( PluginLoadNotice{ older_origin, PluginLoadNotice::Reason::Shadowed,
                                               TranslatableText::plain( QStringLiteral( "skipped: %1 version %2 is older than version %3 from %4" ).arg( manifest.id() ).arg( older_version ).arg( manifest.version() ).arg( origin ) ) } );
    m_host.pluginChanged( manifest.id() );
    return true;
  }
  return false;
}
#endif

int PluginLoader::loadStaticPlugins()
{
  if( !m_policy.enabled )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "plugins are disabled by policy -- the static ones stay unregistered";
    return 0;
  }

  int registered = 0;
  const QList<QStaticPlugin> static_plugins = QPluginLoader::staticPlugins();
  for( const QStaticPlugin& static_plugin : static_plugins )
  {
    const QJsonObject meta_data = static_plugin.metaData();
    if( meta_data.value( QLatin1String( c_iidKey ) ).toString() != QLatin1String( BEEBEEP_PLUGIN_IID ) )
      continue; // Qt's own static plugins (image formats, platforms) live here too
    QString error;
    const PluginManifestFile manifest = PluginManifestFile::fromJsonObject( meta_data.value( QLatin1String( c_metaDataKey ) ).toObject(), &error );
    if( !manifest.isValid() )
    {
      notice( PluginLoadNotice::Reason::ManifestUnreadable, QLatin1String( c_staticPath ), TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "A built-in plugin was not loaded: its manifest cannot be read (%1)." ), { error } ) );
      continue;
    }
    if( !m_policy.allows( manifest.category() ) )
    {
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "built-in plugin" << manifest.id() << "is of a disabled category -- not registered";
      continue;
    }
    if( isLoaded( manifest.id() ) )
    {
      skipShadowed( manifest.id(), QLatin1String( c_staticPath ) );
      continue;
    }
    const QString translations_folder = QLatin1String( c_staticTranslationsRoot ) + PluginId::lastComponent( manifest.id() );
    std::unique_ptr<QTranslator> translator = ownTranslation( manifest.id(), translations_folder );
    QObject* root = static_plugin.instance();
    PluginInterface* plugin = root != nullptr ? qobject_cast<PluginInterface*>( root ) : nullptr;
    if( plugin == nullptr )
    {
      notice( PluginLoadNotice::Reason::NotAPlugin, QLatin1String( c_staticPath ), TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The built-in plugin %1 was not loaded: it is not a BeeBEEP plugin." ), { manifest.id() } ) );
      if( translator )
        QCoreApplication::removeTranslator( translator.get() );
      continue;
    }
    if( adopt( plugin, manifest, QLatin1String( c_staticPath ), translations_folder, nullptr, std::move( translator ) ) )
      ++registered;
  }
  return registered;
}

int PluginLoader::loadAll( const QString& application_plugins_folder, const QString& data_plugins_folder,
                           const QString& application_libraries_folder, const QString& bundled_folder )
{
  // One statement each: the order is the rule (operands of + are unsequenced).
  int registered = loadStaticPlugins();
  registered += scanPluginFolders( application_plugins_folder, data_plugins_folder, application_libraries_folder, bundled_folder );
  return registered;
}

bool PluginLoader::adopt( PluginInterface* plugin, const PluginManifestFile& expected, const QString& path, const QString& translations_folder,
                          std::unique_ptr<QPluginLoader> loader, std::unique_ptr<QTranslator> translator )
{
  const auto give_up = [ & ]()
  {
    if( translator )
      QCoreApplication::removeTranslator( translator.get() );
    if( loader )
      loader->unload();
  };

  if( !expected.matches( plugin->manifest() ) )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::ManifestMismatch, path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: its manifest does not match what the library declares." ), { expected.id() } ) );
    give_up();
    return false;
  }
  if( !m_host.registerPlugin( plugin ) )
  {
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    notice( PluginLoadNotice::Reason::Refused, path, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: BeeBEEP refused to register it." ), { expected.id() } ) );
    give_up();
    return false;
  }

  LoadedPlugin loaded;
  loaded.id = expected.id();
  loaded.path = path;
  loaded.plugin = plugin;
  loaded.loader = std::move( loader );
  loaded.translator = std::move( translator );
  loaded.translationsFolder = translations_folder;
  m_loaded.push_back( std::move( loaded ) );
  m_host.setPluginOrigin( expected.id(), path == QLatin1String( c_staticPath ) ? path : QFileInfo( path ).absolutePath() );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "loaded plugin" << expected.id() << "version" << expected.version() << "from" << LogText::ownPath( path );
  return true;
}

bool PluginLoader::unloadBundle( const QString& plugin_id )
{
  const auto it = std::find_if( m_loaded.begin(), m_loaded.end(), [ &plugin_id ]( const LoadedPlugin& loaded ) { return loaded.id == plugin_id && loaded.bundle; } );
  if( it == m_loaded.end() )
    return false;
  // The host first: it ends what still runs while the plugin object exists.
  m_host.unregisterPlugin( plugin_id );
  const QString removed = it->path;
  m_loaded.erase( it );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "unloaded bundle" << plugin_id << "from" << removed;
  const QList<ShadowedBundle> shadowed = m_shadowedBundles.take( plugin_id );
  for( const ShadowedBundle& copy : shadowed )
  {
    if( QDir::cleanPath( copy.folder ) != QDir::cleanPath( removed ) && QFileInfo::exists( copy.folder ) && m_policy.enabled )
      loadFolder( copy.folder, copy.folder, copy.bundled ); // the version rule again: the highest of them wins
  }
  return true;
}

void PluginLoader::unloadAll()
{
  // Reverse order, the host first: it deletes the plugin's sessions while their code is still mapped.
  while( !m_loaded.empty() )
  {
    LoadedPlugin loaded = std::move( m_loaded.back() );
    m_loaded.pop_back();
    m_host.unregisterPlugin( loaded.id );
    if( loaded.translator )
      QCoreApplication::removeTranslator( loaded.translator.get() );
    if( loaded.loader )
      loaded.loader->unload();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "unloaded plugin" << loaded.id;
  }
}

QString PluginLoader::loadedLibraryPath( const QString& plugin_id ) const
{
  for( const LoadedPlugin& loaded : m_loaded )
  {
    if( loaded.id == plugin_id )
      return loaded.loader ? loaded.loader->fileName() : QString();
  }
  return QString();
}

QStringList PluginLoader::loadedPluginIds() const
{
  QStringList ids;
  for( const LoadedPlugin& loaded : m_loaded )
    ids.append( loaded.id );
  return ids;
}

QByteArray PluginLoader::signedLibraryBytes( const QString& library_path, const QString& signature_path ) const
{
  QFile library( library_path );
  if( !library.open( QIODevice::ReadOnly ) )
    return QByteArray();
  const QByteArray bytes = library.readAll();
  return !bytes.isEmpty() && isSignatureOf( bytes, signature_path ) ? bytes : QByteArray();
}

bool PluginLoader::isInApplicationFolder( const QString& library_path ) const
{
#if defined( Q_OS_WIN )
  constexpr Qt::CaseSensitivity case_sensitivity = Qt::CaseInsensitive;
#else
  constexpr Qt::CaseSensitivity case_sensitivity = Qt::CaseSensitive;
#endif
  const QString path = QDir::cleanPath( QFileInfo( library_path ).absoluteFilePath() );
  for( const QString& folder : std::as_const( m_applicationFolders ) )
  {
    if( path.startsWith( folder.endsWith( QLatin1Char( '/' ) ) ? folder : folder + QLatin1Char( '/' ), case_sensitivity ) )
      return true;
  }
  return false;
}

void PluginLoader::noteApplicationFolders( const QString& application_plugins_folder, const QString& application_libraries_folder ) const
{
  m_applicationFolders.clear();
  for( const QString& folder : { application_plugins_folder, application_libraries_folder } )
  {
    if( !folder.isEmpty() )
      m_applicationFolders.append( QDir::cleanPath( QFileInfo( folder ).absoluteFilePath() ) );
  }
}

QString PluginLoader::privateLibraryCopy( const QString& plugin_id, const QString& file_name, const QByteArray& bytes ) const
{
  if( !mp_privateLibraryFolder )
  {
    mp_privateLibraryFolder = std::make_unique<PluginCopyFolder>( QDir::tempPath() );
    if( mp_privateLibraryFolder->path().isEmpty() )
    {
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot make a private folder for verified plugin libraries";
      mp_privateLibraryFolder.reset();
      return QString();
    }
  }
  // One subfolder per id and content: two plugins may name their libraries
  // alike, and **a copy is never rewritten** -- a library loaded from it may
  // still be mapped, and truncating a mapped file crashes the process. The
  // same bytes again reuse the copy this loader wrote.
  const QDir folder( mp_privateLibraryFolder->path() );
  QCryptographicHash subfolder_hash( QCryptographicHash::Sha256 );
  subfolder_hash.addData( plugin_id.toUtf8() );
  subfolder_hash.addData( QByteArrayView( "\0", 1 ) );
  subfolder_hash.addData( bytes );
  const QString subfolder = QString::fromLatin1( subfolder_hash.result().toHex().left( 32 ) );
  if( !folder.mkpath( subfolder ) )
    return QString();
  const QString copy_path = QDir( folder.filePath( subfolder ) ).filePath( file_name );
  if( QFileInfo::exists( copy_path ) )
    return copy_path;
  QFile copy( copy_path );
  if( !copy.open( QIODevice::WriteOnly | QIODevice::Truncate ) || copy.write( bytes ) != bytes.size() || !copy.flush() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot write the verified copy of plugin" << plugin_id << "at" << LogText::ownPath( copy_path ) << ":" << copy.errorString();
    return QString();
  }
  copy.close();
  copy.setPermissions( QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner );
  return copy_path;
}

bool PluginLoader::registerBundleFolder( const QString& folder )
{
  return m_policy.enabled && loadFolder( folder, folder, false );
}

bool PluginLoader::isManifestSignatureValid( const QByteArray& manifest_bytes, const QByteArray& signature ) const
{
  return isManifestSignatureValid( m_signingPublicKey, manifest_bytes, signature );
}

bool PluginLoader::isManifestSignatureValid( const QByteArray& public_key, const QByteArray& manifest_bytes, const QByteArray& signature )
{
  return signature.size() == Ed25519Utils::c_signatureSize && Ed25519Utils::verify( public_key, manifest_bytes, signature );
}

quint32 PluginLoader::loadedBundleVersion( const QString& plugin_id ) const
{
  for( const LoadedPlugin& loaded : m_loaded )
  {
    if( loaded.id == plugin_id )
      return loaded.bundleVersion;
  }
  return 0;
}

bool PluginLoader::isSignatureOf( const QByteArray& signed_bytes, const QString& signature_path ) const
{
  QFile signature_file( signature_path );
  if( !signature_file.open( QIODevice::ReadOnly ) )
    return false;
  const QByteArray signature = signature_file.readAll();
  if( signature.size() != Ed25519Utils::c_signatureSize )
    return false;
  return Ed25519Utils::verify( m_signingPublicKey, signed_bytes, signature );
}

std::unique_ptr<QPluginLoader> PluginLoader::checkedLibrary( const PluginManifestFile& manifest, const QString& library_path, const QString& signature_path,
                                                            PluginLoadNotice* refusal ) const
{
  const auto refuse = [ refusal, &library_path ]( PluginLoadNotice::Reason reason, const TranslatableText& text ) -> std::unique_ptr<QPluginLoader>
  {
    if( refusal != nullptr )
      *refusal = PluginLoadNotice{ library_path, reason, text };
    return nullptr;
  };

  if( !QFileInfo::exists( library_path ) )
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    return refuse( PluginLoadNotice::Reason::NotAPlugin, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: its library %2 is missing." ), { manifest.id(), manifest.library() } ) );
  // AllowUnsigned never covers BeeBEEP's own prefix.
  QString load_path = library_path;
  if( !m_policy.allowUnsigned || PluginId::isReserved( manifest.id() ) )
  {
    const QByteArray verified_bytes = signedLibraryBytes( library_path, signature_path );
    if( verified_bytes.isEmpty() )
    {
      if( m_policy.allowUnsigned )
        //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
        //: 'BeeBEEP's own' means BeeBEEP's own plugins.
        return refuse( PluginLoadNotice::Reason::ReservedId, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: its id is reserved for BeeBEEP's own, and it is not signed with BeeBEEP's plugin key." ), { manifest.id() } ) );
      //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
      return refuse( PluginLoadNotice::Reason::Unsigned, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: it is not signed with BeeBEEP's plugin key." ), { manifest.id() } ) );
    }
    // **Deliberately in place from the application's folders** (Program
    // Files, /usr/lib, the .app bundle): only an administrator writes
    // there, so a swap between the check and the load protects nothing,
    // while a library loaded from a temporary folder risks what cannot be
    // tested everywhere -- dependencies found through $ORIGIN or
    // @loader_path, Windows' DLL search from the DLL's own folder, macOS
    // library validation, a DLL left locked in %TEMP% at exit. Anywhere
    // else (the data folder's plugins/, which the user writes) the very
    // bytes just verified are loaded, from where no other user can change
    // them: the folder's file may be swapped from here on.
    if( !isInApplicationFolder( library_path ) )
      load_path = privateLibraryCopy( manifest.id(), QFileInfo( library_path ).fileName(), verified_bytes );
    if( load_path.isEmpty() )
      //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
      return refuse( PluginLoadNotice::Reason::NotAPlugin, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: %2" ),
                                                                             { manifest.id(), QStringLiteral( "its verified copy could not be written" ) } ) );
  }

  auto loader = std::make_unique<QPluginLoader>( load_path );
  const QJsonObject meta_data = loader->metaData();
  if( meta_data.isEmpty() )
    //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
    return refuse( PluginLoadNotice::Reason::NotAPlugin, TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: %2 is not a Qt plugin." ), { manifest.id(), manifest.library() } ) );
  if( meta_data.value( QLatin1String( c_iidKey ) ).toString() != QLatin1String( BEEBEEP_PLUGIN_IID ) )
    return refuse( PluginLoadNotice::Reason::InterfaceMismatch,
                   //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
                   TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: it was built for another version of the BeeBEEP plugin interface." ), { manifest.id() } ) );
  QString embedded_error;
  const PluginManifestFile embedded = PluginManifestFile::fromJsonObject( meta_data.value( QLatin1String( c_metaDataKey ) ).toObject(), &embedded_error );
  if( !manifest.matches( embedded ) )
    return refuse( PluginLoadNotice::Reason::ManifestMismatch,
                   //: A technical notice for plugin authors: keep words like manifest, id, library and Qt as they are.
                   TranslatableText( "PluginLoader", QT_TRANSLATE_NOOP( "PluginLoader", "The plugin %1 was not loaded: its manifest does not match what the library declares." ), { manifest.id() } ) );
  return loader;
}

QList<PluginTranslationSource> PluginLoader::translationSources( const QString& application_plugins_folder, const QString& data_plugins_folder,
                                                                const QString& application_libraries_folder ) const
{
  QList<PluginTranslationSource> sources;
  if( !m_policy.enabled || m_language.isEmpty() )
    return sources;
  noteApplicationFolders( application_plugins_folder, application_libraries_folder );

  QSet<QString> listed_ids;
  const auto list = [ this, &sources, &listed_ids ]( const QString& plugin_id, const QString& folder )
  {
    if( listed_ids.contains( plugin_id ) )
      return; // the first copy of an id is the one loadAll() keeps
    listed_ids.insert( plugin_id );
    sources.append( translationSourceFor( plugin_id, folder ) );
  };

  // loadAll()'s order: the static plugins, then the two folders as scanPluginFolders() orders them.
  const QList<QStaticPlugin> static_plugins = QPluginLoader::staticPlugins();
  for( const QStaticPlugin& static_plugin : static_plugins )
  {
    const QJsonObject meta_data = static_plugin.metaData();
    if( meta_data.value( QLatin1String( c_iidKey ) ).toString() != QLatin1String( BEEBEEP_PLUGIN_IID ) )
      continue;
    QString error;
    const PluginManifestFile manifest = PluginManifestFile::fromJsonObject( meta_data.value( QLatin1String( c_metaDataKey ) ).toObject(), &error );
    if( manifest.isValid() && m_policy.allows( manifest.category() ) )
      list( manifest.id(), QLatin1String( c_staticTranslationsRoot ) + PluginId::lastComponent( manifest.id() ) );
  }

  const auto list_root = [ this, &list ]( const QString& root_folder, const QString& library_root_folder )
  {
    if( root_folder.isEmpty() )
      return; // QDir would read it as the current folder
    const QDir root( root_folder );
    const QDir library_root( library_root_folder.isEmpty() ? root_folder : library_root_folder );
    for( const QString& subfolder : pluginSubfolders( root ) )
    {
      const QString folder_path = root.filePath( subfolder ); // scanRoot()'s, so that loadedTranslationSources() names it alike
      const QDir folder( folder_path );
      const QString manifest_path = folder.filePath( PluginManifestFile::c_fileName );
      if( !QFileInfo::exists( manifest_path ) )
        continue;
      QString error;
      const PluginManifestFile manifest = PluginManifestFile::read( manifest_path, &error );
      if( !manifest.isValid() || !m_policy.allows( manifest.category() ) || manifest.isBundle() || manifest.isExternal() )
        continue;
      const QString library_path = QDir( library_root.filePath( subfolder ) ).filePath( manifest.library() );
      if( checkedLibrary( manifest, library_path, folder.filePath( manifest.library() + QLatin1String( c_signatureSuffix ) ), nullptr ) )
        list( manifest.id(), folder_path );
    }
  };
  if( m_policy.dataFolderFirst )
  {
    list_root( data_plugins_folder, QString() );
    list_root( application_plugins_folder, application_libraries_folder );
  }
  else
  {
    list_root( application_plugins_folder, application_libraries_folder );
    list_root( data_plugins_folder, QString() );
  }
  return sources;
}

std::unique_ptr<QTranslator> PluginLoader::installTranslation( const QString& language, const PluginTranslationSource& source )
{
  if( language.isEmpty() )
    return nullptr;
  std::unique_ptr<QTranslator> translator;
  if( source.signingPublicKey.isEmpty() )
  {
    translator = std::make_unique<QTranslator>();
    // The QLocale overload tries the language's names from the most to the least specific, as TranslationLoader does.
    if( !translator->load( QLocale( language ), PluginId::lastComponent( source.pluginId ), QStringLiteral( "_" ), source.folder ) || translator->isEmpty() )
      return nullptr;
  }
  else
  {
    // A signed plugin's: read once, verified, and these bytes loaded -- never the file again.
    const QString qm_path = translationFilePath( language, PluginId::lastComponent( source.pluginId ), source.folder );
    if( qm_path.isEmpty() )
      return nullptr;
    QFile qm_file( qm_path );
    QFile signature_file( qm_path + QLatin1String( c_signatureSuffix ) );
    const QByteArray qm_bytes = qm_file.open( QIODevice::ReadOnly ) ? qm_file.readAll() : QByteArray();
    const QByteArray signature = signature_file.open( QIODevice::ReadOnly ) ? signature_file.readAll() : QByteArray();
    if( qm_bytes.isEmpty() || signature.size() != Ed25519Utils::c_signatureSize || !Ed25519Utils::verify( source.signingPublicKey, qm_bytes, signature ) )
    {
      qCWarning( lcPlugins ) << "PluginLoader: the translation" << LogText::ownPath( qm_path ) << "of plugin" << source.pluginId
                             << "is not signed with BeeBEEP's plugin key -- ignored, the plugin keeps its own words";
      return nullptr;
    }
    auto verified = std::make_unique<PluginTranslator>( qm_bytes );
    if( !verified->loadOwnBytes() || verified->isEmpty() )
      return nullptr;
    translator = std::move( verified );
  }
  if( !QCoreApplication::installTranslator( translator.get() ) )
    return nullptr;
  qCDebug( lcPlugins ) << "PluginLoader: installed the" << language << "translation of plugin" << source.pluginId << "from" << LogText::ownPath( source.folder );
  return translator;
}

std::unique_ptr<QTranslator> PluginLoader::ownTranslation( const QString& plugin_id, const QString& translations_folder ) const
{
  if( m_translationsByCaller || m_language.isEmpty() )
    return nullptr;
  const QCoreApplication* application = QCoreApplication::instance();
  if( application == nullptr || QThread::currentThread() != application->thread() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "plugin" << plugin_id
                           << "keeps its source text: a translation is installed on the application's thread alone, and this loader runs on another";
    return nullptr;
  }
  return installTranslation( m_language, translationSourceFor( plugin_id, translations_folder ) );
}

PluginTranslationSource PluginLoader::translationSourceFor( const QString& plugin_id, const QString& folder ) const
{
  PluginTranslationSource source{ plugin_id, folder, QByteArray() };
  // A static plugin's resources are inside the executable; a library under AllowUnsigned loads unsigned, and so does its .qm.
  const bool library_must_be_signed = !m_policy.allowUnsigned || PluginId::isReserved( plugin_id );
  if( !folder.startsWith( QLatin1Char( ':' ) ) && library_must_be_signed )
    source.signingPublicKey = m_signingPublicKey;
  return source;
}

QList<PluginTranslationSource> PluginLoader::loadedTranslationSources() const
{
  QList<PluginTranslationSource> sources;
  for( const LoadedPlugin& loaded : m_loaded )
  {
    if( !loaded.translationsFolder.isEmpty() )
      sources.append( translationSourceFor( loaded.id, loaded.translationsFolder ) );
  }
  return sources;
}

void PluginLoader::notice( PluginLoadNotice::Reason reason, const QString& path, const TranslatableText& text )
{
  PluginLoadNotice load_notice;
  load_notice.path = path;
  load_notice.reason = reason;
  load_notice.text = text;
  qCWarning( lcPlugins ) << qPrintable( objectName() ) << qPrintable( text.english() );
  m_host.addLoadNotice( load_notice );
}

const QList<PluginLoadNotice>& PluginLoader::notices() const noexcept
{
  return m_host.loadNotices();
}

bool PluginLoader::isLoaded( const QString& plugin_id ) const
{
  for( const LoadedPlugin& loaded : m_loaded )
  {
    if( loaded.id == plugin_id )
      return true;
  }
  return false;
}

void PluginLoader::skipShadowed( const QString& plugin_id, const QString& skipped_origin )
{
  const QString kept_origin = m_host.pluginOrigin( plugin_id );
  qCWarning( lcPlugins ) << qPrintable( objectName() ) << "plugin" << plugin_id << "in" << skipped_origin << "is already loaded from" << kept_origin << "-- skipped";
  m_host.addSkippedPlugin( PluginLoadNotice{ skipped_origin, PluginLoadNotice::Reason::Shadowed, TranslatableText::plain( QStringLiteral( "skipped: %1 is already loaded from %2" ).arg( plugin_id, kept_origin ) ) } );
}
