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

import QtQuick
import QtQuick.Controls
import QtQuick.Window
import "components"
import "screens"

ThemedWindow
{
  id: main_window
  // On a computer's first start (no saved geometry) it opens at 340 x 580,
  // phone-shaped, where every case of the welcome fits with nothing to
  // scroll and room for another platform's fonts, or smaller where the screen is (WindowGeometryController::
  // centeredFrame()); from then on the person's own size is restored.
  // minimumWidth/minimumHeight both floor at the same 320 -- the smallest
  // realistic phone's short side, and the true short-side floor
  // regardless of orientation -- rather than minimumHeight alone being
  // raised to protect the portrait/bottom-TabBar layout from a square-ish
  // resize: that protection lives in Shell.qml's own usesRail (see its
  // own comment), which puts the tabs on the side rail the moment width
  // exceeds height -- the columns are isWide's, never two on a phone.
  // Resizing down to 320x320 exactly (width == height, not >) keeps the
  // bottom bar -- a corner of manual desktop resizing, not a real device
  // orientation, so left as is.
  readonly property size firstSize: Qt.size( 340, 580 )
  width: main_window.firstSize.width
  height: main_window.firstSize.height
  minimumWidth: 320
  minimumHeight: 320
  // **Deliberately hidden at first on a computer**: shown at its base 340 x
  // 580, the system would draw it empty for a moment, then move and resize
  // it once the saved geometry is restored below. Restored (or centred)
  // first, then shown: the window appears once, where and as large as it
  // was. A phone's window fills the screen and is shown at once.
  visible: main_window.isMobile
  // True exactly when the Loader below is showing Shell: there is a
  // confirmed local profile and no database recovery screen in the way.
  // Declared here, and read by that Loader in turn, so the gate lives in
  // one place instead of the title and the Loader drifting apart.
  readonly property bool shell_visible: appController.databaseOpenFailure === "" && !appController.identityUnavailable && appController.localProfileConfigured

  // Once there is a confirmed local profile the title names its owner --
  // "<display name> - BeeBEEP" -- which is what tells two instances
  // running on one desktop apart in the window list and the taskbar. It
  // follows a later rename from the profile screen for free:
  // localDisplayName notifies on localIdentityChanged, which
  // AppController emits on every local User update. The first-run and
  // database recovery screens keep the generic title instead, since
  // neither has a confirmed display name behind it yet -- as does the
  // (unreachable in practice) case of a configured profile with an empty
  // name, rather than a title starting with a stray separator.
  // Deliberately not a qsTr(): a name and an application name joined by a
  // separator has nothing in it to translate, and "%1 - %2" in a .ts file
  // gives a translator no words and every chance to break the
  // placeholders. The generic title below stays translatable -- it has
  // real words in it.
  title: main_window.shell_visible && appController.localDisplayName.length > 0
    ? appController.localDisplayName + " - " + Qt.application.name
    : qsTr( "%1 - P2P Messenger" ).arg( Qt.application.name )

  // The one, central place BeeBEEP's "background" theme color actually
  // applies -- every screen under Shell.qml's StackView is a plain Item
  // with no background of its own (ColumnLayout/ListView/etc. don't paint
  // one either), so this shows through everywhere nothing else explicitly
  // paints over it. Retheming every individual screen's own root Item
  // would be needless duplication for the exact same effect.
  color: theme.backgroundColor


  // A right-to-left translation (Arabic) mirrors the whole layout:
  // src/app/Main.cpp sets the application's direction from the installed
  // translation before this file loads, never from the system locale, and
  // every item below inherits the mirroring.
  LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
  LayoutMirroring.childrenInherit: true

  // One platform test for the whole file: geometry save/restore, hide to
  // tray and the edge-to-edge window below all split on it.
  readonly property bool isMobile: Qt.platform.os === "android" || Qt.platform.os === "ios"
  readonly property bool isMac: Qt.platform.os === "osx" || Qt.platform.os === "macos"

  // **Deliberately edge-to-edge on mobile, never FullScreen**: the window
  // draws behind the status bar, the Dynamic Island and the gesture/home
  // indicator area (Qt.ExpandedClientAreaHint), with the status bar still
  // visible, like any current messenger. Window.FullScreen hid the status
  // bar on iOS but left the header under the Dynamic Island, and on Android
  // the bottom TabBar ended up off-screen. On Android 16 Qt 6.12 only lays
  // the window out edge-to-edge for a target SDK of 35 or more: below that
  // the surface still starts under the status bar while the scene keeps the
  // full screen height, which is that same off-screen failure again whatever
  // this file asks for. The insets this exposes are not consumed here: each
  // component touching a screen edge reads its own SafeArea.margins and pads
  // its content while its background runs to the physical edge, since the
  // color at the edge differs per screen and a margin on the Loader would
  // leave a wrong-colored band.
  // The desktop keeps a plain window: on macOS the hint would turn the title
  // bar into a client-side one.
  flags: Qt.Window | ( main_window.isMobile ? Qt.ExpandedClientAreaHint : 0 )
  visibility: main_window.isMobile ? Window.AutomaticVisibility : Window.Hidden

  /** The chats' own windows while that is on, for the menu bar's Window menu; null otherwise. */
  readonly property var chatWindowsOn: chatWindows !== null && chatWindows.enabled ? chatWindows : null

  readonly property real keyboardInset: main_window.keyboardAvoider.inset

  // Keeps notificationController's own windowActive property in sync with
  // this top-level Window's real focus state, rather than every screen wiring
  // its own onActiveChanged handler.
  Binding
  {
    target: notificationController
    property: "windowActive"
    value: main_window.active && notificationController.applicationInFront
  }

  // A notification while this window is not active flashes the taskbar
  // button (bounces the Dock icon, sets the urgency hint) until the window
  // is activated: alert( 0 ) keeps it going till then. A phone has none.
  Connections
  {
    target: notificationController
    enabled: !main_window.isMobile
    function onWindowAlertRequested() { main_window.alert( 0 ) }
  }

  // What is on screen decides which appActions are enabled (AppActions'
  // own comment): Settings/About/Import open Shell screens, so they wait
  // for shell_visible; the import also for an old installation to exist.
  Binding
  {
    target: appActions
    property: "shellReady"
    value: main_window.shell_visible
  }

  Binding
  {
    target: appActions
    property: "legacyImportAvailable"
    value: legacyImportController.available
  }

  // ---------------------------------------------------------------------------
  // Restore Saved Geometry on Startup
  // ---------------------------------------------------------------------------
  // Placed by its frame, never through x/y (the client area's: the title bar
  // would end up above the screen), centered on the first run, then saved
  // whenever it moves or resizes.
  Component.onCompleted:
  {
    formFactor.watchWindow( main_window ) // the screen this window is on decides whether the device is a phone
    themeController.watchWindow( main_window ) // its width is the theme's windowClass, a tablet's sizes
    if( !main_window.isMobile )
    {
      Qt.callLater( main_window.placeAtStart );
    }
  }

  property bool placedAtStart: false

  // Once: at the geometry saved, then windowed as the start asks -- started at login it stays out of the way
  // (startAtLogin). **It waits for the start to be known**: on macOS the system says so only once launching
  // has finished, after this window's first queued call.
  function placeAtStart()
  {
    if( main_window.placedAtStart || !startAtLogin.startKnown )
      return;
    main_window.placedAtStart = true;
    if( !windowGeometryController.restoreWindowGeometry( main_window, "MainWindow" ) )
      windowGeometryController.centerWindow( main_window );
    windowGeometryController.restoreMaximized( main_window, "MainWindow" );
    const way = startAtLogin.windowAtStart( windowHider.isTrayAvailable(), !main_window.shell_visible, startWindowSetting.start )
    // As it is, never show() nor showMinimized(): they would drop the maximized state just given.
    if( way === "minimized" )
      windowHider.showMinimizedAsItWas( main_window );
    else if( way === "open" )
      windowHider.showAsItWas( main_window );
    windowGeometryController.watchWindow( main_window, "MainWindow" );
  }

  // Settings > General, "Reset BeeBEEP's window", or a later start with --reset-windows.
  Connections
  {
    target: windowGeometryController
    enabled: !main_window.isMobile && main_window.placedAtStart
    function onWindowsReset() { windowGeometryController.resetWindow( main_window, main_window.firstSize ) }
  }

  Connections
  {
    target: startAtLogin
    enabled: !main_window.isMobile && !main_window.placedAtStart
    function onStartKnownChanged() { main_window.placeAtStart() }
  }

  // ---------------------------------------------------------------------------
  // Save Geometry on Close and Movement
  // ---------------------------------------------------------------------------
  Connections
  {
    target: main_window

    function onClosing( close )
    {
      if( !main_window.isMobile )
      {
        windowGeometryController.saveWindowGeometry( main_window, "MainWindow" );

        // The window's own close button does what Settings > General says
        // (closeActionSetting: Minimize by default on Windows, HideInTray
        // elsewhere, always HideInTray on macOS, where the application stays
        // in the Dock); windowHider does it and logs it. The first time it
        // goes to the tray, the person is told BeeBEEP is still running
        // (trayHideNotice, once): by the system's notifications, or -- where
        // the system cannot show them -- by this window before it goes.
        // These context properties exist only on this same desktop-only
        // branch (Main.cpp), so it's safe to reference them here.
        // Minimize on a window already minimized goes to the tray (the taskbar's "Close window").
        const close_action = windowHider.actionFor( main_window, closeActionSetting.action );
        if( close_action !== "Quit" )
        {
          close.accepted = false;
          if( put_away_notice_dialog.opened )
            return;
          if( close_action === "HideInTray" && trayHideNotice.windowClosedAway( windowHider.isTrayAvailable() ) )
          {
            if( main_window.visibility === Window.Minimized )
              windowHider.showAsItWas( main_window ) // the notice is this window's: a minimized one would show it to nobody
            put_away_notice_dialog.heading = trayHideNotice.noticeTitle;
            put_away_notice_text.text = trayHideNotice.noticeText;
            put_away_notice_dialog.open();
            return;
          }
        }
        // With Quit this window closes and BeeBEEP ends, whatever else is open (a ring, a call, a game):
        // windowHider asks for it, no closed window ever does.
        windowHider.closeWindow( main_window, close_action );
      }
    }
  }

  // The menu bar (AppMenuBar.qml), **on macOS only**: there it is the
  // system's own bar at the top of the screen, where Quit and About are
  // expected; on Windows and Linux the window has none, as WhatsApp
  // Desktop -- every entry has a home in the tabs, the rail or Settings.
  // On every screen, first run and recovery included; what each entry may
  // do right now is appActions' business. None while taking screenshots
  // (--hide-menu-bar, the console's gui_set_menu_bar).
  Loader
  {
    id: menu_bar_loader
    active: main_window.isMac && !main_window.isMobile && !consoleGuiController.menuBarHidden
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    sourceComponent: AppMenuBar
    {
      showLegacyImport: legacyImportController.available
      plugins: pluginController.plugins
      chatWindows: main_window.chatWindowsOn
      mainWindow: main_window
    }
  }

  // The keys the bar's items would carry, where no bar does: Ctrl+Q,
  // Ctrl+F, the settings' key, the person's own.
  AppShortcuts
  {
    isMobile: main_window.isMobile
    menuBarShown: menu_bar_loader.active
  }

  // Four-way gate, checked in this order -- a Loader, not a hand-rolled
  // if/else Item swap, so only whichever one is actually showing ever
  // gets instantiated:
  // 0. a backup waiting for its password (BackupRestoreScreen.qml's own
  //    comment): nothing of the data folder is open, nothing else shows.
  // 1. databaseOpenFailure (DatabaseRecoveryScreen.qml's own comment) --
  //    checked first, since it can in principle be set even for an
  //    already-confirmed profile (the OS keyring losing the password
  //    later, not just at first run).
  // 2. identityUnavailable (IdentityUnavailableScreen.qml's own comment),
  //    the same keyring failing for the identity key alone.
  // 3. localProfileConfigured (see FirstRunScreen.qml's own comment).
  // 4. Shell, the normal case -- read through shell_visible above, which
  //    the window title shares, and which reduces to localProfileConfigured
  //    here since steps 1 and 2 already ruled the other two out.
  Loader
  {
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: menu_bar_loader.bottom
    anchors.bottom: parent.bottom
    anchors.bottomMargin: main_window.keyboardInset
    sourceComponent: appController.databaseOpenFailure === "restorePending" ? backup_restore_component
      : appController.databaseOpenFailure !== "" ? database_recovery_component
      : appController.identityUnavailable ? identity_unavailable_component
      : main_window.shell_visible ? shell_component : first_run_component
  }

  // The splash below covers the Shell on a cold start: what the Shell would
  // pop up over it meanwhile waits for it to be gone.
  Component { id: shell_component; Shell { covered: splash_screen.visible } }
  Component { id: first_run_component; FirstRunScreen {} }
  Component { id: database_recovery_component; DatabaseRecoveryScreen {} }
  Component { id: backup_restore_component; BackupRestoreScreen {} }
  Component { id: identity_unavailable_component; IdentityUnavailableScreen {} }

  // The first close to the tray, where the system cannot show the notice
  // (its notifications off for BeeBEEP, do-not-disturb, no service): the
  // window says it itself, with the same words, and goes once it is closed.
  ConfirmDialog
  {
    id: put_away_notice_dialog
    objectName: "putAwayNoticeDialog"
    kind: ConfirmDialog.Info
    anchors.centerIn: Overlay.overlay
    width: Math.min( main_window.width * 0.9, 360 )
    closePolicy: Popup.CloseOnEscape
    cancelText: qsTranslate( "AttachmentGoneDialog", "OK" )

    onClosed:
    {
      trayHideNotice.saidInWindow();
      windowHider.hide( main_window );
    }

    PlainLabel
    {
      id: put_away_notice_text
      objectName: "putAwayNoticeText"
      width: put_away_notice_dialog.availableWidth
      wrapMode: Text.WordWrap
    }
  }

  // Why a restore asked at this start restored nothing, or that the one
  // before was put back: said once, after the splash, and forgotten.
  ConfirmDialog
  {
    id: restore_notice_dialog
    objectName: "restoreNoticeDialog"
    kind: ConfirmDialog.Info
    anchors.centerIn: Overlay.overlay
    width: Math.min( main_window.width * 0.9, 360 )
    heading: qsTranslate( "BackupRestoreScreen", "Restore from a backup file" )
    closePolicy: Popup.CloseOnEscape
    cancelText: qsTranslate( "AttachmentGoneDialog", "OK" )
    readonly property bool due: backupRestoreController.startNotice !== "" && !splash_screen.visible
    onDueChanged: if( due ) open()
    Component.onCompleted: if( due ) open()
    onClosed: backupRestoreController.dismissStartNotice()

    PlainLabel
    {
      objectName: "restoreNoticeText"
      width: restore_notice_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: backupRestoreController.startNotice
    }
  }

  // A ring while this window is not active, on a computer: a small window
  // of its own at the screen's bottom right, created while it rings and
  // gone with it (RingWindow.qml). RingController decides when.
  Loader
  {
    id: ring_window_loader
    // Not while the session is locked (sessionActivity): at the return, only a ring still live opens it.
    active: main_window.shell_visible && ringController.ringWindowShown && sessionActivity.sessionActive
    sourceComponent: RingWindow
    {
      objectName: "ringWindow"
      mainWindow: main_window
      ring: ringController.ringing
      // An answer brings this window forward: the call runs here.
      onAnswered: ringController.answerFromRingWindow( true )
      onDeclined: ringController.answerFromRingWindow( false )
      onHeldChanged: ringController.holdRingWindow( held )
    }
  }

  // The small bar by the taskbar's clock, how many new messages wait
  // (NewMessagesBar.qml): an option of a computer. NewMessagesBarController
  // decides when; not while the session is locked, as every window.
  Loader
  {
    active: main_window.shell_visible && newMessagesBar.shown && sessionActivity.sessionActive
    sourceComponent: NewMessagesBar
    {
      objectName: "newMessagesBarWindow"
      count: newMessagesBar.count
      onOpened: newMessagesBar.open()
      onDismissed: newMessagesBar.dismiss()
    }
  }

  // The splash: the brand's moment on a cold start, painted over whatever the
  // Loader above builds underneath, then faded out. Not gated on a readiness
  // signal -- Main.cpp starts the database and network services *before*
  // this QML ever loads, so by the time the first frame is up the core is
  // already running; what the splash covers is the first screen laying
  // itself out, plus a deliberate beat so the brand registers (the same
  // short logo screen every mainstream messenger shows) -- 2s, long enough
  // to read the wordmark and the author credit, which the first-run screen
  // no longer repeats. Past that beat it stays only while it waits for the
  // first person on the network, and says so: SplashScreen.qml holds the
  // rule and its two times, this file only says what there is to wait for
  // -- a usable network, when the screen under it is the one with the
  // people on it. Once per process: Main.qml is instantiated exactly once,
  // so hiding to the tray and showing again never replays it.
  SplashScreen
  {
    id: splash_screen
    anchors.fill: parent
    z: 10
    searching: main_window.shell_visible && appController.isOnline
    onlineCount: main_window.shell_visible ? userListModel.onlineCount : 0
    opacity: splash_screen.up ? 1 : 0
    visible: opacity > 0

    Behavior on opacity { NumberAnimation { duration: 350 } }
  }

  // ---------------------------------------------------------------------------
  // SizeGrip (Resize handle)
  // ---------------------------------------------------------------------------
  Item
  {
    id: size_grip
    // Desktop only: Android/iOS don't implement startSystemResize(); tablet windows get the system's own handles.
    visible: !main_window.isMobile
    // The window frame does not mirror with the language: the grip stays
    // on the bottom-right corner it resizes, whatever the layout direction.
    LayoutMirroring.enabled: false
    width: 16
    height: 16
    anchors.right: parent.right
    anchors.bottom: parent.bottom

    Canvas
    {
      anchors.fill: parent
      onPaint:
      {
        var ctx = getContext( "2d" );
        ctx.strokeStyle = palette.buttonText;
        ctx.lineWidth = 1;
        ctx.globalAlpha = 0.5;

        ctx.beginPath();
        ctx.moveTo( width - 3, height - 11 );
        ctx.lineTo( width - 11, height - 3 );

        ctx.moveTo( width - 3, height - 7 );
        ctx.lineTo( width - 7, height - 3 );

        ctx.moveTo( width - 3, height - 3 );
        ctx.lineTo( width - 4, height - 3 );

        ctx.stroke();
      }
    }

    MouseArea
    {
      anchors.fill: parent
      hoverEnabled: true
      cursorShape: Qt.SizeFDiagCursor

      onPressed:
      {
        main_window.startSystemResize( Qt.BottomEdge | Qt.RightEdge );
      }
    }
  }
}
