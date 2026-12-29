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

#include "QmlRemoteRefusingAccessManagerFactory.h"
#include "AttachmentOpener.h"
#include "AppController.h"
#include "ApplicationStateWatcher.h"
#include "AvatarCropper.h"
#include "LegacyImportController.h"
#include "AvatarImagePreparer.h"
#include "BrokenPipeSignal.h"
#include "UserAvatarImageProvider.h"
#include "ChatListModel.h"
#include "ChatMessageListModel.h"
#include "ChatWindowModels.h"
#include "PresetMessageListModel.h"
#include "ClipboardController.h"
#include "CodeViewer.h"
#include "CommandLineOptions.h"
#include "CommitStamp.h"
#include "ConsoleController.h"
#include "CoreBootstrap.h"
#include "CoreClient.h"
#include "CoreServices.h"
#include "CoreThreadWait.h"
#include "FileTransferController.h"
#include "AttachmentImageProvider.h"
#include "AudioDeviceChoice.h"
#include "AudioDeviceController.h"
#include "AttachmentThumbnailCache.h"
#include "ChatArchiveEntryModel.h"
#include "ChatArchiveImageCache.h"
#include "ArchivePictures.h"
#include "ChatArchiveImageProvider.h"
#include "ChatArchiveListModel.h"
#include "FileTransferListModel.h"
#include "ManualConnectController.h"
#include "AddedAddressesController.h"
#include "ConnectionTestController.h"
#include "CirclesController.h"
#include "KeepMessagesController.h"
#include "OfficeController.h"
#include "CrashReportController.h"
#include "SupportController.h"
#include "BackupController.h"
#include "BackupRestoreController.h"
#include "BackupRestoreStarter.h"
#include "ConsoleGuiController.h"
#include "FirstContactController.h"
#include "SearchBannerController.h"
#include "NotificationController.h"
#include "E2EIdentityController.h"
#include "FirstKeyReviewController.h"
#include "NetworkController.h"
#include "AppActions.h"
#include "PluginActionsModel.h"
#include "MiniAppIconProvider.h"
#include "MiniAppScreenshotProvider.h"
#include "MiniAppViewBackend.h"
#include "MiniAppImageController.h"
#include "MiniAppViewController.h"
#include "CatalogueController.h"
#include "CatalogueIconProvider.h"
#include "PluginController.h"
#include "RingController.h"
#include "LiveSessionBar.h"
#include "SmartBackgroundHeartbeat.h"
#include "SmartInFrontJudge.h"
#include "DockReopenWatcher.h"
#include "SmartForegroundService.h"
#include "RingTone.h"
#include "ShortcutSettings.h"
#include "SideBar.h"
#include "TipCatalogue.h"
#include "SmartTopBars.h"
#include "TipController.h"
#include "UserAndGroupListModel.h"
#include "UserCircleSectionModel.h"
#include "UserGroupRowsModel.h"
#include "UserListFilter.h"
#include "UserSelection.h"
#include "UserListSorting.h"
#include "UserListLayout.h"
#include "EmojiController.h"
#include "CjkFallbackFonts.h"
#include "EmojiFont.h"
#include "LanguageListModel.h"
#include "TextMenuPalette.h"
#include "TextRules.h"
#include "ThirdPartyComponents.h"
#include "WindowDrawing.h"
#include "PortableMode.h"
#include "RcFile.h"
#include "RcPolicy.h"
#include "StartAtLogin.h"
#include "StartAtLoginDesktopFile.h"
#if defined( BEEBEEP_LEGACY_VOICE_CONVERSION )
#include "LegacyVoiceConverter.h"
#endif
#if defined( Q_OS_MACOS )
#include "LoginLaunchDetector.h"
#include "StartAtLoginMainApp.h"
#endif
#include "StartAtLoginRunKey.h"
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
#include "NotificationSound.h"
#include "AppBadge.h"
#include "SystemBanner.h"
#include "SystemTrayController.h"
#include "ChatWindows.h"
#include "ChatWindowServices.h"
#include "ChatWindowLayout.h"
#include "ChatWindowsSetting.h"
#include "CloseActionSetting.h"
#include "StartWindowSetting.h"
#include "KeyWindow.h"
#include "TrayHideNotice.h"
#include "DataFolderHeldPrompt.h"
#include "WindowHider.h"
#include "WindowShower.h"
#include "WheelScroller.h"
#endif
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
#include "FreedesktopNotifier.h"
#include "FreedesktopQuietProbe.h"
#include "X11FullScreenProbe.h"
#include "FreedesktopSessionProbe.h"
#include "MutterInputIdleProbe.h"

#include <QDBusConnection>
#endif
#if !defined( Q_OS_WIN ) && !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
#include "UnixStartOutput.h"

#include <unistd.h>
#endif
#if defined( Q_OS_MACOS )
#include "AppleUserNotificationCenter.h"
#include "MacInputIdleProbe.h"
#include "MacUserNotifier.h"
#endif
#if defined( Q_OS_WIN )
#include "ToastActivator.h"
#include "ToastShortcut.h"
#include "WindowsForegroundProbe.h"
#include "WindowsInputIdleProbe.h"
#include "WindowsQuietProbe.h"
#include "WindowsQuietReader.h"
#include "WindowsStartOutput.h"
#include "WindowsToastNotifier.h"
#include "WindowsWindowAlert.h"
#endif
#include "PrefixFilterProxyModel.h"
#include "RecipientListModel.h"
#include "RowFilterProxyModel.h"
#include "Log.h"
#include "LogText.h"
#include "SingleInstanceGuard.h"
#include "ThemeController.h"
#include "StyleHintsColorScheme.h"
#include "IconImageProvider.h"
#include "UserListModel.h"
#ifdef BEEBEEP_VOICE_NOTES_ON_OPUS
#include "OpusVoiceRecorderBackend.h"
#include "SyntheticAudioSource.h"
#else
#include "QtMultimediaVoiceRecorderBackend.h"
#endif
#include "Version.h"
#include "VoiceRecorder.h"
#include "QtScreenshotBackend.h"
#include "PresetSessionProbe.h"
#include "SessionActivityWatcher.h"
#include "IdleWatcher.h"
#include "NewMessagesBarController.h"
#include "NoInputIdleProbe.h"
#include "MainThreadStage.h"
#include "ProcessEnd.h"
#if defined( Q_OS_IOS )
#include "EmptyTextFormatFilter.h"
#endif
#if !defined( Q_OS_LINUX ) || defined( Q_OS_ANDROID )
#include "AlwaysActiveSessionProbe.h"
#endif
#include "ScreenCapturePermissionGate.h"
#include "ScreenshotSourceModel.h"
#include "ScreenshotHeldImageProvider.h"
#include "LocalPictureImageProvider.h"
#include "VaultImageProvider.h"
#include "ScreenshotTaker.h"
#include "RunInBackgroundSetting.h"
#include "ListPhotosSetting.h"
#include "ListSearchSetting.h"
#include "NotificationPermission.h"
#include "BatteryExemption.h"
#include "DataFolderPrivacyNotice.h"
#include "LegacyRcNotice.h"
#include "KeyringAbsentNotice.h"
#include "BetaNotice.h"
#include "SmartUpdateNotice.h"
#include "FirewallNotice.h"
#include "LegacyPeersNotice.h"
#include "MediaPicker.h"
#if defined( Q_OS_IOS )
#include "IosKeyboardFrame.h"
#include "IosSystemBanner.h"
#endif
#include "MicrophoneAccess.h"
#include "MicrophoneLevelMeter.h"
#if defined( Q_OS_IOS ) || defined( Q_OS_MACOS )
#include "AppleSymbolRenderer.h"
#endif
#if defined( Q_OS_IOS )
#include "IosMediaPickerBackend.h"
#include "IosSystemShare.h"
#endif
#if defined( Q_OS_MACOS )
#include "MacSpaceWatcher.h"
#include "MacSystemShare.h"
#endif
#if defined( Q_OS_WIN )
#include "WindowsSystemShare.h"
#endif
#include "ScreenSharingBar.h"
#include "SystemShare.h"
#include "VoicePlaybackController.h"
#include "WindowAlerts.h"
#include "WindowGeometryController.h"
#include "FormFactor.h"
#include "PlatformQuickStyle.h"
#include "KeyboardTabFocus.h"
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
#include <QApplication>
#else
#include <QGuiApplication>
#endif
#if defined( BEEBEEP_HAS_WEBVIEW )
#include <QtWebView>
#endif
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QLocale>
#include <QPointer>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSettings>
#include <QUrl>
#include <QWindow>

#include <memory>
#include <algorithm>
#include <optional>

#if defined( Q_OS_ANDROID )
#include "AndroidBackgroundWake.h"
#include "AndroidFontScale.h"
#include "AndroidExitReason.h"
#include "AndroidForegroundService.h"
#include "AndroidMediaPickerBackend.h"
#include "AndroidNotificationShade.h"
#include "AndroidNotifier.h"
#include "AndroidSystemBanner.h"
#include "AndroidSystemShare.h"

#include <QJniObject>

#include <unistd.h>
#endif

#if defined( BEEBEEP_STATIC_CALL_PLUGIN )
#include <QtPlugin>
// The phones' call plugin, linked into the app as a static Qt plugin:
// PluginLoader::loadStaticPlugins() registers it, under the same category
// switch as a plugin folder and with no signature to check -- the app's own
// package is signed as a whole.
Q_IMPORT_PLUGIN( CallPlugin )
#endif

#if defined( BEEBEEP_STATIC_SCREENSHARE_PLUGIN )
#include <QtPlugin>
// The phones' screen share plugin, the same way: it watches a share, it
// never offers one.
Q_IMPORT_PLUGIN( ScreenSharePlugin )
#endif

namespace
{

/**
 * @brief The program and its arguments to start once this run has ended entirely (a separate identity); none by default.
 *
 * **Deliberately after runBeeBEEP() returns**: by then the data folder's single-instance guard is released, so the new
 * run takes the folder instead of raising the old window and leaving.
 */
std::optional<QStringList>& relaunchAfterExit()
{
  static std::optional<QStringList> relaunch;
  return relaunch;
}

/** @brief This program and its arguments, never one start's answers -- a restore's, --accept-new-keys (CommandLineOptions::withoutOneStartAnswers()): what any start again uses. */
QStringList argumentsToStartAgain()
{
  QStringList arguments = CommandLineOptions::withoutOneStartAnswers( QCoreApplication::arguments() );
  if( arguments.isEmpty() )
    arguments.append( QString() );
  arguments.first() = QCoreApplication::applicationFilePath();
  return arguments;
}

/** @brief Shows folder_path in the system's file manager; a log line when the system has none to open it with. */
void openFolder( const QString& folder_path )
{
  if( !QDesktopServices::openUrl( QUrl::fromLocalFile( folder_path ) ) )
    qCWarning( lcApp ) << "BeeBEEP could not open the folder:" << LogText::ownPath( folder_path );
}

/**
 * @brief Tells a mobile app's heartbeat decision whether BeeBEEP is in front, reopens what the system may have taken on a return, and logs every transition.
 *
 * **Deliberately only mobile**: desktop Active/Inactive/Hidden never
 * change behavior (a desktop messenger keeps working while minimized), and a
 * real desktop sleep is caught by CoreBootstrap's SystemPowerWatcher
 * instead (Qt::ApplicationSuspended is essentially never delivered on
 * desktop); there Active only tells CoreServices the machine is awake
 * (CoreServices::onWakeObserved()), in case a resume never came. On mobile
 * SmartInFrontJudge tells when BeeBEEP leaves the
 * front and when it comes back (only on Active). Leaving pauses the
 * heartbeat -- and Connection's keepalive traffic with it -- unless a
 * foreground service keeps the process alive: SmartBackgroundHeartbeat
 * decides, and its verdict pauses or resumes CoreServices.
 * The switch reaches Core through CoreThreadWait, waited for at most
 * `corePauseBudgetMsecs`: the OS may give no further CPU time after
 * Suspended. Back in front, the listening sockets are opened again and the
 * LAN searched (CoreServices::onBroughtBackToFront()): the system may have
 * taken them meanwhile, and the peers saw us leave.
 */
void onApplicationStateChanged( CoreServices& core_services, SmartBackgroundHeartbeat& heartbeat, SmartInFrontJudge& in_front_judge, int pause_budget_msecs,
                                Qt::ApplicationState state )
{
  const SmartInFrontJudge::Step step = in_front_judge.judge( state );
  switch( state )
  {
  case Qt::ApplicationActive:
  case Qt::ApplicationInactive:
    if( step == SmartInFrontJudge::Step::ComesToFront )
      qCDebug( lcApp ) << "BeeBEEP changed its state to ACTIVE, back in front";
    else if( !in_front_judge.isInFront() )
      qCDebug( lcApp ) << "BeeBEEP changed its state to INACTIVE, still in the background";
    break;
  case Qt::ApplicationSuspended:
  case Qt::ApplicationHidden:
    qCDebug( lcApp ) << "BeeBEEP changed its state to" << ( state == Qt::ApplicationSuspended ? "SUSPENDED" : "HIDDEN" );
    break;
  default:
    qCWarning( lcApp ) << "BeeBEEP changed its state to unknown code:" << state;
  }
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  if( step == SmartInFrontJudge::Step::Stays )
    return;
  const bool in_front = step == SmartInFrontJudge::Step::ComesToFront;
  heartbeat.setInFront( in_front ); // its verdict pauses or resumes the heartbeat, waited for the same way
  // A late run (the budget spent) still tells Core: harmless, the process is only frozen meanwhile.
  CoreServices* p_services = &core_services;
  CoreThreadWait::runWithin( core_services, [ p_services, in_front ]()
  {
    if( Core* core = p_services->core() )
      core->setApplicationForeground( in_front );
    if( in_front )
      p_services->onBroughtBackToFront();
  }, pause_budget_msecs, in_front ? "Core back in front" : "Core going to the background" );
#else
  Q_UNUSED( heartbeat )
  Q_UNUSED( pause_budget_msecs )
  // A third witness of a wake, after IOKit's and NSWorkspace's: CoreServices resumes only if still suspended.
  if( state == Qt::ApplicationActive )
  {
    CoreServices* p_services = &core_services;
    QMetaObject::invokeMethod( p_services, [ p_services ]() { p_services->onWakeObserved( QStringLiteral( "the application becoming active" ) ); } );
  }
#endif
}

/** This system's "start at login", nothing on a phone or for a run with --data-folder: the entry would start the default folder, not that one. */
std::unique_ptr<StartAtLoginStoreInterface> startAtLoginStore()
{
  const QStringList arguments = QCoreApplication::arguments();
  if( std::any_of( arguments.cbegin(), arguments.cend(), []( const QString& argument ) { return argument.startsWith( QLatin1String( "--data-folder" ) ); } ) )
    return nullptr;
#if defined( Q_OS_WIN )
  const QString windows = QStringLiteral( "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\" );
  return std::make_unique<StartAtLoginRunKey>( std::make_unique<QSettings>( windows + QStringLiteral( "Run" ), QSettings::NativeFormat ),
                                               std::make_unique<QSettings>( windows + QStringLiteral( "Explorer\\StartupApproved\\Run" ), QSettings::NativeFormat ) );
#elif defined( Q_OS_MACOS )
  return StartAtLoginMainApp::create(); // nothing for a build not signed for release; an earlier build's agent moved first
#elif defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  return std::make_unique<StartAtLoginDesktopFile>();
#else
  return nullptr;
#endif
}

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
/**
 * Raises Main.qml's own top-level Window -- shared between
 * SingleInstanceGuard::anotherInstanceLaunched() and
 * AppActions::show() (the tray's Show, a left-click on it) and
 * SystemTrayController::clicked(), the desktop-only events that all mean
 * "bring the real window to the front".
 * With chat_windows, the chats' own windows hidden together with it come back
 * too, and the one used last takes the keyboard.
 */
void raiseMainWindow( QQmlApplicationEngine& qml_engine, SessionActivityWatcher& session_activity_watcher, ChatWindows* chat_windows = nullptr )
{
  const MainThreadStage stage( "raising the main window" );
  // Asked while the session is locked (a later launch): shown at the return,
  // neither raised nor activated -- the return never takes the focus.
  const bool session_active = session_activity_watcher.isSessionActive();
  session_activity_watcher.whenActive( &qml_engine, [ &qml_engine, session_active, chats = QPointer<ChatWindows>( chat_windows ) ]()
  {
    for( QObject* root_object : qml_engine.rootObjects() )
    {
      if( auto* window = qobject_cast<QWindow*>( root_object ) )
      {
        if( chats && chats->bringBack( window, session_active ) )
          continue;
        WindowShower::showAsItWas( window );
        if( !session_active )
          continue;
        window->raise();
        window->requestActivate();
      }
    }
  } );
}

/**
 * Hides Main.qml's own top-level Window at once -- AppActions::hide(), Ctrl+M
 * (Cmd+Shift+H on macOS): where window_hider says, to the tray, which brings it
 * back (its Show, a left-click), or minimized where the desktop has none.
 */
void hideMainWindow( QQmlApplicationEngine& qml_engine, const WindowHider& window_hider )
{
  for( QObject* root_object : qml_engine.rootObjects() )
    window_hider.hide( qobject_cast<QWindow*>( root_object ) );
}

/**
 * Closes the window in front as its own close button does --
 * AppActions::closeWindow(), Cmd+W in the macOS menu bar: a game's or a
 * call's window when it has the focus, else Main.qml's, whose onClosing
 * decides where it goes (KeyWindow).
 */
void closeKeyWindow( QQmlApplicationEngine& qml_engine )
{
  QList<QWindow*> main_windows;
  for( QObject* root_object : qml_engine.rootObjects() )
  {
    if( QWindow* window = qobject_cast<QWindow*>( root_object ) )
      main_windows.append( window );
  }
  if( QWindow* window = KeyWindow::toClose( QGuiApplication::focusWindow(), main_windows ) )
    window->close();
}
#endif


#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
/**
 * @brief A start refused because another computer holds the data folder: its own small window, Quit or "open anyway".
 *
 * **Deliberately before anything of the folder is written**: no log file,
 * no marker, no settings -- the theme is read from the settings, never
 * set. "Open anyway" starts again with --take-over-data-folder, a
 * one-start answer.
 */
int askAboutDataFolderHeldElsewhere( const QString& host, QSettings& settings, QApplication& app )
{
#if defined( Q_OS_MACOS )
  QDir theme_dir( QFileInfo( settings.fileName() ).absolutePath() + QStringLiteral( "/themes" ) );
#else
  QDir theme_dir( QCoreApplication::applicationDirPath() + QStringLiteral( "/themes" ) );
#endif
  StyleHintsColorScheme system_color_scheme;
  ThemeController theme_controller( theme_dir, settings, system_color_scheme );
#if defined( Q_OS_MACOS )
  theme_controller.setOnlyOursRoot( QFileInfo( settings.fileName() ).absolutePath() );
#endif
  DataFolderHeldPrompt prompt( host, QFileInfo( settings.fileName() ).absolutePath() );
  QQmlApplicationEngine engine;
  engine.addImageProvider( QStringLiteral( "icon" ), new IconImageProvider() );
  theme_controller.publishTo( engine );
  ClipboardController clipboard_controller;
  engine.rootContext()->setContextProperty( "clipboardController", &clipboard_controller );
  engine.rootContext()->setContextProperty( "themeController", &theme_controller );
  engine.rootContext()->setContextProperty( "dataFolderHeldPrompt", &prompt );
  QObject::connect( &prompt, &DataFolderHeldPrompt::quitRequested, &app, &QCoreApplication::quit );
  QObject::connect( &prompt, &DataFolderHeldPrompt::openAnywayRequested, &app, []()
  {
    relaunchAfterExit() = argumentsToStartAgain() + QStringList { QStringLiteral( "--take-over-data-folder" ) };
    QCoreApplication::quit();
  } );
  engine.load( QUrl( QStringLiteral( "qrc:/qt/qml/BeeBEEP/src/qml/screens/DataFolderHeldWindow.qml" ) ) );
  if( engine.rootObjects().isEmpty() )
    return 1;
  app.exec();
  return 1;
}
#endif

/**
 * @brief The whole application: every object it creates, the database and
 * the services included, is destroyed before this returns.
 */
int runBeeBEEP( int argc, char* argv[] )
{
  const QString commit_stamp = CommitStamp::of( QStringLiteral( BEEBEEP_GIT_COMMIT ), BEEBEEP_GIT_DIRTY != 0 ); // the one stamp every line naming this build shows
#if defined( Q_OS_WIN )
  // First of all: a GUI program has no standard streams, so what a start says
  // would go nowhere -- the terminal's for --no-gui, --help and --version, a
  // message box for a refused start of the window (WindowsStartOutput).
  const bool terminal_text = CommandLineOptions::rawFlagPresent( argc, argv, "--no-gui" ) || CommandLineOptions::helpRequested( argc, argv )
                             || CommandLineOptions::versionRequested( argc, argv );
  WindowsStartOutput start_output( terminal_text ? WindowsStartOutput::Mode::Terminal : WindowsStartOutput::Mode::RefusalBox );
#elif !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // Started from the Dock, Finder or a launcher, standard error reaches nobody: a refused start of the window is shown
  // in a box (UnixStartOutput). Never for --no-gui, --help or --version, nor when a terminal reads standard error.
  const bool window_start = !CommandLineOptions::rawFlagPresent( argc, argv, "--no-gui" ) && !CommandLineOptions::helpRequested( argc, argv )
                            && !CommandLineOptions::versionRequested( argc, argv );
  UnixStartOutput start_output( window_start && UnixStartOutput::capturesFor( STDERR_FILENO ),
                                [ argc, argv ]( const QString& text ) { UnixStartOutput::showRefusalBox( text, argc, argv ); } );
#endif

  // Before the application object exists: a QGuiApplication constructor is
  // what loads a QPA platform plugin, and --help/--version ask "what are my
  // options", not to start any service or open a display.
  if( const std::optional<int> exit_code = CoreBootstrap::handleImmediateOptions( argc, argv, QStringLiteral( "beebeep" ), QStringLiteral( BEEBEEP_VERSION_STRING ),
                                                                                          commit_stamp ) )
    return *exit_code;

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // --no-gui is desktop-only: Android/iOS always provide a real UI surface,
  // so the feature is compiled out there rather than accepted and ignored.
  // It forces the "minimal" QPA platform plugin -- the lightest one Qt ships,
  // meant for a run that never creates a window. Deliberately not
  // "offscreen", which renders into a virtual framebuffer (useful for
  // screenshotting an invisible window, heavier than needed when QML is never
  // loaded). Only set if the caller hasn't already chosen a platform: --no-gui
  // asks to run headless, not to override an explicit choice.
  const bool no_gui = CommandLineOptions::rawFlagPresent( argc, argv, "--no-gui" );
  if( no_gui && !qEnvironmentVariableIsSet( "QT_QPA_PLATFORM" ) )
    qputenv( "QT_QPA_PLATFORM", "minimal" );
#else
  const bool no_gui = false;
#endif

  const std::optional<QString> data_folder = CoreBootstrap::resolveDataFolder( argc, argv, QStringLiteral( "beebeep" ) );
  if( !data_folder )
    return 1;

#if defined( Q_OS_WIN )
  // Before any window exists: the process takes BeeBEEP's AppUserModelID only
  // when the installer's shortcut carries it -- without one, Windows would
  // write the raw id as the tray balloon's header.
  const QStringList toast_shortcut_paths = ToastShortcut::installerShortcutPaths();
  if( !no_gui && ToastShortcut::anyCarries( toast_shortcut_paths, ToastShortcut::appUserModelId() ) )
    ToastShortcut::setProcessAppUserModelId( ToastShortcut::appUserModelId() );
#endif

  WindowDrawing::paceRedrawsByTimer(); // read by Qt once, at the first window's device

  // Qt WebView must be initialised before the application object, and only where a backend exists: with none, creating a view
  // aborts the process. A headless run (--no-gui) has no window to put one in.
  MiniAppViewBackend::Availability web_view = MiniAppViewBackend::Availability::NoBackend;
#if defined( BEEBEEP_HAS_WEBVIEW )
  if( !no_gui )
    web_view = MiniAppViewBackend::availability();
  if( web_view == MiniAppViewBackend::Availability::Available )
    QtWebView::initialize();
#endif

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  QApplication app( argc, argv );
#else
  QGuiApplication app( argc, argv );
#endif
#if defined( Q_OS_MACOS )
  // Before any event loop: the launch it reads happens inside the first one.
  LoginLaunchDetector login_launch_detector;
#endif
#if defined( Q_OS_IOS )
  EmptyTextFormatFilter empty_text_format_filter;
  app.installEventFilter( &empty_text_format_filter ); // a one-line field's cursor never born at the origin
#endif
  applyTabFocusToAllControls(); // whatever the system's keyboard navigation says
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  WheelScroller wheel_scroller;
  app.installEventFilter( &wheel_scroller ); // a fast wheel goes as far as a slow one, in every list and page
#endif

  CoreBootstrap bootstrap( QStringLiteral( "BeeBEEP" ), QStringLiteral( BEEBEEP_VERSION_STRING ), *data_folder, no_gui, BEEBEEP_BUILD_EPOCH_SECS );
  bootstrap.setCommitHash( commit_stamp );
#if !defined( Q_OS_WIN ) && !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  if( !start_output.capturePath().isEmpty() )
    bootstrap.setStartNote( QStringLiteral( "Standard error goes to %1 until the start is done" ).arg( start_output.capturePath() ) );
#endif
  bootstrap.setTestPluginAllowed( true ); // --test-plugin: the test harness's echo plugin, never in beebeep-relay
  bootstrap.setMiniAppBrowserOpener( []( const QUrl& url ) { return QDesktopServices::openUrl( url ); } ); // the page of a game where no web view carries it: the system browser
  bootstrap.setPluginLoadingAllowed( true ); // the plugin libraries of plugins/ beside the executable and under the data folder, never in beebeep-relay
  bootstrap.setReadableImageTypes( FileTransferController::readableImageMimeTypes() ); // told to every peer, which converts what this device cannot draw
#if defined( BEEBEEP_LEGACY_VOICE_CONVERSION )
  bootstrap.setLegacyVoiceConverter( std::make_shared<LegacyVoiceConverter>() ); // a voice note reaches a 5.x as the WAV it plays in its own player
#endif
#if !defined( Q_OS_MACOS )
  app.setWindowIcon( QIcon( ":/icons/beebeep-dark.svg" ) ); // the rich bee everywhere, its antennae outlined for a dark taskbar
#endif
  // **Deliberately none on macOS**: Qt makes the window icon the Dock's, which would replace the bundle's
  // icon (beebeep.icns) with the bare logo while BeeBEEP runs; a Mac window shows no icon of its own.
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  // The packages' desktop entry (assets/linux/beebeep.desktop): on Wayland
  // this is the window's app_id, which the shell matches to that entry for
  // the dock's icon and name.
  QGuiApplication::setDesktopFileName( QStringLiteral( "beebeep" ) );
#endif

  const std::optional<int> start_exit_code = bootstrap.start();
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  if( !CoreBootstrap::showsStartOutput( bootstrap.startOutcome() ) )
    start_output.startSucceeded(); // only a refused start shows what it said
#endif
  if( start_exit_code )
  {
    if( bootstrap.relaunchArguments().has_value() ) // a restore at this start: started again on the restored data
      relaunchAfterExit() = bootstrap.relaunchArguments();
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
    if( !no_gui && bootstrap.startOutcome() == CoreBootstrap::StartOutcome::HeldElsewhere )
      return askAboutDataFolderHeldElsewhere( bootstrap.dataFolderHolderHost(), bootstrap.guiSettings(), app );
#endif
    return *start_exit_code;
  }

#if defined( Q_OS_WIN )
  // Once this is the one instance: the class Windows calls for a click in the
  // notification center -- or for the click that started BeeBEEP with
  // -Embedding, waiting meanwhile -- when the installer's shortcut names it.
  ToastActivator toast_activator( ToastActivator::beebeepClsid() );
  if( !no_gui && ToastShortcut::anyNamesActivator( toast_shortcut_paths, ToastActivator::beebeepClsid() ) )
    toast_activator.registerClassObject();
#endif

  QSettings& settings = bootstrap.guiSettings(); // the GUI thread's own instance; Core keeps bootstrap.settings()
  CoreServices& core_services = bootstrap.coreServices();
  // This executable converts images, so the console's set_avatar/
  // set_group_avatar accept any picture here -- --no-gui included -- on the
  // console running now and on each one Settings switches on later.
  CoreServices* p_core_services = &core_services; // lives on Core's thread: reached through a wait or a post, never called from here
  CoreThreadWait::runWithin( core_services, [ p_core_services ]() { p_core_services->setConsoleAvatarPreparer( &AvatarImagePreparer::pngFromFile ); },
                             bootstrap.diagnosticsConfig().coreStartupBudgetMsecs, "the console's avatar preparer" );
  // A phone's heartbeat: paused in the background unless something keeps
  // BeeBEEP alive there (the foreground service below, on Android).
  SmartBackgroundHeartbeat background_heartbeat;
  // The contexts are this thread's objects: the slots run here and wait for Core's thread.
  QObject::connect( &background_heartbeat, &SmartBackgroundHeartbeat::runningChanged, &background_heartbeat, [ &core_services, &bootstrap ]( bool running )
  {
    CoreServices* p_services = &core_services;
    CoreThreadWait::runWithin( core_services, [ p_services, running ]()
    {
      if( running )
        p_services->resume();
      else
        p_services->pause();
    }, bootstrap.diagnosticsConfig().corePauseBudgetMsecs, running ? "the heartbeat's resume" : "the heartbeat's pause" );
  } );
  // Whoever asks whether BeeBEEP is in front hears it from here, never from Qt's signal, whose value may be old.
  ApplicationStateWatcher application_state_watcher;
  QObject::connect( &application_state_watcher, &ApplicationStateWatcher::stateChanged, &background_heartbeat,
    [ &core_services, &background_heartbeat, &bootstrap, in_front_judge = SmartInFrontJudge() ]( Qt::ApplicationState state ) mutable
    { onApplicationStateChanged( core_services, background_heartbeat, in_front_judge, bootstrap.diagnosticsConfig().corePauseBudgetMsecs, state ); } );

  if( no_gui )
  {
    qCDebug( lcApp ) << "BeeBEEP running headless (--no-gui) -- QML/UI never loaded";
    if( SmartUpdateNotice::isBeta( QCoreApplication::applicationVersion() ) )
      qCInfo( lcApp ) << "BeeBEEP" << QCoreApplication::applicationVersion() << "is a beta version: keep it updated to the latest version available";
    return bootstrap.exec();
  }

  // Before QQmlApplicationEngine is constructed: the style is fixed for the life of the process.
  applyPlatformQuickStyle();

#if defined( Q_OS_ANDROID )
  // Qt's Android font is frozen at the scale its first run met, and sized in
  // pixels: the system's text size is Android's scale, in points, read now
  // and handed to the theme below (it outlives theme_controller).
  AndroidFontScale android_font_scale;
  android_font_scale.update();
#endif

  // The layout direction follows the translation
  // actually installed, never the system locale -- an Arabic system with no
  // Arabic translation stays left-to-right, around English text. Always set
  // explicitly, before any QML loads; Main.qml's LayoutMirroring reads it.
  QGuiApplication::setLayoutDirection( bootstrap.translationLoader().locale().textDirection() ); // none installed: English, left to right
#if defined( Q_OS_WIN )
  // Before any text is laid out: Windows' own fallback draws Chinese with a Japanese font and SimSun.
  CjkFallbackFonts::install( CjkFallbackFonts::hanFamily( bootstrap.translationLoader().locale(), QLocale::system().uiLanguages() ) );
#endif

  // Installed before any QML text is laid out. Empty where no font is bundled
  // (macOS, iOS, Android) or the install failed: the system emoji font is
  // used then, and About omits the credit.
  QString bundled_emoji_font_family;
  QString bundled_emoji_font_version;
#if defined( BEEBEEP_BUNDLE_EMOJI_FONT )
  bundled_emoji_font_family = EmojiFont::install( EmojiFont::c_bundledFile );
  bundled_emoji_font_version = QStringLiteral( BEEBEEP_EMOJI_FONT_VERSION );
#endif
  // Before the list below, which names its catalog's Unicode version.
  EmojiController emoji_controller( settings );
  // Defined by the build only where this executable links the audio
  // libraries (the voice notes' own recorder, the phones' static call plugin).
  std::optional<QString> opus_version;
  std::optional<QString> ogg_version;
  std::optional<QString> webrtc_apm_version;
  std::optional<QString> abseil_version;
#if defined( BEEBEEP_OPUS_VERSION )
  opus_version = QStringLiteral( BEEBEEP_OPUS_VERSION );
  ogg_version = QStringLiteral( BEEBEEP_OGG_VERSION );
#endif
#if defined( BEEBEEP_WEBRTC_APM_VERSION )
  webrtc_apm_version = QStringLiteral( BEEBEEP_WEBRTC_APM_VERSION );
  abseil_version = QStringLiteral( BEEBEEP_ABSEIL_VERSION );
#endif
  const QVariantList third_party_components = ThirdPartyComponents::list( QStringLiteral( BEEBEEP_QTKEYCHAIN_VERSION ),
                                                                          bundled_emoji_font_family, bundled_emoji_font_version,
                                                                          emoji_controller.catalogVersion(),
                                                                          opus_version, ogg_version, webrtc_apm_version, abseil_version );

  // The interface's door to Core, before every object that reads Core and destroyed after them.
  CoreClient core_client( *core_services.core(), *core_services.corePublisher() );
  AppController app_controller( core_client, bootstrap.translationLoader().locale() ); // the months in BeeBEEP's language, not the system's
  // Looks for an old 5.x installation right here, before the QML loads, so a
  // genuine first start already shows the old name, color and picture on
  // FirstRunScreen.qml; a --display-name keeps its name over the old one.
  LegacyImportController legacy_import_controller( core_client, QString(), !TextRules::cleanName( bootstrap.arguments().displayName ).isEmpty() );
  if( !bootstrap.isDataFolderReadOnly() )
    legacy_import_controller.offerLeftOpen( settings ); // a first start that asked nothing: the bar asks

  // Declared here, before qml_engine like every other context-property object
  // (destruction order), and given the engine below through publishTo() once
  // it exists.
#if defined( Q_OS_MACOS )
  // **Deliberately the data folder on macOS, not beside the executable**:
  // Contents/MacOS holds code only, so a theme file there stops codesign,
  // and editing anything inside a signed bundle breaks its seal. The data
  // folder is where the user's own plugins are looked for too.
  QDir theme_dir( QFileInfo( settings.fileName() ).absolutePath() + QStringLiteral( "/themes" ) );
#else
  QDir theme_dir( QCoreApplication::applicationDirPath() + QStringLiteral( "/themes" ) );
#endif
  StyleHintsColorScheme system_color_scheme; // must outlive theme_controller, constructed just above it
  ThemeController theme_controller( theme_dir, settings, system_color_scheme );
#if defined( Q_OS_ANDROID )
  // Again whenever BeeBEEP comes back to the front: a new size is chosen in Android's settings.
  theme_controller.setSystemPointSizeSource( [ &android_font_scale ]() { return android_font_scale.pointSize(); } );
  QObject android_font_scale_context; // after theme_controller: gone first, the connection never outlives it
  QObject::connect( &application_state_watcher, &ApplicationStateWatcher::stateChanged, &android_font_scale_context, [ &android_font_scale, &theme_controller ]( Qt::ApplicationState state )
  {
    if( state == Qt::ApplicationActive && android_font_scale.update() )
      theme_controller.followSystemFont();
  } );
#endif
#if defined( Q_OS_MACOS )
  theme_controller.setOnlyOursRoot( QFileInfo( settings.fileName() ).absolutePath() );
#endif
  QStringList appearance_rc_warnings;
  theme_controller.setTextSizeDefault( RcPolicy::textSizeDefault( bootstrap.rcFileInForce(), &appearance_rc_warnings ) );
  ListSearchSetting list_search( settings, RcPolicy::alwaysShowSearchDefault( bootstrap.rcFileInForce(), &appearance_rc_warnings ) );
  // The Archive's and BEEP's icons in the side bar: the person's last choice, or the administrator's start.
  SideBar side_bar( settings, RcPolicy::archiveInSideBarStart( bootstrap.rcFileInForce(), &appearance_rc_warnings ),
                    RcPolicy::beepInSideBarStart( bootstrap.rcFileInForce(), &appearance_rc_warnings ) );
  for( const QString& warning : std::as_const( appearance_rc_warnings ) )
    qCWarning( lcApp ) << qPrintable( LogText::ownPath( bootstrap.rcFileInForce() ) ) << ":" << qPrintable( warning );
  // A mini-app's page follows BeeBEEP's light or dark, not the browser's.
  bootstrap.setMiniAppColorScheme( theme_controller.isDark() );
  QObject::connect( &theme_controller, &ThemeController::darkChanged, &theme_controller, [ &bootstrap, &theme_controller ]() { bootstrap.setMiniAppColorScheme( theme_controller.isDark() ); } );
  QStringList users_rc_warnings; // of every [Users] key, said once below
  // The Users list's two ticks: the person's last choice, or the administrator's start.
  UserListLayout user_list_layout( settings, RcPolicy::usersCompactListStart( bootstrap.rcFileInForce(), &users_rc_warnings ),
                                   RcPolicy::usersShowDeviceNamesStart( bootstrap.rcFileInForce(), &users_rc_warnings ) );
  // What the console tells and sets of the window -- its own settings, and the gui_* commands (debug scope): the menu bar,
  // the theme, a screen by name -- the console started now and any started later.
  ConsoleGuiController console_gui_controller( theme_controller, user_list_layout, list_search, bootstrap.arguments().hideMenuBar );
  ConsoleGuiController* p_console_gui_controller = &console_gui_controller;
  CoreThreadWait::runWithin( core_services, [ p_core_services, p_console_gui_controller ]() { p_core_services->setConsoleGui( p_console_gui_controller, p_console_gui_controller ); },
                             bootstrap.diagnosticsConfig().coreStartupBudgetMsecs, "the console's GUI" );
#if defined( Q_OS_WIN )
  // A window started behind another program can stay active for Qt while
  // the person looks elsewhere: the system says whose the foreground is,
  // and flashes the taskbar button where Qt's alert() would not. Declared
  // before the controllers that hold them, so they are destroyed after.
  WindowsForegroundProbe foreground_probe;
  WindowsWindowAlert window_alert;
#endif
  NotificationController notification_controller( core_client );
  E2EIdentityController e2e_identity_controller( core_client );
  FirstKeyReviewController first_key_review_controller( core_client );
  LegacyPeersNotice legacy_peers_notice( core_client, settings ); // BeeBEEP 5.x users on the network: the notice to update them
  DataFolderPrivacyNotice data_folder_privacy_notice( core_client, settings ); // the data folder not private: once per folder
  KeyringAbsentNotice keyring_absent_notice( core_client, settings ); // no keyring, the key in the settings file: once per start until hidden
  BetaNotice beta_notice( settings, QCoreApplication::applicationVersion() ); // a beta: at every start until hidden for this version
  FirewallNotice firewall_notice( core_client, settings ); // the firewall keeps other devices out: the banner until closed or hidden
  // A 5.x beebeep.rc setting an option this version does not use: once per file, on top.
  LegacyRcNotice legacy_rc_notice( settings, bootstrap.rcFileInForce(), RcFile::read( bootstrap.rcFileInForce() ).holdsUnusedLegacyOption() );
  NetworkController network_controller( core_client, &settings ); // the firewall's and the local network's prompts, said before they come

  // Menu bar and application actions: every user command defined once, for
  // the menu bar, the tray and any future global shortcut; Main.qml tells it
  // what is on screen, AppActionRouter.qml and the connections below act on
  // it. After the translator, so its labels come out translated; before the
  // tray, whose menu offers them.
  AppActions app_actions;
  QObject::connect( app_actions.quit(), &AppAction::triggered, &app, &QCoreApplication::quit ); // a real quit, never the close-to-tray path
  // A separate identity is ready for the next start: a real quit, then the same program again -- main() on a computer,
  // BeeRestart's own process on Android, which waits for this one to end.
  QObject::connect( &app_controller, &AppController::restartRequested, &app, [ &app_actions ]()
  {
#if defined( Q_OS_ANDROID )
    QJniObject::callStaticMethod<void>( "net/beebeep/beebeep/BeeRestart", "schedule", "(Landroid/content/Context;)V",
                                        QNativeInterface::QAndroidApplication::context().object<jobject>() );
#else
    relaunchAfterExit() = argumentsToStartAgain();
#endif
    app_actions.quit()->trigger();
  } );
  // The two folders, in the system's file manager: read again at each press, the administrator's may appear meanwhile.
  QObject::connect( app_actions.openResourceFolder(), &AppAction::triggered, &app, [ &bootstrap ]()
  {
    openFolder( CoreBootstrap::resourceFolderPath( bootstrap.rcFileInForce(), QCoreApplication::applicationDirPath() ) );
  } );
  QObject::connect( app_actions.openDataFolder(), &AppAction::triggered, &app, [ data_folder = bootstrap.dataFolder() ]()
  {
    openFolder( data_folder );
  } );
  // BeeBEEP's own keys (Hide): off until the user turns them on.
  ShortcutSettings shortcut_settings( settings );
  app_actions.applyShortcuts( shortcut_settings );
  QObject::connect( &shortcut_settings, &ShortcutSettings::enabledChanged, &app_actions, [ &app_actions, &shortcut_settings ]() { app_actions.applyShortcuts( shortcut_settings ); } );
  QObject::connect( &shortcut_settings, &ShortcutSettings::keysChanged, &app_actions, [ &app_actions, &shortcut_settings ]() { app_actions.applyShortcuts( shortcut_settings ); } );

  // Which bars on top of the window show: every live bar, the most serious
  // state, the first notice; the tip only once nothing shows. Before the QML
  // engine, so it outlives every bar that tells it its wish.
  SmartTopBars top_bars;

  // The tip of the day on the Chats list: this platform's tips, a text's key
  // the one this system and the person's settings really have, the card at
  // most once a day, once the Shell is first on screen.
  TipController tip_controller( settings, TipCatalogue::idsFor( TipCatalogue::thisPlatform() ) );
  tip_controller.setWords( TipCatalogue::thisPlatform(), [ &shortcut_settings ]( TipText::Key key )
  {
    if( key == TipText::Key::Find )
      return QKeySequence( QKeySequence::Find ).toString( QKeySequence::NativeText );
#if defined( Q_OS_MACOS )
    Q_UNUSED( shortcut_settings ) // the Mac's Hide is the system's key, never ours
    return QKeySequence( Qt::CTRL | Qt::Key_H ).toString( QKeySequence::NativeText ); // the application menu's own Hide, always on
#else
    return shortcut_settings.key( QLatin1String( ShortcutSettings::c_hideToTray ) ).toString( QKeySequence::NativeText );
#endif
  } );
  QObject::connect( &app_actions, &AppActions::shellReadyChanged, &tip_controller, [ &app_actions, &tip_controller, &bootstrap, shown = false ]() mutable
  {
    if( shown || !app_actions.isShellReady() )
      return;
    shown = true;
    if( !bootstrap.isDataFolderReadOnly() ) // a tip marks its day: nothing written into the data folder this run
      tip_controller.showAtStart();
  } );

  StartAtLogin start_at_login( startAtLoginStore(), StartAtLogin::currentExecutable(),
                               StartAtLogin::defaultOn( RcPolicy::startAtLoginDefault( bootstrap.rcFileInForce() ), !PortableMode::detect().isEmpty() ),
                               { .startedAtLogin = bootstrap.arguments().startedAtLogin,
                                 // A run that writes nothing into the data folder is no build's first start: nothing noted.
                                 .firstStartOfThisBuild = !bootstrap.isDataFolderReadOnly()
                                                          && StartAtLogin::noteStartOfBuild( settings, QStringLiteral( BEEBEEP_VERSION_STRING ) ),
#if defined( Q_OS_MACOS )
                                 .startKnown = login_launch_detector.isKnown() } );
  // An agent left from an earlier build still passes the argument.
  QObject::connect( &login_launch_detector, &LoginLaunchDetector::known, &start_at_login, [ &start_at_login, &bootstrap ]( bool started_at_login )
  {
    start_at_login.learnStart( started_at_login || bootstrap.arguments().startedAtLogin );
  } );
#else
                               } );
#endif
  start_at_login.followMovedExecutable();
  if( bootstrap.isFirstRunConfirmedAlone() && start_at_login.isAvailable() )
    start_at_login.setOn( start_at_login.isDefaultOn() ); // the first-run screen's switch, where no screen asks

  // On a phone the window stays "active" with the screen off or another app in front: only the application's
  // state tells that nobody sees BeeBEEP. **Deliberately before the desktop's block**: a phone needs it most.
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  constexpr bool is_phone = true;
#else
  constexpr bool is_phone = false;
#endif
  QObject::connect( &application_state_watcher, &ApplicationStateWatcher::stateChanged, &notification_controller,
                    [ &notification_controller ]( Qt::ApplicationState state ) { notification_controller.setApplicationState( state, is_phone ); } );
  notification_controller.setApplicationState( app.applicationState(), is_phone ); // started with no window in sight, Qt reports no change

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // The one QSystemTrayIcon that is both the tray/minimize-to-tray mechanism
  // and NotificationController's own desktop notification backend while the
  // window isn't active.
  // What a balloon's click may open: Qt's own balloon on Linux shows one at a
  // time; macOS' notification centre and Windows' Action Center keep the
  // earlier ones listed and clickable, so there two chats shown mean the list.
#if defined( Q_OS_LINUX )
  constexpr auto tray_balloons = TrayClickTarget::Mode::Replace;
#else
  constexpr auto tray_balloons = TrayClickTarget::Mode::Stack;
#endif
  SystemTrayController system_tray_controller( settings, *app_actions.show(), *app_actions.quit(), notification_controller, tray_balloons );
  // Where the window goes when put away -- the close button, Ctrl+M: the tray, or minimized with none.
  WindowHider window_hider( []() { return QSystemTrayIcon::isSystemTrayAvailable(); } );
  notification_controller.setWindowShowSupported( WindowShower::isSupported() );
  window_hider.endOnlyWhenAsked(); // a game's or a call's window closed, the main one in the tray: BeeBEEP goes on
  // What the close button does; the retired switch's key leaves the settings here.
  CloseActionSetting close_action_setting( settings );
  // Whether a chat may have a window of its own: off until turned on, or the administrator's rc sets it.
  QStringList chat_windows_rc_warnings;
  const std::optional<bool> chat_windows_rc_enabled = RcPolicy::chatWindowsEnabled( bootstrap.rcFileInForce(), &chat_windows_rc_warnings );
  ChatWindowsSetting chat_windows_setting( settings, chat_windows_rc_enabled, RcPolicy::chatWindowsEveryChat( bootstrap.rcFileInForce(), &chat_windows_rc_warnings ) );
  for( const QString& warning : std::as_const( chat_windows_rc_warnings ) )
    qCWarning( lcApp ) << qPrintable( LogText::ownPath( bootstrap.rcFileInForce() ) ) << ":" << qPrintable( warning );
  // How the window comes up at every start: the person's, or locked by the administrator's rc.
  QStringList start_window_rc_warnings;
  StartWindowSetting start_window_setting( settings, RcPolicy::windowStart( bootstrap.rcFileInForce(), &start_window_rc_warnings ) );
  for( const QString& warning : std::as_const( start_window_rc_warnings ) )
    qCWarning( lcApp ) << qPrintable( LogText::ownPath( bootstrap.rcFileInForce() ) ) << ":" << qPrintable( warning );
#if defined( Q_OS_LINUX )
  // The desktop's own notifications over the session bus, the tray's
  // showMessage() where no daemon answers.
  FreedesktopNotifier freedesktop_notifier( QDBusConnection::sessionBus(), &system_tray_controller );
  notification_controller.setDesktopNotifier( &freedesktop_notifier );
  // The desktop's do-not-disturb, asked before each beep.
  FreedesktopQuietProbe quiet_probe( QDBusConnection::sessionBus(), qEnvironmentVariable( "XDG_CURRENT_DESKTOP" ) );
  NotificationSound notification_sound( core_client, &quiet_probe );
  notification_controller.setQuietProbe( &quiet_probe );
#elif defined( Q_OS_WIN )
  // Windows' own toasts, silent, when the installer's shortcut carries our
  // id; the tray's balloon, silent too, where it does not (a portable copy).
  WindowsToastNotifier windows_toast_notifier( ToastShortcut::appUserModelId(), toast_shortcut_paths, &system_tray_controller );
  windows_toast_notifier.setActivator( &toast_activator );
  notification_controller.setDesktopNotifier( &windows_toast_notifier );
  // Do not disturb, Focus, full screen, a locked screen: asked before each beep.
  WindowsQuietReader quiet_reader( ToastShortcut::appUserModelId() );
  WindowsQuietProbe quiet_probe( quiet_reader );
  NotificationSound notification_sound( core_client, &quiet_probe );
  notification_controller.setQuietProbe( &quiet_probe );
  notification_controller.setForegroundProbe( &foreground_probe );
  notification_controller.setWindowAlert( &window_alert );
#else
#if defined( Q_OS_MACOS )
  // macOS' own notifications, each opening its own chat, and the system's
  // question that also lets the Dock show the unread count; the tray's
  // balloon outside an app bundle (a bare binary), where they cannot work.
  std::unique_ptr<AppleUserNotificationCenter> apple_notification_center;
  std::unique_ptr<MacUserNotifier> mac_user_notifier;
  if( AppleUserNotificationCenter::isUsableHere() )
  {
    apple_notification_center = std::make_unique<AppleUserNotificationCenter>();
    mac_user_notifier = std::make_unique<MacUserNotifier>( *apple_notification_center );
    notification_controller.setDesktopNotifier( mac_user_notifier.get() );
  }
  else
  {
    notification_controller.setDesktopNotifier( &system_tray_controller );
  }
#else
  notification_controller.setDesktopNotifier( &system_tray_controller );
#endif
  // Nothing read of the system's quiet here yet: macOS' Focus needs an
  // entitlement and the person's permission.
  NotificationSound notification_sound( core_client, nullptr );
#endif
  // BeeBEEP's own beep after a notification the system shows silently.
  notification_sound.load();
  notification_controller.setNotificationSound( &notification_sound );
  // The first close to the tray says that BeeBEEP is still running, once.
#if defined( Q_OS_MACOS )
  TrayHideNotice tray_hide_notice( settings, {} ); // a Mac application that stays in the Dock tells nobody
#else
  TrayHideNotice tray_hide_notice( settings, [ &notification_controller ]( const QString& title, const QString& text )
  {
    return notification_controller.notifyPutAway( title, text );
  } );
#endif
#endif
#if defined( Q_OS_ANDROID )
  // The phone's own notifications, in Android's shade: one per chat with its
  // unread lines, as WhatsApp and Telegram show them; the channel sounds,
  // never a beep of BeeBEEP's. "Mark as read" is the very path opening the
  // chat takes; a quit takes them all back.
  AndroidNotificationShade notification_shade;
  AndroidNotifier android_notifier( notification_shade );
  notification_controller.setDesktopNotifier( &android_notifier );
  QObject::connect( &android_notifier, &AndroidNotifier::markAsReadRequested, &core_client, &CoreClient::markChatRead );
  QObject::connect( &app, &QCoreApplication::aboutToQuit, &android_notifier, &AndroidNotifier::withdrawAll );
#endif
  // The messages received between the network's start and here, notified now that a notifier is set.
  notification_controller.catchUpWithTheStart();

  UserListModel user_list_model( core_client );
  ManualConnectController manual_connect_controller( core_client );
  AddedAddressesController added_addresses_controller( core_client );
  ConnectionTestController connection_test_controller( core_client );
  CirclesController circles_controller( core_client );
  KeepMessagesController keep_messages_controller( core_client );
  OfficeController office_controller( core_client );
  SupportController support_controller( core_client );
  BackupController backup_controller( core_client );
  // The restore screen and what this start says about a restore; its end, and its Cancel, start BeeBEEP again.
  BackupRestoreController backup_restore_controller( core_client );
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // Not while a backup is being read into place: the close does then what was chosen.
  window_hider.setFirstStartPending( [ &app_controller, &backup_restore_controller ]() { return !app_controller.localProfileConfigured() && !backup_restore_controller.isBusy(); } );
#endif
  backup_restore_controller.setStartOutcome( bootstrap.restoreResult(), bootstrap.restoreNeededBytes(), bootstrap.restoreUndone() );
  QObject::connect( &backup_restore_controller, &BackupRestoreController::relaunchRequested, &app, [ &app_actions ]()
  {
    relaunchAfterExit() = argumentsToStartAgain();
    app_actions.quit()->trigger();
  } );
  // "Restore from a backup file..." while BeeBEEP runs: started again with the restore's options after what any
  // start again keeps, so the file is named once; the one quit, File > Quit's.
  BackupRestoreStarter backup_restore_starter( core_client, backup_controller );
  QObject::connect( &backup_restore_starter, &BackupRestoreStarter::relaunchRequested, &app, [ &app_actions ]( const QStringList& options )
  {
    relaunchAfterExit() = argumentsToStartAgain() + options;
    app_actions.quit()->trigger();
  } );
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // **Deliberately a computer's only**, the gate of main()'s relaunch: on a phone a restore would only quit.
  app_actions.setBackupAvailable( true );
#endif
  QObject::connect( &backup_controller, &BackupController::stateChanged, &app_actions, [ &app_actions, &backup_controller ]()
  {
    app_actions.setBackupRunning( backup_controller.isRunning() );
  } );
  CrashReportController crash_report_controller( core_client, bootstrap.dataFolder(), bootstrap.crashNoticeReportFile() );
  FirstContactController first_contact_controller( core_client );
  SearchBannerController search_banner_controller( core_client, SearchBannerController::c_endShownMsecs,
                                                   SmartJustFound( SmartJustFound::minutesFrom( settings, RcPolicy::usersJustFoundMinutes( bootstrap.rcFileInForce(), &users_rc_warnings ) ) ) );
  ChatListModel chat_list_model( core_client );
  AttachmentThumbnailCache attachment_thumbnail_cache; // before the model and the engine: both reach it until they go
  ChatMessageListModel chat_message_list_model( core_client );
  ChatWindowModels::prepareMessages( chat_message_list_model, attachment_thumbnail_cache, emoji_controller ); // emoji_controller is built above and outlives the model
  PresetMessageListModel preset_message_list_model( core_client );
  FileTransferController file_transfer_controller( core_client, &settings ); // [FileTransfer] ConvertUnreadablePictures, the GUI thread's settings
  FileTransferListModel file_transfer_list_model( core_client );
  // The archives live in beecache.db, which ServiceHost opens, on Core's side: a run without
  // one publishes no archive and drops every request.
  ChatArchiveImageCache chat_archive_image_cache;
  ChatArchiveListModel chat_archive_list_model( core_client );
  ChatArchiveEntryModel chat_archive_entry_model( core_client, chat_archive_image_cache );
  ClipboardController clipboard_controller;
  AttachmentOpener attachment_opener; // every peer's file or link the person opens
  CodeViewer code_viewer( &settings );
  // After CoreBootstrap, so a console already running is the command line's.
  ConsoleController console_controller( core_client );
  // The plugin host as QML sees it, and the Play/Tools actions of the conversation on screen.
  PluginController plugin_controller( core_client );
#if defined( BEEBEEP_USE_MINI_APPS )
  plugin_controller.setBundleInstaller( bootstrap.miniAppInstaller() );
#endif
  CatalogueController catalogue_controller( core_client );
#if defined( BEEBEEP_USE_MINI_APPS )
  catalogue_controller.setBackend( &core_services.core()->catalogueReader(), bootstrap.catalogueInstaller() );
#endif
  MiniAppViewController mini_app_view_controller( core_client, web_view );
  plugin_controller.setMiniAppView( &mini_app_view_controller );
  PluginActionsModel plugin_actions_model( core_client );
  // The person's microphone and speaker ([Audio]), followed by the ring, the voice notes and the call: before them all.
  AudioDeviceController audio_device_controller( settings );
  // --no-microphone (development builds, checked by the bootstrap): no microphone listed, before anything reads the list.
  if( bootstrap.arguments().noMicrophone )
  {
    qCWarning( lcApp ) << "BeeBEEP: --no-microphone -- no microphone is listed, whatever is connected";
    audio_device_controller.setDeviceLister( &AudioDeviceController::systemDevicesWithoutMicrophones );
  }
  // --synthetic-microphone (development builds; never beside --no-microphone, refused by the bootstrap): its microphone listed too.
  if( bootstrap.arguments().syntheticMicrophone )
    audio_device_controller.setDeviceLister( &AudioDeviceController::systemDevicesWithSyntheticMicrophone );
  // A mode that rings: the banner, the caller's strip, BeeBEEP's own ring, the microphone asked first.
  RingTone ring_tone;
  ring_tone.setDeviceProvider( [ &audio_device_controller ]() { return audio_device_controller.speakerDevice(); } );
  audio_device_controller.setTestSound( &ring_tone ); // the Speaker page's "Play a test sound"
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS ) // a phone's notifications sound by the system: no beep of BeeBEEP's there
  // The message beep on the same speaker: one choice for every sound.
  notification_sound.setDeviceProvider( [ &audio_device_controller ]() { return audio_device_controller.speakerDevice(); } );
#endif
  // A call reads the choice on Core's thread: told now and at each change, the settings staying the interface's own -- through
  // the choice handler, before the call window's QML hears choiceChanged() and asks the call to reopen its devices.
  const auto tell_core_audio_devices = [ &core_client, &audio_device_controller ]()
  {
    core_client.setChosenAudioDevices( AudioDeviceChoice::deviceId( audio_device_controller.microphone() ),
                                       AudioDeviceChoice::deviceId( audio_device_controller.speaker() ) );
  };
  tell_core_audio_devices();
  audio_device_controller.setChoiceHandler( tell_core_audio_devices );
  // Whether the microphone may be used: on Windows its privacy settings too, before a ring or a voice note.
  MicrophoneAccess microphone_access;
  MicrophoneLevelMeter microphone_level_meter( audio_device_controller, microphone_access ); // the Microphone page's bar
  RingController ring_controller( core_client );
  ring_controller.setMicrophoneAccess( &microphone_access );
  ring_controller.setAudioDevices( &audio_device_controller ); // no microphone listed: no call made here, none rung here
  ring_controller.setRingTone( &ring_tone );
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS ) && ( defined( Q_OS_LINUX ) || defined( Q_OS_WIN ) )
  ring_controller.setQuietProbe( &quiet_probe ); // do-not-disturb holds the ring as it holds the beep
#endif
#if defined( Q_OS_WIN )
  ring_controller.setForegroundProbe( &foreground_probe ); // another program in front: the ring window too
#endif
  QObject::connect( &ring_controller, &RingController::ringStarted, &notification_controller, &NotificationController::notifyRing );
  QObject::connect( &ring_controller, &RingController::ringEnded, &notification_controller, &NotificationController::withdrawRing );
  // Not active -- another program in front, minimized, in the tray --, a computer shows the ring window.
  QObject::connect( &notification_controller, &NotificationController::windowActiveChanged, &ring_controller,
                    [ &ring_controller, &notification_controller ]() { ring_controller.setWindowActive( notification_controller.isWindowActive() ); } );
  ring_controller.setWindowActive( notification_controller.isWindowActive() );
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  // Windows counts a full-screen program as quiet; an X11 desktop does not, and would keep the bar below over it.
  const X11FullScreenProbe full_screen_probe;
#endif
  // "A bar for new messages": by the clock, while some wait and BeeBEEP is not in front. Where a ring's window may stand, it may.
  NewMessagesBarController new_messages_bar( core_client, notification_controller, RingController::ringWindowSupportedOn( QGuiApplication::platformName() ) );
  const auto follow_ring_window = [ &new_messages_bar, &ring_controller ]() { new_messages_bar.setRingWindowShown( ring_controller.ringWindowShown() ); };
  QObject::connect( &ring_controller, &RingController::presentationChanged, &new_messages_bar, follow_ring_window );
  QObject::connect( &ring_controller, &RingController::ringingChanged, &new_messages_bar, follow_ring_window );
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  new_messages_bar.setTrayGeometry( [ &system_tray_controller ]() { return system_tray_controller.iconGeometry(); } );
#if defined( Q_OS_LINUX ) || defined( Q_OS_WIN )
  new_messages_bar.setQuietProbe( &quiet_probe );
#endif
#if defined( Q_OS_LINUX )
  new_messages_bar.setFullScreenProbe( [ &full_screen_probe ]() { return full_screen_probe.isFullScreenInFront(); } );
#endif
#endif
  // Its session running here: the bar on top, Mute and Hang up.
  LiveSessionBar live_session_bar( core_client );
  // While this side shares its screen: the bar on every page, with Stop.
  ScreenSharingBar screen_sharing_bar( core_client );
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // The tray's tooltip: the share first -- the window may be hidden in the
  // tray, and the screen is still seen --, then a program on the console.
  // What waits, outside the window: the system's badge (the Dock, the taskbar, a Linux launcher that reads
  // Unity's LauncherEntry) and the tray icon, from the Chats tab's number and BeeBEEP's own notice.
  // **Deliberately not the menu bar's icon on a Mac**: the system draws it in one colour, and every Mac
  // messenger puts the count on the Dock.
  AppBadge app_badge( []( int count ) { qGuiApp->setBadgeNumber( count ); },
#if defined( Q_OS_MACOS )
                      AppBadge::TraySink() );
#else
                      [ &system_tray_controller ]( int count, bool attention ) { system_tray_controller.setBadge( count, attention ); } );
#endif
  QObject::connect( &chat_list_model, &ChatListModel::totalUnreadCountChanged, &app_badge,
                    [ &app_badge, &chat_list_model ]() { app_badge.setUnreadCount( chat_list_model.totalUnreadCount() ); } );
  QObject::connect( &notification_controller, &NotificationController::appAttentionChanged, &app_badge,
                    [ &app_badge, &notification_controller ]() { app_badge.setAttention( notification_controller.hasAppAttention() ); } );
  app_badge.setUnreadCount( chat_list_model.totalUnreadCount() );
  const auto update_tray_tooltip = [ &console_controller, &screen_sharing_bar, &system_tray_controller, &app_badge ]() {
    QStringList lines{ screen_sharing_bar.text(), app_badge.toolTipLine(), console_controller.bannerText() };
    lines.removeAll( QString() );
    system_tray_controller.setToolTipLine( lines.join( QLatin1Char( '\n' ) ) );
  };
  QObject::connect( &console_controller, &ConsoleController::bannerTextChanged, &system_tray_controller, update_tray_tooltip );
  QObject::connect( &screen_sharing_bar, &ScreenSharingBar::shareChanged, &system_tray_controller, update_tray_tooltip );
  QObject::connect( &app_badge, &AppBadge::toolTipLineChanged, &system_tray_controller, update_tray_tooltip );
  update_tray_tooltip();
#endif
  // "Run in the background" (Settings, Android only).
  RunInBackgroundSetting run_in_background( settings );
  // Whether the phone lets BeeBEEP show notifications, and whether it holds
  // BeeBEEP back to save battery (Android only): each asked once the profile
  // exists and BeeBEEP is in front -- the battery only while "Run in the
  // background" is on, after BeeBEEP's own sentence --, read again at each
  // return to it, from the question or from Android's settings. **One
  // system question at a time**: while the notifications' is on screen, the
  // battery's waits for the return.
#if defined( Q_OS_MACOS )
  NotificationPermission notification_permission( settings, apple_notification_center != nullptr );
  if( apple_notification_center )
  {
    AppleUserNotificationCenter* center = apple_notification_center.get();
    notification_permission.setSystem( [ center ]() { return MacUserNotifier::permissionStatus( center->authorization() ); },
                                       [ center ]() { center->requestAuthorization(); },
                                       [ center ]() { return center->openSystemSettings(); } );
  }
#else
  NotificationPermission notification_permission( settings );
#endif
  BatteryExemption battery_exemption( settings );
#if defined( Q_OS_MACOS )
  AppleUserNotificationCenter* const notification_center = apple_notification_center.get();
#else
  void* const notification_center = nullptr;
#endif
  const auto ask_once = [ &notification_permission, &battery_exemption, &run_in_background, &app_controller, notification_center ]()
  {
    if( !app_controller.localProfileConfigured() || QGuiApplication::applicationState() != Qt::ApplicationActive )
      return;
#if defined( Q_OS_MACOS )
    if( notification_center != nullptr && !MacUserNotifier::isRead( notification_center->authorization() ) )
      return; // macOS' answer not read yet: asked when it arrives (statusChanged())
#else
    Q_UNUSED( notification_center )
#endif
    if( notification_permission.askOnce() )
      return;
    if( run_in_background.isEnabled() )
      battery_exemption.askOnce();
  };
  QObject::connect( &app_controller, &AppController::localIdentityChanged, &notification_permission, ask_once );
  QObject::connect( &run_in_background, &RunInBackgroundSetting::enabledChanged, &battery_exemption, ask_once ); // turned on the first time
  QObject::connect( &application_state_watcher, &ApplicationStateWatcher::stateChanged, &notification_permission,
                    [ &notification_permission, &battery_exemption, ask_once, notification_center ]( Qt::ApplicationState state )
  {
    if( state != Qt::ApplicationActive )
      return;
#if defined( Q_OS_MACOS )
    if( notification_center != nullptr )
      notification_center->refresh(); // its answer comes back by statusChanged()
#else
    Q_UNUSED( notification_center )
#endif
    notification_permission.refresh();
    battery_exemption.refresh();
    ask_once();
  } );
  // Android resumes the activity before this runs: no change to Active comes for the first start.
  QMetaObject::invokeMethod( &notification_permission, ask_once, Qt::QueuedConnection );
#if defined( Q_OS_MACOS )
  // macOS' answer, read asynchronously: "refused" follows it, and the question waits for the first one.
  if( notification_center != nullptr )
  {
    QObject::connect( notification_center, &UserNotificationCenterInterface::statusChanged, &notification_permission, [ &notification_permission, ask_once ]()
    {
      notification_permission.refresh();
      ask_once();
    } );
  }
#endif
#if defined( Q_OS_ANDROID )
  // One foreground service keeps BeeBEEP alive and reachable while it is
  // not in front -- for "Run in the background", and for a session that
  // needs the microphone; the notification's Quit closes BeeBEEP, its Hang
  // up ends the session. The facts it decides on, from here.
  AndroidForegroundService foreground_service;
  // Its Hang up straight to Core's side, the GUI thread out of the way.
  foreground_service.setHangUpReceiver( &core_services, [ &core_services ]( const QUuid& session_id ) { core_services.endPluginSession( session_id ); } );
  SmartForegroundService smart_foreground_service( core_client, foreground_service );
  QObject::connect( &foreground_service, &AndroidForegroundService::quitRequested, app_actions.quit(), &AppAction::trigger );
  smart_foreground_service.setOnlineCount( user_list_model.onlineCount() );
  QObject::connect( &user_list_model, &UserListModel::onlineCountChanged, &smart_foreground_service,
                    [ &smart_foreground_service, &user_list_model ]() { smart_foreground_service.setOnlineCount( user_list_model.onlineCount() ); } );
  smart_foreground_service.setRunInBackground( run_in_background.isEnabled() );
  QObject::connect( &run_in_background, &RunInBackgroundSetting::enabledChanged, &smart_foreground_service,
                    [ &smart_foreground_service, &run_in_background ]() { smart_foreground_service.setRunInBackground( run_in_background.isEnabled() ); } );
  QObject::connect( &application_state_watcher, &ApplicationStateWatcher::stateChanged, &smart_foreground_service,
                    [ &smart_foreground_service ]( Qt::ApplicationState state ) { smart_foreground_service.setInFront( state == Qt::ApplicationActive ); } );
  smart_foreground_service.setInFront( QGuiApplication::applicationState() == Qt::ApplicationActive );
  // Nothing restarts BeeBEEP after its process dies: each start says how the
  // previous one ended, in the log and in network_stats.
  const QString previous_exit = AndroidExitReason::previous();
  qCDebug( lcApp ) << "BeeBEEP's previous process ended:" << qPrintable( previous_exit.isEmpty() ? QStringLiteral( "no record" ) : previous_exit );
  core_client.post( [ previous_exit ]( Core& core ) { core.setPreviousExitReason( previous_exit ); } );
  // While that service runs, an alarm wakes the phone every so often: Core
  // asks every link and dials whoever has none (Core::onBackgroundWake()).
  // Each wake straight to Core's side; set before the first alarm is armed.
  AndroidBackgroundWake background_wake;
  background_wake.setWakeReceiver( &core_services, [ &core_services ]() { core_services.onBackgroundWake(); } );
  core_client.ask<WakeConfig>( []( Core& core ) { return core.wakeConfig(); }, &background_wake,
                               [ &background_wake ]( WakeConfig wake_config ) { background_wake.configure( wake_config ); } );
  QObject::connect( core_services.core(), &Core::wakeConfigChanged, &background_wake, &AndroidBackgroundWake::configure );
  QObject::connect( core_services.core(), &Core::backgroundWakeSettled, &background_wake, &AndroidBackgroundWake::release );
  // The service is what keeps the heartbeat running in the background.
  QObject::connect( &smart_foreground_service, &SmartForegroundService::runningChanged, &background_heartbeat, &SmartBackgroundHeartbeat::setKeptAlive );
  background_heartbeat.setKeptAlive( smart_foreground_service.isRunning() );
#endif

  // voice_recorder_backend is what VoiceRecorder records through (never
  // exposed to QML itself, the same "backend behind an interface" shape the
  // Bluetooth transport uses) -- must outlive voice_recorder, constructed
  // just above it. BeeBEEP's own Opus recorder where the build chose it (a
  // desktop with the audio libraries); Qt Multimedia's recorder elsewhere.
#ifdef BEEBEEP_VOICE_NOTES_ON_OPUS
  // --synthetic-microphone (development builds, checked by the bootstrap): a
  // synthetic voice in place of the microphone, for a scripted window.
  OpusVoiceRecordingWorker::CaptureFactory capture_factory;
  OpusVoiceRecorderBackend::InputAvailability input_available;
  if( bootstrap.arguments().syntheticMicrophone )
  {
    qCWarning( lcApp ) << "BeeBEEP: --synthetic-microphone -- voice notes are recorded from a synthetic voice, not from a microphone";
    capture_factory = []( const QAudioDevice& ) -> std::unique_ptr<AudioCaptureBackendInterface> { return std::make_unique<SyntheticAudioSource>( 10, 250 ); };
    input_available = []() { return true; };
  }
  OpusVoiceRecorderBackend voice_recorder_backend( std::move( capture_factory ), std::move( input_available ) );
  voice_recorder_backend.setDeviceProvider( [ &audio_device_controller ]() { return audio_device_controller.microphoneDevice(); } );
#else
  if( bootstrap.arguments().syntheticMicrophone )
    qCWarning( lcApp ) << "BeeBEEP: --synthetic-microphone -- ignored: this build records through Qt Multimedia's recorder";
  QtMultimediaVoiceRecorderBackend voice_recorder_backend;
#endif
  // Each note's rate asked of Core when it starts: lower to a recipient over Bluetooth only.
  VoiceRecorder voice_recorder( voice_recorder_backend, settings,
    [ &core_client ]( VNumber chat_id, int configured_bitrate_bps, QObject* context, std::function<void( int )> then )
    { core_client.askVoiceNoteBitrate( chat_id, configured_bitrate_bps, context, std::move( then ) ); } );
  voice_recorder.setMicrophoneAccess( &microphone_access );
  // "Screenshot" in the composer's "+" (desktop only): BeeBEEP's windows
  // hidden, one screen grabbed, or another program's window grabbed by
  // itself; the dialog's choice of screen or window from its sources. A
  // picture not kept in Pictures is held in memory only, sent into the vault.
  QtScreenshotBackend screenshot_backend;
  ScreenshotTaker screenshot_taker( screenshot_backend, &settings );
  QStringList screenshot_rc_warnings;
  screenshot_taker.setAllowedByAdministrator( RcPolicy::screenshotsAllowed( bootstrap.rcFileInForce(), &screenshot_rc_warnings ) );
  for( const QString& warning : std::as_const( screenshot_rc_warnings ) )
    qCWarning( lcApp ) << qPrintable( LogText::ownPath( bootstrap.rcFileInForce() ) ) << ":" << qPrintable( warning );
  file_transfer_controller.setScreenshotTaker( &screenshot_taker );
  MiniAppImageController mini_app_image_controller( core_client, screenshot_taker ); // a picture made in a Mini App, for a chat's strip
  file_transfer_controller.setVoiceRecorder( &voice_recorder ); // the held notes it sends
  ScreenshotSourceModel screenshot_sources( screenshot_backend );
  ScreenCapturePermissionGate screen_capture_permission;
  // "Photos and videos" in the composer's "+", and an avatar's photo: the
  // system's gallery picker where there is one (iOS, Android); a copy an
  // earlier session left goes first.
#if defined( Q_OS_IOS )
  IosMediaPickerBackend media_picker_backend;
  MediaPicker media_picker( &media_picker_backend, MediaPicker::defaultFolder() );
#elif defined( Q_OS_ANDROID )
  AndroidMediaPickerBackend media_picker_backend;
  MediaPicker media_picker( &media_picker_backend, MediaPicker::defaultFolder() );
#else
  MediaPicker media_picker( nullptr, MediaPicker::defaultFolder() );
#endif
  media_picker.sweep();
  AvatarCropper avatar_cropper; // the avatar's crop, PNG bytes in memory
  // "Share..." on a file message: the system's share sheet where BeeBEEP has
  // an adapter for it (Android, iOS, macOS, Windows); elsewhere the action is not shown.
#if defined( Q_OS_ANDROID )
  AndroidSystemShare system_share_backend;
  SystemShare system_share( &system_share_backend );
#elif defined( Q_OS_IOS )
  IosSystemShare system_share_backend;
  SystemShare system_share( &system_share_backend );
#elif defined( Q_OS_MACOS )
  MacSystemShare system_share_backend;
  SystemShare system_share( &system_share_backend );
#elif defined( Q_OS_WIN )
  WindowsSystemShare system_share_backend;
  SystemShare system_share( &system_share_backend );
#else
  SystemShare system_share( nullptr );
#endif
  VoicePlaybackController voice_playback_controller( core_client, settings );
  voice_playback_controller.setDeviceProvider( [ &audio_device_controller ]() { return audio_device_controller.speakerDevice(); } );
  chat_archive_entry_model.setVoicePlayer( &voice_playback_controller ); // an archived voice message plays in the same player
  voice_playback_controller.setVoiceRecorder( &voice_recorder ); // and the composer's preview, from memory

  // ContactsScreen.qml/ChatsScreen.qml's own "Filter" fields -- separate
  // instances, each wrapping its own source model/role, never a shared one
  // (see PrefixFilterProxyModel.h's own comment on why filterRoleName is a
  // plain settable role name instead of two dedicated subclasses). Only
  // the two screens' own ListView.model bindings use these; every other
  // consumer of userListModel/chatListModel keeps using those directly,
  // unaffected -- a generic QSortFilterProxyModel forwards neither class's
  // own Q_INVOKABLEs (setContact(), createGroup(), ...).
  // Between the two, the Users list grouped by circle: a person under each
  // circle we share, kept together by the proxy's section role.
  // The people, then the groups we are a member of: the Users list's rows.
  UserGroupRowsModel user_group_rows_model( core_client, user_list_model );
  UserAndGroupListModel user_and_group_list_model( user_list_model, user_group_rows_model );
  UserCircleSectionModel user_circle_section_model( core_client, user_and_group_list_model, settings );
  RecipientListModel recipient_list_model( chat_list_model, user_list_model );
  QObject::connect( &legacy_import_controller, &LegacyImportController::groupUsersByCircleImported, &user_circle_section_model,
                    [ &user_circle_section_model ]() { user_circle_section_model.setGroupByCircle( true ); } );
  PrefixFilterProxyModel user_list_filter_model;
  user_list_filter_model.setSourceModel( &user_circle_section_model );
  user_list_filter_model.setFilterRoleName( QStringLiteral( "displayName" ) );
  user_list_filter_model.setAlsoFilterRoleName( QStringLiteral( "deviceName" ) );
  user_list_filter_model.setSectionRoleName( QStringLiteral( "circleSection" ) );
  // The list's order and pill: the person's last choice, or the administrator's start.
  UserListSorting user_list_sorting( settings, user_list_filter_model, RcPolicy::usersSortStart( bootstrap.rcFileInForce(), &users_rc_warnings ) );
  UserListFilter user_list_pill( settings, user_list_filter_model, RcPolicy::usersFilterStart( bootstrap.rcFileInForce(), &users_rc_warnings ) );
  user_circle_section_model.setGroupsFirst( user_list_sorting.isGroupsFirst() );
  QObject::connect( &user_list_sorting, &UserListSorting::groupsFirstChanged, &user_circle_section_model,
                    [ &user_circle_section_model, &user_list_sorting ]() { user_circle_section_model.setGroupsFirst( user_list_sorting.isGroupsFirst() ); } );
  UserSelection user_selection( user_list_model, user_list_filter_model, core_client );
  ListPhotosSetting list_photos( settings, RcPolicy::listPhotosShown( bootstrap.rcFileInForce(), &users_rc_warnings ) );
  for( const QString& warning : std::as_const( users_rc_warnings ) )
    qCWarning( lcApp ) << qPrintable( LogText::ownPath( bootstrap.rcFileInForce() ) ) << ":" << qPrintable( warning );

  // The chats in the model's own order, a chat's move reaching the list as a move: its row is kept, not made again.
  RowFilterProxyModel chat_list_filter_model;
  chat_list_filter_model.setSourceModel( &chat_list_model );
  chat_list_filter_model.setFilterRoleName( QStringLiteral( "title" ) );
  chat_list_filter_model.setAsideRoleName( QStringLiteral( "isAside" ) ); // the archived chats, and BEEP while it has an icon in the side bar
  // The archived chats, for ArchiveListScreen.qml: the same rows, the same order.
  RowFilterProxyModel archived_chat_list_model;
  archived_chat_list_model.setSourceModel( &chat_list_model );
  archived_chat_list_model.setFilterRoleName( QStringLiteral( "title" ) );
  archived_chat_list_model.setRequiredRoleName( QStringLiteral( "isArchived" ) );
  // The people a BEEP reaches now, for the list BEEP's header opens: in the Users list's order.
  PrefixFilterProxyModel default_chat_reach_model;
  default_chat_reach_model.setSourceModel( &user_list_model );
  default_chat_reach_model.setRequiredRoleName( QStringLiteral( "inDefaultChatReach" ) );
  default_chat_reach_model.setSortRoleNames( UserListSorting::byReachRoleNames() );
  // Whom AddGroupMemberScreen.qml can invite: its pills set the required
  // role; the ones invited as they are first, then in the Users list's order.
  PrefixFilterProxyModel group_candidate_model;
  ChatWindowModels::prepareGroupCandidates( group_candidate_model, user_list_model );

  WindowGeometryController window_geometry_controller( settings );
  window_geometry_controller.setReadOnly( bootstrap.isDataFolderReadOnly() ); // the window's place is not written either
  if( bootstrap.arguments().resetWindows )
    window_geometry_controller.forgetSavedPlaces(); // before any window reads its own
  // A phone always one column; --form-factor, checked by the bootstrap, forces it.
  FormFactor form_factor;
  if( const std::optional<FormFactor::Kind> forced_kind = FormFactor::kindFromWord( bootstrap.arguments().formFactor ) )
    form_factor.setForcedKind( *forced_kind );
  ring_controller.setFormFactor( &form_factor ); // a phone's ring is a page over everything
  // A ring received between the network's start and here rings now, its tone, window and form factor set.
  ring_controller.catchUpWithTheStart();
  LanguageListModel language_list_model( settings, bootstrap.translationLoader() );

  // The session locked or away from the screen: every window put away,
  // nothing drawn until the return, and no new window opened meanwhile (the
  // main window's load included) -- the network, the deliveries and a
  // ring's sound go on. Only the session this process draws on (a test's
  // private X server follows none); elsewhere always active. Whichever
  // console runs then hears each change. Built before the engine: it outlives
  // what it holds for the return.
  std::unique_ptr<SessionActivityProbe> session_probe;
#if !defined( QT_NO_DEBUG )
  // The tests' start while locked (Debug builds): locked that long from now, then back.
  if( const int inactive_msecs = qEnvironmentVariableIntValue( "BEEBEEP_SESSION_INACTIVE_MSECS" ); inactive_msecs > 0 )
    session_probe = std::make_unique<PresetSessionProbe>( inactive_msecs );
#endif
  if( !session_probe )
  {
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
    session_probe = std::make_unique<FreedesktopSessionProbe>( QDBusConnection::systemBus(), QDBusConnection::sessionBus(), QGuiApplication::platformName(), qEnvironmentVariable( "DISPLAY" ) );
#else
    session_probe = std::make_unique<AlwaysActiveSessionProbe>();
#endif
  }
  SessionActivityWatcher session_activity_watcher( *session_probe, SessionActivityWatcher::windowsOn( QGuiApplication::platformName() ) );
  const auto follow_session = [ &new_messages_bar, &notification_controller, &session_activity_watcher ]()
  {
    new_messages_bar.setSessionActive( session_activity_watcher.isSessionActive() );
    notification_controller.setSessionActive( session_activity_watcher.isSessionActive() );
  };
  QObject::connect( &session_activity_watcher, &SessionActivityWatcher::sessionActiveChanged, &new_messages_bar, follow_session );
  follow_session();
  QObject::connect( &session_activity_watcher, &SessionActivityWatcher::sessionActivityChanged, &core_services, &CoreServices::reportSessionActivity );

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // Away: this computer left alone -- no input for Core's minutes, the
  // screen locked, the session away from the screen. Never on a phone:
  // backgrounding is its normal state.
  std::unique_ptr<InputIdleProbe> input_idle_probe;
#if defined( Q_OS_WIN )
  input_idle_probe = std::make_unique<WindowsInputIdleProbe>();
#elif defined( Q_OS_LINUX )
  // GNOME's Mutter tells when the person left the computer alone; elsewhere (KDE Plasma, XFCE) the probe says so
  // once and only the lock says Away.
  input_idle_probe = std::make_unique<MutterInputIdleProbe>( QDBusConnection::sessionBus() );
#elif defined( Q_OS_MACOS )
  input_idle_probe = std::make_unique<MacInputIdleProbe>();
#endif
  if( !input_idle_probe )
    input_idle_probe = std::make_unique<NoInputIdleProbe>();
  IdleWatcher idle_watcher( *input_idle_probe );
  QObject::connect( &session_activity_watcher, &SessionActivityWatcher::sessionActivityChanged, &idle_watcher,
                    [ &idle_watcher ]( bool active, const QString& ) { idle_watcher.setSessionActive( active ); } );
  QObject::connect( &application_state_watcher, &ApplicationStateWatcher::stateChanged, &idle_watcher,
                    [ &idle_watcher ]( Qt::ApplicationState state ) { idle_watcher.setApplicationActive( state == Qt::ApplicationActive ); } );
  QObject::connect( &core_client, &CoreClient::awayAfterMinutesChanged, &idle_watcher,
                    [ &idle_watcher, &core_client ]() { idle_watcher.setAwayAfterMinutes( core_client.state().settings().awayAfterMinutes() ); } );
  QObject::connect( &idle_watcher, &IdleWatcher::idleChanged, &core_client, &CoreClient::setOwnIdle );
  idle_watcher.setSessionActive( session_activity_watcher.isSessionActive() );
  idle_watcher.setAwayAfterMinutes( core_client.state().settings().awayAfterMinutes() );
#endif

#if defined( Q_OS_IOS )
  IosKeyboardFrame ios_keyboard_frame; // before the engine: its bindings read it until they go
#endif
  // A notice over a Mini App's native page; before the engine, as above.
#if defined( Q_OS_ANDROID )
  AndroidSystemBanner system_banner;
#elif defined( Q_OS_IOS )
  IosSystemBanner system_banner;
#else
  SystemBanner system_banner;
#endif
  QmlRemoteRefusingAccessManagerFactory qml_network_factory; // before the engine: it must outlive it
  QQmlApplicationEngine qml_engine;
  // Nothing of ours loads from a network through QML: a request is markup that slipped into a text, refused.
  qml_engine.setNetworkAccessManagerFactory( &qml_network_factory );
  qml_engine.addImageProvider( QStringLiteral( "useravatar" ), new UserAvatarImageProvider( core_client ) );
  qml_engine.addImageProvider( QStringLiteral( "miniapp" ), new MiniAppIconProvider( core_client ) );
  qml_engine.addImageProvider( QStringLiteral( "catalogueicon" ), new CatalogueIconProvider( catalogue_controller ) );
  qml_engine.addImageProvider( QStringLiteral( "miniappshot" ), new MiniAppScreenshotProvider( core_client ) );
#if defined( Q_OS_IOS ) || defined( Q_OS_MACOS )
  // The engine owns the provider; the provider owns the renderer.
  qml_engine.addImageProvider( QStringLiteral( "icon" ), new IconImageProvider( std::make_unique<AppleSymbolRenderer>() ) );
#else
  qml_engine.addImageProvider( QStringLiteral( "icon" ), new IconImageProvider() );
#endif
  qml_engine.addImageProvider( QStringLiteral( "archive" ), new ChatArchiveImageProvider( chat_archive_image_cache ) );
  qml_engine.addImageProvider( QStringLiteral( "attachment" ), new AttachmentImageProvider( attachment_thumbnail_cache ) );
  qml_engine.addImageProvider( QStringLiteral( "staged" ), new ScreenshotHeldImageProvider( screenshot_taker ) );
  qml_engine.addImageProvider( QStringLiteral( "localpicture" ), new LocalPictureImageProvider() ); // a file of this device: QML never decodes one itself
  qml_engine.addImageProvider( QStringLiteral( "vault" ), new VaultImageProvider( core_client ) );

  // Loads assets/themes/beebeep-custom-theme.qml -- the copy mirrored next
  // to this executable by CMakeLists.txt when present (on macOS the one a
  // user put in the data folder's themes/), the compiled-in
  // qrc:/themes/ copy otherwise (always, on Android/iOS) -- publishes it
  // as the "theme" context property every screen reads colors/sizes from,
  // and drives its light/dark flag from the persisted Appearance
  // preference. Before any context property below is set and before
  // qml_engine.load() runs.
  theme_controller.publishTo( qml_engine );
  TextMenuPalette text_menu_palette;
  QObject::connect( &theme_controller, &ThemeController::darkChanged, &text_menu_palette, &TextMenuPalette::scheduleRefresh );

  qml_engine.rootContext()->setContextProperty( "windowGeometryController", &window_geometry_controller );
  qml_engine.rootContext()->setContextProperty( "formFactor", &form_factor );
  qml_engine.rootContext()->setContextProperty( "sessionActivity", &session_activity_watcher );
  qml_engine.rootContext()->setContextProperty( "consoleGuiController", &console_gui_controller );
  qml_engine.rootContext()->setContextProperty( "thirdPartyComponents", third_party_components );
  qml_engine.rootContext()->setContextProperty( "themeController", &theme_controller );
  qml_engine.rootContext()->setContextProperty( "languageListModel", &language_list_model );
  qml_engine.rootContext()->setContextProperty( "appController", &app_controller );
  qml_engine.rootContext()->setContextProperty( "legacyImportController", &legacy_import_controller );
  qml_engine.rootContext()->setContextProperty( "notificationController", &notification_controller );
  qml_engine.rootContext()->setContextProperty( "e2eIdentityController", &e2e_identity_controller );
  qml_engine.rootContext()->setContextProperty( "firstKeyReviewController", &first_key_review_controller );
  qml_engine.rootContext()->setContextProperty( "networkController", &network_controller );
  qml_engine.rootContext()->setContextProperty( "startAtLogin", &start_at_login );
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  qml_engine.rootContext()->setContextProperty( "systemTrayController", &system_tray_controller );
  qml_engine.rootContext()->setContextProperty( "windowHider", &window_hider );
  qml_engine.rootContext()->setContextProperty( "closeActionSetting", &close_action_setting );
  qml_engine.rootContext()->setContextProperty( "startWindowSetting", &start_window_setting );
  ChatWindowLayout chat_window_layout( window_geometry_controller, chat_windows_setting );
  // After the engine, whose context the windows' own sit under: gone before it.
  ChatWindows chat_windows( ChatWindowServices{ core_client, *qml_engine.rootContext(), chat_list_model, user_list_model, emoji_controller, attachment_thumbnail_cache,
                                                chat_archive_image_cache, voice_playback_controller, chat_window_layout },
                            chat_windows_setting, QUrl( QStringLiteral( "qrc:/qt/qml/BeeBEEP/src/qml/components/ChatWindow.qml" ) ) );
  QObject::connect( &chat_windows, &ChatWindows::activeChanged, &notification_controller, [ &chat_windows, &notification_controller ]()
  {
    notification_controller.setChatWindowActive( chat_windows.isActive() );
  } );
  // Guarded: the windows go before the controller.
  notification_controller.setChatWindowFinder( [ windows = QPointer<ChatWindows>( &chat_windows ) ]( VNumber chat_id ) -> QWindow*
  {
    return windows && windows->isOpen( chat_id ) ? windows->window( chat_id ) : nullptr;
  } );
  QObject::connect( &notification_controller, &NotificationController::chatWindowAlertRequested, &chat_windows, []( QWindow* window ) { window->alert( 0 ); } ); // until it is activated, as the main one
  QObject::connect( &notification_controller, &NotificationController::windowAlertEnded, &chat_windows, [ &qml_engine ]( QWindow* window )
  {
    if( window )
    {
      WindowAlerts::end( window );
      return;
    }
    for( QObject* root_object : qml_engine.rootObjects() ) // Main.qml's, which alerts itself
      WindowAlerts::end( qobject_cast<QWindow*>( root_object ) );
  } );
  qml_engine.rootContext()->setContextProperty( "chatWindowsSetting", &chat_windows_setting );
  qml_engine.rootContext()->setContextProperty( "chatWindows", &chat_windows );
  qml_engine.rootContext()->setContextProperty( "trayHideNotice", &tray_hide_notice );
#else
  // A phone and a tablet show one window: the name is there, and says none.
  qml_engine.rootContext()->setContextProperty( "chatWindowsSetting", static_cast<QObject*>( nullptr ) );
  qml_engine.rootContext()->setContextProperty( "chatWindows", static_cast<QObject*>( nullptr ) );
#endif
  qml_engine.rootContext()->setContextProperty( "userListModel", &user_list_model );
  qml_engine.rootContext()->setContextProperty( "chatListModel", &chat_list_model );
  qml_engine.rootContext()->setContextProperty( "userListFilterModel", &user_list_filter_model );
  qml_engine.rootContext()->setContextProperty( "userListSorting", &user_list_sorting );
  qml_engine.rootContext()->setContextProperty( "userListLayout", &user_list_layout );
  qml_engine.rootContext()->setContextProperty( "sideBar", &side_bar );
  qml_engine.rootContext()->setContextProperty( "userListPill", &user_list_pill );
  qml_engine.rootContext()->setContextProperty( "userSelection", &user_selection );
  qml_engine.rootContext()->setContextProperty( "listPhotos", &list_photos );
  qml_engine.rootContext()->setContextProperty( "listSearch", &list_search );
  qml_engine.rootContext()->setContextProperty( "userCircleSections", &user_circle_section_model );
  qml_engine.rootContext()->setContextProperty( "chatListFilterModel", &chat_list_filter_model );
  qml_engine.rootContext()->setContextProperty( "recipientListModel", &recipient_list_model );
  qml_engine.rootContext()->setContextProperty( "archivedChatListModel", &archived_chat_list_model );
  qml_engine.rootContext()->setContextProperty( "defaultChatReachModel", &default_chat_reach_model );
  qml_engine.rootContext()->setContextProperty( "groupCandidateModel", &group_candidate_model );
  qml_engine.rootContext()->setContextProperty( "chatMessageListModel", &chat_message_list_model );
  qml_engine.rootContext()->setContextProperty( "presetMessageListModel", &preset_message_list_model );
  qml_engine.rootContext()->setContextProperty( "fileTransferController", &file_transfer_controller );
  qml_engine.rootContext()->setContextProperty( "fileTransferListModel", &file_transfer_list_model );
  qml_engine.rootContext()->setContextProperty( "chatArchiveListModel", &chat_archive_list_model );
  qml_engine.rootContext()->setContextProperty( "chatArchiveEntryModel", &chat_archive_entry_model );
  ArchivePictures archive_pictures( qml_engine ); // the only pictures an archived chat's markup may show
  qml_engine.rootContext()->setContextProperty( "archivePictures", &archive_pictures );
  qml_engine.rootContext()->setContextProperty( "clipboardController", &clipboard_controller );
  qml_engine.rootContext()->setContextProperty( "attachmentOpener", &attachment_opener );
  qml_engine.rootContext()->setContextProperty( "codeViewer", &code_viewer );
  qml_engine.rootContext()->setContextProperty( "consoleController", &console_controller );
  qml_engine.rootContext()->setContextProperty( "manualConnectController", &manual_connect_controller );
  qml_engine.rootContext()->setContextProperty( "addedAddressesController", &added_addresses_controller );
  qml_engine.rootContext()->setContextProperty( "connectionTestController", &connection_test_controller );
  qml_engine.rootContext()->setContextProperty( "circlesController", &circles_controller );
  qml_engine.rootContext()->setContextProperty( "keepMessagesController", &keep_messages_controller );
  qml_engine.rootContext()->setContextProperty( "officeController", &office_controller );
  qml_engine.rootContext()->setContextProperty( "supportController", &support_controller );
  qml_engine.rootContext()->setContextProperty( "backupController", &backup_controller );
  qml_engine.rootContext()->setContextProperty( "backupRestoreStarter", &backup_restore_starter );
  qml_engine.rootContext()->setContextProperty( "backupRestoreController", &backup_restore_controller );
  qml_engine.rootContext()->setContextProperty( "crashReportController", &crash_report_controller );
  qml_engine.rootContext()->setContextProperty( "firstContactController", &first_contact_controller );
  qml_engine.rootContext()->setContextProperty( "searchBannerController", &search_banner_controller );
  qml_engine.rootContext()->setContextProperty( "pluginController", &plugin_controller );
  qml_engine.rootContext()->setContextProperty( "miniAppImages", &mini_app_image_controller );
  qml_engine.rootContext()->setContextProperty( "catalogueController", &catalogue_controller );
  qml_engine.rootContext()->setContextProperty( "miniAppView", &mini_app_view_controller );
  qml_engine.rootContext()->setContextProperty( "systemBanner", &system_banner );
  qml_engine.rootContext()->setContextProperty( "pluginActionsModel", &plugin_actions_model );
  qml_engine.rootContext()->setContextProperty( "ringController", &ring_controller );
  qml_engine.rootContext()->setContextProperty( "newMessagesBar", &new_messages_bar );
  qml_engine.rootContext()->setContextProperty( "liveSessionBar", &live_session_bar );
  qml_engine.rootContext()->setContextProperty( "screenSharingBar", &screen_sharing_bar );
  qml_engine.rootContext()->setContextProperty( "appActions", &app_actions );
  qml_engine.rootContext()->setContextProperty( "shortcutSettings", &shortcut_settings );
  // The tip gives way to whatever is on top of the window, and comes back with the room.
  QObject::connect( &top_bars, &SmartTopBars::changed, &tip_controller, [ &top_bars, &tip_controller ]() { tip_controller.setRoom( top_bars.roomForTip() ); } );
  qml_engine.rootContext()->setContextProperty( "tipController", &tip_controller );
  qml_engine.rootContext()->setContextProperty( "topBars", &top_bars );
  qml_engine.rootContext()->setContextProperty( "emojiController", &emoji_controller );
  qml_engine.rootContext()->setContextProperty( "voiceRecorder", &voice_recorder );
  qml_engine.rootContext()->setContextProperty( "microphoneAccess", &microphone_access );
  qml_engine.rootContext()->setContextProperty( "audioDevices", &audio_device_controller );
  qml_engine.rootContext()->setContextProperty( "microphoneLevelMeter", &microphone_level_meter );
  qml_engine.rootContext()->setContextProperty( "screenshotTaker", &screenshot_taker );
  qml_engine.rootContext()->setContextProperty( "runInBackground", &run_in_background );
  qml_engine.rootContext()->setContextProperty( "notificationPermission", &notification_permission );
  qml_engine.rootContext()->setContextProperty( "batteryExemption", &battery_exemption );
  qml_engine.rootContext()->setContextProperty( "legacyPeersNotice", &legacy_peers_notice );
  qml_engine.rootContext()->setContextProperty( "dataFolderPrivacyNotice", &data_folder_privacy_notice );
  qml_engine.rootContext()->setContextProperty( "keyringAbsentNotice", &keyring_absent_notice );
  qml_engine.rootContext()->setContextProperty( "betaNotice", &beta_notice );
  qml_engine.rootContext()->setContextProperty( "firewallNotice", &firewall_notice );
  qml_engine.rootContext()->setContextProperty( "legacyRcNotice", &legacy_rc_notice );
  qml_engine.rootContext()->setContextProperty( "mediaPicker", &media_picker );
#if defined( Q_OS_IOS )
  qml_engine.rootContext()->setContextProperty( "iosKeyboardFrame", &ios_keyboard_frame );
#endif
  qml_engine.rootContext()->setContextProperty( "systemShare", &system_share );
  qml_engine.rootContext()->setContextProperty( "avatarCropper", &avatar_cropper );
  qml_engine.rootContext()->setContextProperty( "screenshotSources", &screenshot_sources );
  qml_engine.rootContext()->setContextProperty( "screenCapturePermission", &screen_capture_permission );
  qml_engine.rootContext()->setContextProperty( "voicePlaybackController", &voice_playback_controller );

  const QUrl url( QStringLiteral( "qrc:/qt/qml/BeeBEEP/src/qml/Main.qml" ) );
  QObject::connect(
    &qml_engine,
    &QQmlApplicationEngine::objectCreated,
    &app,
    [url]( QObject* obj, const QUrl &obj_url )
    {
      if( !obj && url == obj_url )
      {
        qCCritical( lcApp ) << "BeeBEEP failed to load main QML interface";
        QCoreApplication::exit( -1 );
      }
    },
    Qt::QueuedConnection
  );

  // A start while the session is locked: no window until the return (its
  // first one would wait on the display); Core runs meanwhile.
  session_activity_watcher.whenActive( &qml_engine, [ &qml_engine, url
#if defined( Q_OS_WIN )
                                                     , &window_alert
#endif
                                                   ]()
  {
    const MainThreadStage stage( "loading the main window" ); // its first GL and window-system requests
    qml_engine.load( url );
    for( QObject* root_object : qml_engine.rootObjects() )
    {
      if( auto* window = qobject_cast<QQuickWindow*>( root_object ) )
        WindowDrawing::logGraphicsOf( *window );
    }
#if defined( Q_OS_WIN )
    // The window whose taskbar button the system's own flash takes: Main.qml's.
    for( QObject* root_object : qml_engine.rootObjects() )
    {
      if( auto* window = qobject_cast<QWindow*>( root_object ) )
        window_alert.setWindow( window );
    }
#endif
  } );

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  // A new message with "Bring BeeBEEP to the front" on: in sight, the keyboard left where it is. At the return when the session is locked.
  QObject::connect( &notification_controller, &NotificationController::windowShowRequested, &qml_engine, [ &qml_engine, &session_activity_watcher, &chat_windows ]( VNumber chat_id )
  {
    session_activity_watcher.whenActive( &qml_engine, [ &qml_engine, chat_id, chats = QPointer<ChatWindows>( &chat_windows ) ]()
    {
      if( chats && chats->isOpen( chat_id ) )
      {
        WindowShower::showWithoutFocus( chats->window( chat_id ) ); // the window the message is in
        return;
      }
      for( QObject* root_object : qml_engine.rootObjects() )
        WindowShower::showWithoutFocus( qobject_cast<QWindow*>( root_object ) );
    } );
  } );

  // Raises Main.qml's own top-level Window when a later, duplicate launch
  // attempt's SingleInstanceGuard::tryAcquire() probes this instance (see
  // that class's own doc comment) -- kept here, in the composition root,
  // rather than adding a QML-facing signal elsewhere:
  // SingleInstanceGuard itself has no QML/UI-layer awareness, and this is
  // the one place that already has both it and qml_engine.rootObjects().
  QObject::connect( &bootstrap.singleInstanceGuard(), &SingleInstanceGuard::windowResetRequested, &window_geometry_controller, &WindowGeometryController::resetWindows );
  QObject::connect( &bootstrap.singleInstanceGuard(), &SingleInstanceGuard::anotherInstanceLaunched, &qml_engine, [ &qml_engine, &session_activity_watcher, &chat_windows ]()
  {
    raiseMainWindow( qml_engine, session_activity_watcher, &chat_windows );
  } );

  // Show (the tray's menu, or a left-click on its icon -- both
  // AppActions::show()) and a clicked notification all mean
  // "bring the real window to the front". NotificationController itself
  // relays clicked() as its own chatOpenRequested() (wired in its
  // constructor via setDesktopNotifier()) for Shell.qml to actually
  // navigate to -- these connections only handle the window-raising half.
  // The tray's Quit is AppActions::quit(), connected once above.
  QObject::connect( app_actions.show(), &AppAction::triggered, &qml_engine, [ &qml_engine, &session_activity_watcher, &chat_windows ]()
  {
    raiseMainWindow( qml_engine, session_activity_watcher, &chat_windows );
  } );
  // An answer from the ring window: the call and what is said about it are in the main window.
  QObject::connect( &ring_controller, &RingController::mainWindowRequested, &qml_engine, [ &qml_engine, &session_activity_watcher ]()
  {
    raiseMainWindow( qml_engine, session_activity_watcher );
  } );
  // The new messages' bar clicked: the main window, unless the chat has its own, which the Shell brings forward.
  QObject::connect( &notification_controller, &NotificationController::mainWindowRequested, &qml_engine, [ &qml_engine, &session_activity_watcher, &chat_windows ]( VNumber chat_id )
  {
    if( !chat_windows.isOpen( chat_id ) && !chat_windows.opensApart( chat_id ) )
      raiseMainWindow( qml_engine, session_activity_watcher );
  } );
  // A chat's own window gives it back, or asks for what only the main one shows.
  QObject::connect( &chat_windows, &ChatWindows::mainWindowRequested, &qml_engine, [ &qml_engine, &session_activity_watcher ]()
  {
    raiseMainWindow( qml_engine, session_activity_watcher );
  } );
#if defined( Q_OS_MACOS )
  const MacSpaceWatcher space_watcher;
  chat_windows.setFullScreenIsASpace( true );
  QObject::connect( &space_watcher, &MacSpaceWatcher::activeSpaceChanged, &chat_windows, &ChatWindows::onActiveSpaceChanged );
#endif
  QObject::connect( &window_geometry_controller, &WindowGeometryController::windowsReset, &chat_windows, &ChatWindows::resetLayout );
  // A notification's click: the main window, unless the chat has its own or opens in one, which the Shell brings forward.
  const auto raise_for_chat = [ &qml_engine, &session_activity_watcher, &chat_windows ]( VNumber chat_id, const QUuid& )
  {
    if( !chat_windows.isOpen( chat_id ) && !chat_windows.opensApart( chat_id ) )
      raiseMainWindow( qml_engine, session_activity_watcher );
  };
  QObject::connect( app_actions.hide(), &AppAction::triggered, &qml_engine, [ &qml_engine, &window_hider, &chat_windows ]()
  {
    chat_windows.putAway( [ &window_hider ]( QWindow* window ) { window_hider.hide( window ); } ); // first: the one in use is remembered
    hideMainWindow( qml_engine, window_hider );
  } );
  QObject::connect( app_actions.closeWindow(), &AppAction::triggered, &qml_engine, [ &qml_engine ]()
  {
    closeKeyWindow( qml_engine );
  } );
#if !defined( Q_OS_MACOS )
  // BeeBEEP left with notified messages unread: the taskbar asked again. Queued and checked again: from one of
  // BeeBEEP's own windows to another, the system may say "none" for a moment.
  // **Deliberately not on a Mac**: there the same request is a bounce of the Dock's icon that does not stop until the
  // return, and the icon keeps the number of what waits.
  QObject::connect( &application_state_watcher, &ApplicationStateWatcher::stateChanged, &notification_controller, [ &notification_controller ]()
  {
    if( QGuiApplication::applicationState() != Qt::ApplicationActive )
      notification_controller.remindOfUnread();
  }, Qt::QueuedConnection );
#endif
#if defined( Q_OS_MACOS )
  // A click on the Dock icon with every window put away, or a chat's own alone in sight: the tray's own Show (DockReopenWatcher), as every Mac app.
  DockReopenWatcher dock_reopen_watcher( app_actions.show(), [ &chat_windows ]() { return chat_windows.anyOtherShown( QGuiApplication::topLevelWindows() ); },
                                         QGuiApplication::applicationState() );
#endif
#if defined( Q_OS_LINUX )
  QObject::connect( &freedesktop_notifier, &DesktopNotifier::clicked, &qml_engine, raise_for_chat );
#elif defined( Q_OS_WIN )
  QObject::connect( &windows_toast_notifier, &DesktopNotifier::clicked, &qml_engine, raise_for_chat );
#endif
  QObject::connect( &system_tray_controller, &SystemTrayController::clicked, &qml_engine, raise_for_chat );
#if defined( Q_OS_MACOS )
  if( mac_user_notifier )
  {
    QObject::connect( mac_user_notifier.get(), &DesktopNotifier::clicked, &qml_engine, raise_for_chat );
  }
#endif
#endif

  const int exit_code = bootstrap.exec();
#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  qml_engine.rootContext()->setContextProperty( "chatWindows", static_cast<QObject*>( nullptr ) ); // gone before the main window, which still reads the name
#endif
  // The console outlives this function's locals: it must not reach the window's controller once gone.
  CoreThreadWait::runWithin( core_services, [ p_core_services ]() { p_core_services->setConsoleGui( nullptr, nullptr ); },
                             bootstrap.diagnosticsConfig().coreShutdownBudgetMsecs, "the console's GUI withdrawn" );
  return exit_code;
}

} // anonymous namespace

int main( int argc, char* argv[] )
{
  BrokenPipeSignal::ignore(); // before any log line: a standard error nobody reads any more must not end BeeBEEP
  const int exit_code = runBeeBEEP( argc, argv );

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  const std::optional<QStringList>& relaunch = relaunchAfterExit();
  const auto start_detached = []( const QString& program, const QStringList& arguments ) { return QProcess::startDetached( program, arguments ); };
#else
  const std::optional<QStringList> relaunch;
  const auto start_detached = []( const QString&, const QStringList& ) { return false; };
#endif
  ProcessEnd::finish( exit_code, relaunch, start_detached, []( int code ) { std::_Exit( code ); } );

#if defined( Q_OS_ANDROID )
  // **Deliberately _exit(), never a plain return, on Android**: returning
  // runs exit(), and Qt 6.12's QtActivityBase.onDestroy() calls
  // System.exit(0) too; either runs the static destructors while Android's
  // HWUI worker threads (hwuiTaskN) still run, and one of them locks a
  // libhwui mutex already destroyed -- SIGABRT on every close, a minimal Qt
  // Quick app included. A patch around Qt's defect, to drop once Qt stops
  // exiting from onDestroy(). Nothing is lost: runBeeBEEP() has already
  // destroyed everything of ours, and the log flushes each line as it is
  // written.
  ::_exit( exit_code );
#else
  return exit_code;
#endif
}
