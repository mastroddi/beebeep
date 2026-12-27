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
import QtQuick.Dialogs
import QtQuick.Layouts
import "../components"
import "../components/KeepMessagesText.js" as KeepMessagesText
import "../components/NameListText.js" as NameListText
import "../components/DateTimeFormat.js" as DateTimeFormat
import "../components/PresenceText.js" as PresenceText

// Pushed onto Shell.qml's StackView by ChatsScreen.qml/ContactsScreen.qml
// with chatId/chatTitle properties. Header + message list (see
// MessageBubble.qml) + a send input, all backed by the single
// Main.cpp-owned chatMessageListModel context property, retargeted to
// this screen's own chatId on load. sendMessage() itself needs no
// optimistic append here -- Core::sendChatMessage() already emits
// chatMessageAdded(), which flows back into the model the same way an
// incoming message would (see src/ui/ChatMessageListModel.h).
Item
{
  id: conversation_screen

  /** The composer keeps clear of the window's bottom edge itself, its ground under the system's bar (ScreenStack.ownsBottomEdge()). */
  readonly property bool ownsBottomEdge: true
  objectName: "conversationScreen"

  // Esc that nothing inside took (the composer's lists and edit, the search): the arrow's Back, while it shows -- as
  // Telegram's desktop leaves a chat. With no arrow, nothing, as before.
  Keys.onEscapePressed: function( event )
  {
    event.accepted = back_button.visible && conversation_screen.StackView.view !== null
    if( event.accepted )
      conversation_screen.StackView.view.back()
  }

  property var chatId: 0
  property string chatTitle: ""
  // Populated by whoever pushes this screen (ChatsScreen.qml/ContactsScreen.qml),
  // straight off ChatListModel/UserListModel's own colorHex/avatarVersion
  // roles -- the exact same pair AvatarImage.qml already expects everywhere
  // else (ChatListDelegate.qml/ContactDelegate.qml), reused here for the
  // header avatar rather than inventing a second lookup path. Then kept
  // current by refreshHeaderSubtitle(): a person's or a group's new name,
  // colour or picture shows in the open chat's header at once, as in the
  // lists -- never the one the chat was opened with.
  property string chatColorHex: ""
  property var chatAvatarVersion: 0

  /** What the composer of this same chat held in the other window, as it changes place (handOver()); null for a chat just opened. */
  property var composer: null
  /** The chat went to another window, all its composer held with it: nothing left here is the chat's. */
  property bool moved: false
  /** This is the chat's own window, not the main one. */
  readonly property bool inOwnWindow: StackView.view !== null && StackView.view.ownWindow === true
  /** Something waits here that leaving the chat would throw away: files, an edit, a voice message. */
  readonly property bool holdsMoreThanADraft: conversation_screen.stagedFiles.length > 0 || conversation_screen.editing
                                              || conversation_screen.recordingVoiceMessage || conversation_screen.voicePreviewReady

  // **Read means seen**: this chat is the one the person is looking at only
  // while it is the top screen of its column and the column is on screen
  // (ScreenStack.shown) -- not under Message info or Invite, not in a tab
  // left behind, where it stays alive and Active -- and while its window is
  // the active one, neither minimized nor hidden in the tray: another
  // program in front, BeeBEEP in the background on a phone, or the other
  // half of a split screen holding the focus is not looking at it either.
  // Only then are its messages marked read and its notifications held back;
  // a message arriving while it is not seen stays unread and notifies, and
  // is read once the chat is seen again. clearCurrentChatId() only clears
  // if chatId is still the current value -- see its own doc comment on the
  // fast chat-to-chat navigation race this guards against.
  readonly property bool seen: !conversation_screen.moved && StackView.status === StackView.Active && StackView.view !== null && StackView.view.shown
                               && Window.active && notificationController.applicationInFront
                               && Window.visibility !== Window.Minimized && Window.visibility !== Window.Hidden

  /** The chat list shows beside this chat (two columns): it says by itself what arrives in the others. */
  readonly property bool besideList: StackView.view !== null && StackView.view.besideList === true

  // NotificationController picks by it where a message of another chat is said.
  Binding
  {
    target: notificationController
    property: "chatListInSight"
    value: conversation_screen.besideList
    when: conversation_screen.seen
    restoreMode: Binding.RestoreNone
  }

  // The header's plugin buttons and the Play / Tools entries follow the
  // chat on screen -- on top of its stack, shown --, whether or not the
  // window has the focus: a header that lost its buttons each time another
  // program is clicked would flicker for nothing.
  readonly property bool onScreen: StackView.status === StackView.Active && StackView.view !== null && StackView.view.shown

  // The header on a window of one column -- a phone always, a computer's
  // window under the columns' breakpoint, Shell.qml's isWide by the same
  // rule: the mode buttons (a call) stay outside; the
  // bell, archive and the Play / Tools sub-menus go into "Chat options".
  readonly property bool headerCollapsed: Overlay.overlay ? formFactor.isPhone || Overlay.overlay.width < formFactor.wideBreakpoint : false

  // What lies under the message list -- the composer and its strips, the
  // safe area under them: a snackbar over a chat with no bottom bar (a
  // phone's, Shell.qml) stands above it, never over the field.
  readonly property real composerClearance: conversation_screen.height - ( message_list_view.y + message_list_view.height )

  // The header menus' look, as the context menu's: a card with its border, apart from the header in the dark too.
  component OptionsMenuCard: Rectangle
  {
    implicitWidth: 200
    radius: theme.cardRadius
    color: theme.surfaceColor
    border.color: theme.dividerColor
    border.width: 1
  }

  // A header menu on that card. **Deliberately no insets**: a style may give its Menu negative ones for a drop
  // shadow of its own (FluentWinUI3 does), which would draw this card, which has none, past the menu's edges.
  component HeaderMenu: Menu
  {
    padding: 4
    leftInset: 0
    topInset: 0
    rightInset: 0
    bottomInset: 0
    background: OptionsMenuCard {}
  }

  /**
   * A header menu's width: its widest entry's ("BeeChess · Correspondence", "Notifiche attivate"), never narrower than
   * its card, never wider than the window. **A Menu sizes itself from its background alone** -- the list of its entries
   * gives it no width -- so without this every entry past the card's 200 px is cut. Every entry counts, shown or not: a
   * closed menu's entries are all invisible, and the menu is as wide whichever of its entries a chat offers.
   */
  function headerMenuWidth( menu )
  {
    let widest = 0
    for( let i = 0; i < menu.count; ++i )
    {
      const entry = menu.itemAt( i )
      if( entry )
        widest = Math.max( widest, entry.implicitWidth )
    }
    const window_width = Overlay.overlay ? Overlay.overlay.width : menu.implicitWidth
    return Math.min( Math.max( menu.implicitWidth, widest + menu.leftPadding + menu.rightPadding ), window_width - 16 )
  }

  // This chat's mute and archive, read and changed in one place: the bell,
  // the archive button and the menu's entry all go through it.
  QtObject
  {
    id: chat_state

    /** Bumped by Core's chatMutedChanged() / chatArchivedChanged(), so the states stay plain bindings. */
    property int muteRevision: 0
    property int archiveRevision: 0
    readonly property bool muted: { chat_state.muteRevision; return appController.isChatMuted( conversation_screen.chatId ) }
    readonly property bool archived: { chat_state.archiveRevision; return appController.isChatArchived( conversation_screen.chatId ) }
    readonly property bool archivedByHand: { chat_state.archiveRevision; return appController.isChatArchivedByHand( conversation_screen.chatId ) }
    // Never on the chat with everyone; not on a hidden peer's chat, archived by the rule until the peer
    // comes back -- there is nothing for a press to undo.
    readonly property bool canArchive: !conversation_screen.isDefaultChat && ( !archived || archivedByHand )
    readonly property string archiveText: archived ? qsTr( "Unarchive chat" ) : qsTr( "Archive chat" )
    readonly property string archiveIcon: archived ? "unarchive" : "archive"

    function toggleMuted() { appController.setChatMuted( conversation_screen.chatId, !chat_state.muted ) }
    function toggleArchived() { appController.setChatArchived( conversation_screen.chatId, !chat_state.archived ) }
  }

  Connections
  {
    target: appController
    function onChatMutedChanged( chat_id, muted )
    {
      if( chat_id === conversation_screen.chatId )
        chat_state.muteRevision++
    }
    function onChatArchivedChanged( chat_id, archived )
    {
      if( chat_id === conversation_screen.chatId )
        chat_state.archiveRevision++
    }
  }

  onOnScreenChanged:
  {
    if( conversation_screen.onScreen )
      pluginActionsModel.chatId = chatId
    else if( pluginActionsModel.chatId === chatId )
      pluginActionsModel.chatId = 0
  }

  function stopBeingSeen()
  {
    notificationController.clearCurrentChatId( chatId )
  }

  onSeenChanged:
  {
    if( conversation_screen.seen )
    {
      notificationController.setCurrentChatId( chatId )
      mark_read_settle_timer.restart() // what arrived meanwhile, now in view
    }
    else
    {
      chatMessageListModel.forgetPassedMessages()
      conversation_screen.stopBeingSeen()
    }
  }

  // An action of the Play / Tools menu: a two-player mode in a private chat
  // invites the contact at once; anything else goes through the participant
  // picker, the chat's contact(s) preselected. What could not be invited
  // comes back as pluginController's notice in the snackbar.
  Connections
  {
    target: pluginActionsModel
    function onInviteRequested( chat_id, plugin_id, mode_id, needs_picker )
    {
      if( chat_id !== conversation_screen.chatId )
        return
      if( needs_picker )
      {
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "PluginInviteScreen.qml" ),
          { pluginId: plugin_id, modeId: mode_id,
            preselectedUserIds: conversation_screen.isCustomGroup ? ( conversation_screen.groupFields.memberIds || [] ) : [ conversation_screen.chatId ] } )
        return
      }
      if( conversation_screen.modeCapturesScreen( plugin_id, mode_id ) )
      {
        conversation_screen.popup( "shareScreen" ).ask( plugin_id, mode_id )
        return
      }
      pluginController.invite( plugin_id, mode_id, [ conversation_screen.chatId ] )
    }
  }

  /**
   * What Send will send besides the text, in the strip above the composer (StagedAttachmentStrip.qml):
   * {path, name, url, thumbnailPath, thumbnailUrl, video, picture, origin, held} each -- a thumbnail for a video only.
   * origin says whose the file is, so a removal lets go only what BeeBEEP made: "taker" (a screenshot kept in
   * Pictures), "held" (a picture in memory), "media" (the gallery's copy) -- never "person", a file of the person's own.
   */
  property var stagedFiles: []
  /** The strip holds FileTransferController::c_maxStagedFiles: nothing more waits until one is sent or removed. */
  readonly property bool stripFull: conversation_screen.stagedFiles.length >= fileTransferController.maxStagedFiles
  /** This screen opened the gallery: what is picked is its own. */
  property bool mediaRequested: false
  // Everything a picture's scene opened over the chat closed again, the strip emptied: on a computer the
  // conversation stays, and the next picture must not show the last one's menu.
  property bool overlaysClosedAsked: false
  onOverlaysClosedAskedChanged:
  {
    if( !conversation_screen.overlaysClosedAsked )
      return
    conversation_screen.overlaysClosedAsked = false
    composer_actions_menu.close()
    conversation_screen.closePopup( "shareScreen" )
    conversation_screen.closePopup( "screenshotSource" )
    while( conversation_screen.stagedFiles.length > 0 )
      conversation_screen.unstageFile( 0 )
  }
  // A picture put in the strip as if it had just been taken: what a screenshot of the strip shows.
  property string stagedFileAsked: ""
  onStagedFileAskedChanged: if( conversation_screen.stagedFileAsked.length > 0 ) { conversation_screen.stageFile( conversation_screen.stagedFileAsked, "", false, "taker" ); conversation_screen.stagedFileAsked = "" }

  // One more file in the strip, its owner's origin with it; false when the strip is full (said by the caller).
  function stageFile( path, thumbnail_path, video, origin, picture )
  {
    if( conversation_screen.stagedFiles.some( file => file.path === path ) )
      return true // the same file once
    if( conversation_screen.stripFull )
      return false
    const thumbnail = thumbnail_path || ""
    conversation_screen.stagedFiles = conversation_screen.stagedFiles.concat( [ {
      path: path,
      name: path.substring( path.lastIndexOf( "/" ) + 1 ),
      url: fileTransferController.fileUrl( path ),
      thumbnailPath: thumbnail,
      thumbnailUrl: thumbnail.length > 0 ? fileTransferController.fileUrl( thumbnail ) : "",
      video: video === true,
      picture: picture !== false,
      origin: origin
    } ] )
    return true
  }

  /** "Too many files wait to be sent": said at the "+" when the strip is full. */
  function stripFullRefused()
  {
    //: Said at the composer's "+" when the strip above it holds the most files that may wait for Send.
    composer_actions_menu.notify( qsTr( "Too many files wait to be sent: send or remove one first." ) )
  }

  // Files of the person's own -- a drop on this chat or on its row, a paste of files, "Send a file" on a computer --
  // wait in the strip until Send, as WhatsApp and Telegram show them first: a wrong drop never leaves by itself.
  // Refused as a drop is: nowhere to send, a folder, a file not on this computer, every type refused, said at the "+";
  // of a mixed drop the refused types are said and the rest waits.
  function stageFiles( urls )
  {
    const refusal = fileTransferController.dropRefusal( conversation_screen.chatId, urls )
    if( refusal.length > 0 )
    {
      conversation_screen.pasteRefused( refusal, fileTransferController.fileTypeRefusal( urls ) )
      return
    }
    const files = fileTransferController.stageableFiles( urls )
    if( files.length < urls.length )
      composer_actions_menu.notify( fileTransferController.fileTypeRefusal( urls ) )
    for( const file of files )
    {
      if( !conversation_screen.stageFile( file.path, "", false, "person", file.picture ) )
      {
        conversation_screen.stripFullRefused()
        break
      }
    }
    conversation_screen.focusComposerAfterStaging()
  }

  // A screenshot or a pasted picture held in memory (ScreenshotTaker::held()): no file, its token stands for its path,
  // the strip draws it from image://staged. Its name said: the focus stays in the field, the strip is elsewhere.
  function stageHeldScreenshot( token, name )
  {
    conversation_screen.stagedFiles = conversation_screen.stagedFiles.concat( [ {
      path: token,
      name: name,
      url: "image://staged/" + token,
      thumbnailPath: "",
      thumbnailUrl: "",
      video: false,
      picture: true,
      origin: "held",
      held: true
    } ] )
    message_text_area.Accessible.announce( name, Accessible.Polite )
  }

  // A picture made in a Mini App (MiniAppImageController), for this chat: refused as a paste is, and then the page is told
  // no; else held() stages it as a pasted one, and failed() says why not.
  function takeMiniAppImage( session_id )
  {
    const refusal = fileTransferController.pastedImageRefusal( conversation_screen.chatId )
    if( refusal.length === 0 && !conversation_screen.stripFull )
    {
      miniAppImages.putInChat( session_id, conversation_screen )
      return
    }
    miniAppImages.decline( session_id )
    if( refusal.length > 0 )
      conversation_screen.pasteRefused( refusal, "" )
    else
      conversation_screen.stripFullRefused()
  }

  // The composer's paste -- Ctrl+V (Cmd+V), and the field's "Paste" or "Paste image" -- for what the field cannot paste
  // itself: what the clipboard holds decides (ClipboardController::pasteKind()). Files wait in the strip as a drop's do;
  // a picture waits there as a screenshot held in memory, never on disk; text is left to the field. False: the field's.
  function pasteFromClipboard()
  {
    const kind = clipboardController.pasteKind()
    if( kind === "files" )
      conversation_screen.stageFiles( clipboardController.fileUrls() )
    else if( kind === "image" )
      conversation_screen.pasteImage()
    else
      return false
    return true
  }

  // A refusal of a paste or a drop said at the "+", as a screenshot's failure is, in a drop's words.
  function pasteRefused( code, file_type_words )
  {
    composer_actions_menu.notify( code === "fileType" ? file_type_words
                                  : code === "blocked" ? screenshotTaker.pasteBlockedNote
                                  : conversation_drop_area.refusalText( code ) )
  }

  // Asked as a screenshot is: held() stages it in the order asked, failed() says why not.
  function pasteImage()
  {
    const refusal = fileTransferController.pastedImageRefusal( conversation_screen.chatId )
    if( refusal.length > 0 )
    {
      conversation_screen.pasteRefused( refusal, "" )
      return
    }
    if( conversation_screen.stripFull )
    {
      conversation_screen.stripFullRefused()
      return
    }
    screenshotTaker.holdPasted( clipboardController.image(), conversation_screen )
  }

  // A file the strip no longer needs: its owner lets go of what it made, and a file of the person's own is never touched.
  function discardStagedFile( file )
  {
    if( file.origin === "taker" || file.origin === "held" )
      screenshotTaker.discard( file.path )
    else if( file.origin === "media" )
    {
      mediaPicker.discard( file.path )
      mediaPicker.discard( file.thumbnailPath )
    }
  }

  // Removed from the strip: a picture of the screen, a copy from the gallery, is not kept; the person's own file stays.
  function unstageFile( index )
  {
    const file = conversation_screen.stagedFiles[ index ]
    if( !file )
      return
    conversation_screen.discardStagedFile( file )
    const kept = conversation_screen.stagedFiles.slice()
    kept.splice( index, 1 )
    conversation_screen.stagedFiles = kept
  }

  // Send: each one a file of this chat -- a picked one from where it is, a screenshot held in memory from its bytes,
  // into the vault; a video's thumbnail was for the strip only.
  function sendStagedFiles()
  {
    fileTransferController.sendFiles( conversation_screen.chatId, conversation_screen.stagedFiles.filter( file => file.held !== true ).map( file => file.url ) )
    for( const file of conversation_screen.stagedFiles )
    {
      if( file.held === true )
        fileTransferController.sendHeldScreenshot( conversation_screen.chatId, file.path ) // from memory into the vault
      else if( file.origin === "media" )
        mediaPicker.discard( file.thumbnailPath )
    }
    conversation_screen.stagedFiles = []
    conversation_screen.closeEmojiPickerAfterSend()
  }

  /** As WhatsApp: any send that went, text or files, takes the emoji picker with it, and the typing goes on in the field. */
  function closeEmojiPickerAfterSend()
  {
    if( !composer_emoji_picker.opened )
      return
    composer_emoji_picker.close()
    message_text_area.forceActiveFocus()
  }

  // "Photos and videos": the system's gallery, what is picked into the strip.
  function pickMedia()
  {
    conversation_screen.closeMentionList()
    conversation_screen.mediaRequested = true
    mediaPicker.pick()
  }

  // "Send as file": the text cleared once Core offered it, kept when it did not.
  Connections
  {
    target: fileTransferController
    function onSentAsFile( chatId, kind, offered )
    {
      if( offered && kind === "text" && chatId === conversation_screen.chatId )
        message_text_area.clear()
    }
  }

  Connections
  {
    target: mediaPicker
    function onPicked( items )
    {
      if( !conversation_screen.mediaRequested )
        return
      let full = false
      for( const item of items )
      {
        if( full || !conversation_screen.stageFile( item.path, item.thumbnail, item.video, "media", true ) )
        {
          full = true
          mediaPicker.discard( item.path ) // the copy made for a strip that has no room
          mediaPicker.discard( item.thumbnail )
        }
      }
      if( full )
        conversation_screen.stripFullRefused()
      conversation_screen.focusComposerAfterStaging()
    }
    function onFailed( reason )
    {
      if( conversation_screen.mediaRequested )
        composer_actions_menu.notify( reason )
    }
    function onBusyChanged()
    {
      if( !mediaPicker.busy )
        conversation_screen.mediaRequested = false // picked() and failed() come before the pick ends
    }
  }

  Connections
  {
    target: screenshotTaker
    function onTaken( path, size, asker )
    {
      if( asker !== conversation_screen )
        return // another conversation's
      if( !conversation_screen.stageFile( path, "", false, "taker", true ) )
      {
        screenshotTaker.discard( path )
        conversation_screen.stripFullRefused()
      }
      conversation_screen.focusComposerAfterStaging()
    }
    function onHeld( token, name, size, asker )
    {
      if( asker !== conversation_screen )
        return
      if( conversation_screen.stripFull )
      {
        screenshotTaker.discard( token )
        conversation_screen.stripFullRefused()
      }
      else
        conversation_screen.stageHeldScreenshot( token, name )
      conversation_screen.focusComposerAfterStaging()
    }
    function onFailed( reason, asker )
    {
      if( asker !== conversation_screen )
        return
      composer_actions_menu.notify( reason )
    }
  }

  /** A way to talk pressed -- the header's button or its "Chat options" entry: blocked, it says why; a mode that captures the screen asks first; anything else rings. */
  /**
   * Why a way to talk cannot start now, empty when it can: its own reason (not a contact, a live session here), a ring
   * of ours still out, or no microphone listed for a mode that needs one -- live with the devices.
   */
  function talkBlockedText( action )
  {
    if( !action.enabled )
      return action.text
    if( ringController.callBlockedText.length > 0 )
      return ringController.callBlockedText
    return action.needsMicrophone === true ? ringController.noMicrophoneText : ""
  }

  /** Starts a way to talk, or has teller (the button pressed, or the one its menu opened from) say why it cannot. */
  function startTalkAction( action, blocked_text, teller )
  {
    if( blocked_text.length > 0 )
      teller.confirm( blocked_text )
    else if( action.capturesScreen === true )
      conversation_screen.popup( "shareScreen" ).ask( action.pluginId, action.modeId )
    else
      ringController.call( action.pluginId, action.modeId, action.userId )
  }

  /** True for a plugin mode that captures this side's screen: BeeBEEP asks before it is offered. */
  function modeCapturesScreen( plugin_id, mode_id )
  {
    const modes = pluginController.plugin( plugin_id ).modes || []
    for( let index = 0; index < modes.length; ++index )
    {
      if( modes[ index ].id === mode_id )
        return modes[ index ].capturesScreen === true
    }
    return false
  }

  // **This screen's own menus and dialogs are made on first use**, as a
  // bubble's are: an opening makes none of them (the chat options menu
  // and its entries, six dialogs, two small menus), a first tap makes the
  // one it opens, kept for the screen's life. Each is declared where it
  // belongs, as a Component; popup( name ) makes it the first time,
  // parented to this screen or to parent_item.
  property var popupsMade: ({})
  readonly property var popupComponents: ({
    chatOptions: chat_options_menu_component,
    deleteConversation: delete_conversation_dialog_component,
    screenshotSource: screenshot_source_dialog_component,
    shareScreen: share_screen_dialog_component,
    changeKey: change_key_dialog_component,
    linkContact: link_contact_dialog_component,
    selectionActions: selection_actions_menu_component,
    deleteSelected: delete_selected_messages_dialog_component,
    deleteSelectedChoice: delete_selected_choice_dialog_component,
    paste: paste_menu_component
  })

  function popup( name, parent_item )
  {
    let made = conversation_screen.popupsMade[ name ]
    if( !made )
    {
      made = conversation_screen.popupComponents[ name ].createObject( parent_item ? parent_item : conversation_screen )
      conversation_screen.popupsMade[ name ] = made
    }
    return made
  }

  /** Closes name's popup if it was ever made: closing never makes one. */
  function closePopup( name )
  {
    const made = conversation_screen.popupsMade[ name ]
    if( made )
      made.close()
  }

  // The header's "Chat options" is offered while its menu has an entry:
  // the search, the bell and the archive on a collapsed header, BEEP's
  // Delete conversation, a way to talk without a header button (the screen
  // share), a plugin's Play or Tools.
  readonly property bool chatOptionsOffered: conversation_screen.headerCollapsed || conversation_screen.isDefaultChat
                                             || pluginActionsModel.communicationActions.length > 0 || pluginActionsModel.count > 0

  // BEEP's Delete conversation (the header's "Chat options"): the room's
  // messages go from this device, the room stays -- and is already in view.
  Component
  {
    id: delete_conversation_dialog_component

    DeleteConversationDialog
    {
      id: delete_conversation_dialog
      objectName: "deleteConversationDialog"
      anchors.centerIn: parent
      width: Math.min( conversation_screen.width * 0.9, 320 )
      onDeleteConfirmed: appController.clearChat( conversation_screen.chatId )
    }
  }

  // "Screenshot" with a choice: which screen, or which other program's
  // window; the picture goes to the strip as any other.
  Component
  {
    id: screenshot_source_dialog_component

    ScreenshotSourceDialog
    {
      id: screenshot_source_dialog
      objectName: "screenshotSourceDialog"
      onScreenChosen: ( screen_index ) =>
      {
        screenshotTaker.take( screen_index, conversation_screen )
      }
      onWindowChosen: ( window_id ) =>
      {
        screenshotTaker.takeWindow( window_id, conversation_screen )
      }
    }
  }

  // Before a mode that captures the screen is offered: who will see it,
  // what they will see; nothing leaves until Share.
  Component
  {
    id: share_screen_dialog_component

    ShareScreenDialog
    {
      id: share_screen_dialog
      objectName: "shareScreenDialog"

      property string pendingPluginId: ""
      property string pendingModeId: ""

      function ask( plugin_id, mode_id )
      {
        // Not allowed by the system (macOS' Screen Recording): its question and BeeBEEP's line, no dialog and no
        // invitation -- a share accepted and then refused at the capture would only end at once.
        if( !screenCapturePermission.allowed() )
          return
        pendingPluginId = plugin_id
        pendingModeId = mode_id
        viewerName = conversation_screen.chatTitle
        open()
      }

      anchors.centerIn: parent // the conversation's own pane, as its other dialogs
      width: Math.min( conversation_screen.width * 0.9, 360 )
      onShareConfirmed: pluginController.invite( pendingPluginId, pendingModeId, [ conversation_screen.chatId ] )
    }
  }

  // chatListModel.groupAsMap() returns a non-empty, isDefault:false map
  // only for an actual CustomGroup id -- empty for a private user chat
  // (never materialized as a Group by ChatListModel's own row-building,
  // see its own class comment) and isDefault:true for "Chat with
  // Everyone", neither of which has a GroupDetailScreen to show.
  //
  // Refreshed via the Connections block below (not a plain binding) so a
  // membership correction landing while this chat is already open --
  // Core::rejectStrayGroupMessage() re-sending our own current
  // GroupPayload after this user is removed elsewhere -- is reflected
  // immediately, same pattern GroupDetailScreen.qml's own refresh() uses.
  property var groupFields: ( {} )
  readonly property bool isCustomGroup: Object.keys( conversation_screen.groupFields ).length > 0
                                         && conversation_screen.groupFields.isDefault === false
  // BEEP, the default chat, has no persisted membership -- Core::sendFile()
  // already rejects ID_DEFAULT_CHAT server-side, this just keeps the
  // attach button from being a silent no-op for it.
  readonly property bool isDefaultChat: Object.keys( conversation_screen.groupFields ).length > 0
                                         && conversation_screen.groupFields.isDefault === true
  // Only meaningful for a CustomGroup -- isLocalUserMember is absent from
  // groupFields entirely for a private chat/Default chat (both exempt from
  // the removal flow this guards against), so default true keeps the
  // message input enabled for either.
  readonly property bool isLocalUserMember: conversation_screen.groupFields.isLocalUserMember !== false
  // The creator's awkward case: alone in the group, invitations out -- a
  // message would reach nobody, so the composer gives way to "waiting for
  // someone to accept". Above the cap the chat with all contacts stays
  // readable, and its composer gives way to the reason ("use a group").
  readonly property bool isDefaultChatCapped: conversation_screen.isDefaultChat && !appController.defaultChatSendingAllowed
  // The administrator's rc lets this computer only receive in BEEP: one line in the composer's place.
  readonly property bool isDefaultChatReceiveOnly: conversation_screen.isDefaultChat && !appController.mayBeepSend
  readonly property bool isWaitingForAcceptance: conversation_screen.isCustomGroup && conversation_screen.isLocalUserMember
                                                  && ( conversation_screen.groupFields.memberIds || [] ).length === 1
                                                  && ( conversation_screen.groupFields.pendingInvitations || [] ).length > 0
  // Only the desktop composer gets the emoji button: a phone's own keyboard
  // already has an emoji pane.
  readonly property bool isDesktop: Qt.platform.os !== "android" && Qt.platform.os !== "ios"
  /** The composer's focus opens a keyboard on the screen: a phone's or a tablet's. A test sets it. */
  property bool softKeyboard: !conversation_screen.isDesktop

  // The composer's "@" list, a group's only: the people picked in it go
  // with the message as hints, which only tell apart two members with one
  // name -- the text decides who is mentioned (Core::sendChatMessage()).
  property var mentionHints: []
  // Beside the list, this header's own height for the list's title part: the two lines stay one whichever title is taller.
  Binding
  {
    when: conversation_screen.StackView.view !== null && conversation_screen.StackView.view.besideList === true
    target: conversation_screen.StackView.view
    property: "pageHeaderHeight"
    value: header_bar.naturalHeight
  }

  // The mentions' colours, the theme's: the model builds their rich text.
  Binding
  {
    target: chatMessageListModel
    property: "mentionColor"
    value: theme.accentColor
  }
  Binding
  {
    target: chatMessageListModel
    property: "mentionMeBackgroundColor"
    value: theme.accentSoftColor
  }
  // A web address's colour, the theme's accent as the mentions'.
  Binding
  {
    target: chatMessageListModel
    property: "linkColor"
    value: theme.accentColor
  }
  // The fill behind a word the search found, the theme's too.
  Binding
  {
    target: chatMessageListModel
    property: "searchMatchColor"
    value: theme.searchMatchColor
  }

  // The group known only once its fields are read: a text already there is looked at again then.
  onGroupFieldsChanged: Qt.callLater( conversation_screen.updateMentionList )
  // Where the "@" being typed stands in the text, -1 when the list is shut;
  // dismissedMentionAt is the "@" whose list was picked from or closed,
  // never reopened until the caret leaves it for another one.
  property int mentionAt: -1
  property int dismissedMentionAt: -1

  // Opens, narrows or closes the list from the text before the caret: an
  // "@" at a word's start, on this line, followed by what matches a member
  // or "@all" -- nothing matching, no list.
  function updateMentionList()
  {
    const text = message_text_area.text
    const caret = message_text_area.cursorPosition
    let at = -1
    if( conversation_screen.isCustomGroup && conversation_screen.isLocalUserMember )
    {
      for( let i = caret - 1; i >= 0 && caret - i <= 64; --i )
      {
        if( text[ i ] === "\n" )
          break
        if( text[ i ] === "@" )
        {
          at = i
          break
        }
      }
    }
    // A word's start: the text's, or after a space or a punctuation mark (an address is no mention).
    if( at > 0 && !/[\s!-\/:-?\[-`{-~]/.test( text[ at - 1 ] ) )
      at = -1
    if( at !== conversation_screen.dismissedMentionAt )
      conversation_screen.dismissedMentionAt = -1
    const candidates = at >= 0 && at !== conversation_screen.dismissedMentionAt ? chatMessageListModel.mentionCandidates( text.slice( at + 1, caret ) ) : []
    if( candidates.length === 0 )
    {
      conversation_screen.closeMentionList()
      return
    }
    conversation_screen.mentionAt = at
    mention_picker.offer( candidates, at + ":" + text.slice( at + 1, caret ) )
    if( !mention_picker.opened )
      mention_picker.open()
  }

  function closeMentionList()
  {
    conversation_screen.mentionAt = -1
    if( mention_picker.opened )
      mention_picker.close()
  }

  // Replaces "@" and what was typed after it with "@Name ", and keeps who
  // was picked as a hint.
  function pickMention( candidate )
  {
    const at = conversation_screen.mentionAt
    if( at < 0 )
      return
    const insertion = "@" + candidate.name + " "
    conversation_screen.dismissedMentionAt = at
    message_text_area.remove( at, message_text_area.cursorPosition )
    message_text_area.insert( at, insertion )
    message_text_area.cursorPosition = at + insertion.length
    if( !candidate.isEveryone && conversation_screen.mentionHints.indexOf( candidate.userId ) < 0 )
      conversation_screen.mentionHints = conversation_screen.mentionHints.concat( [ candidate.userId ] )
    conversation_screen.closeMentionList()
    message_text_area.forceActiveFocus()
  }

  function refreshGroupFields()
  {
    conversation_screen.groupFields = chatListModel.groupAsMap( conversation_screen.chatId )
    conversation_screen.refreshHeaderSubtitle()
  }

  // The header's second line: the online count for the Default chat, the
  // member count for a CustomGroup, "Online"/"Nearby over Bluetooth"/"Last seen" for a private
  // chat. A stored property refreshed from the model signals below
  // rather than a binding, since userListModel.userAsMap() is a lookup,
  // not a NOTIFYing property.
  property string headerSubtitleText: ""
  // The line under the title as shown and said: the status, then " · Notifications off" while
  // this chat is muted -- every chat kind, both widths; the suffix alone when
  // there is no status. One label eliding from the end, so the status stays readable.
  readonly property string headerSubtitleLine:
  {
    // Someone typing or recording says so in place of the status, as on WhatsApp; the
    // bubble with the three dots at the conversation's end shows it too.
    const activity_text = conversation_screen.typingBannerText()
    if( activity_text.length > 0 )
      return activity_text
    if( !chat_state.muted )
      return conversation_screen.headerSubtitleText
    //: The header's line under the chat's name while its notifications are muted.
    const muted_text = qsTr( "Notifications off" )
    //: The header's line: the status ("Online", "4 members"), then "Notifications off".
    return conversation_screen.headerSubtitleText.length > 0 ? qsTr( "%1 · %2" ).arg( conversation_screen.headerSubtitleText ).arg( muted_text ) : muted_text
  }

  // A private chat with a peer reached through the BeeBEEP 5.x bridge:
  // the header tag and the note at the top of the chat. The file and
  // voice-message buttons stay enabled for it: the bridge carries an
  // attachment to the old side over its file port. Refreshed with the
  // subtitle below, from the same userAsMap() lookup. Always false for a
  // group.
  property bool isLegacyPeer: false
  // Online with Bluetooth its only link: the header avatar's badge, the
  // subtitle's "Online via Bluetooth". Refreshed with the subtitle.
  property bool headerOverBluetooth: false
  // Heard nearby over Bluetooth, not online: the badge outlined, the
  // subtitle after a Bluetooth glyph in the accent. Refreshed with the subtitle.
  property bool headerNearby: false
  // The person is grey in the lists too (PresenceText.isGrey()): the header's
  // picture and the icon of the chat's own window. Never a group. Refreshed
  // with the subtitle, **deliberately once and never cleared first**: the
  // icon is drawn again at each change.
  property bool headerGrey: false
  // A private chat's contact Busy, in a call or in a status this BeeBEEP cannot
  // name (ShownPresence's key, "" otherwise): its word in place of "Online",
  // red for the first two, and the line above the composer. Refreshed with the subtitle.
  property string headerPresence: ""
  // That contact's name, for the line above the composer.
  property string headerPresenceName: ""
  // The version that peer announced on its current connection, for the
  // header tag's tooltip and the note; empty when none is known now.
  property string legacyVersion
  // That peer is the 5.99.0 beta met as a 5.x: the note asks it to update.
  property bool legacyPreNative: false
  // That peer runs a 5.x before 5.8.6: the note asks to update it.
  property bool legacyTooOld: false
  // The Contact BeeBEEP suggests this chat's new identity may be, and its
  // name: the line above the messages asks. Refreshed with the subtitle.
  property var linkSuggestionId: 0
  property string linkSuggestionName

  // The room of whoever is online says whom it writes to, as its row in the list does.
  readonly property string headerTitle: conversation_screen.isDefaultChat ? appController.defaultChatTitleWithAudience : conversation_screen.chatTitle

  // The name, colour and picture the header shows, when the lists know newer ones.
  function showHeaderIdentity( title, color_hex, avatar_version )
  {
    if( !title )
      return
    conversation_screen.chatTitle = title
    conversation_screen.chatColorHex = color_hex || ""
    conversation_screen.chatAvatarVersion = avatar_version || 0
  }

  // Also the header's name, colour and picture, from the same lookups: a
  // rename or a new picture received while the chat is open, told or caught
  // up after a hold (the lists' own signals bring both here). The chat with
  // everyone keeps its own title.
  function refreshHeaderSubtitle()
  {
    conversation_screen.isLegacyPeer = false
    conversation_screen.legacyVersion = ""
    conversation_screen.legacyPreNative = false
    conversation_screen.legacyTooOld = false
    conversation_screen.headerOverBluetooth = false
    conversation_screen.headerNearby = false
    conversation_screen.headerPresence = ""
    conversation_screen.headerPresenceName = ""
    conversation_screen.linkSuggestionId = 0
    conversation_screen.linkSuggestionName = ""
    if( conversation_screen.isDefaultChat || conversation_screen.isCustomGroup )
      conversation_screen.headerGrey = false
    if( conversation_screen.isDefaultChat )
    {
      // How many a BEEP would reach now (Core's recipients' rule), never
      // userListModel.onlineCount: "reachable", not "online" -- people out
      // of sight, out of the room or a 5.x peer behind a relay are not counted.
      // Short on purpose, for the languages that need more letters.
      conversation_screen.headerSubtitleText = qsTr( "%n reachable people", "", appController.defaultChatReach )
      return
    }
    if( conversation_screen.isCustomGroup )
    {
      const group = conversation_screen.groupFields
      conversation_screen.showHeaderIdentity( group.name, group.colorHex, group.avatarVersion )
      conversation_screen.headerSubtitleText = qsTr( "%n member(s)", "", group.memberIds.length )
      return
    }
    const user = userListModel.userAsMap( conversation_screen.chatId )
    conversation_screen.showHeaderIdentity( user.displayName, user.colorHex, user.avatarVersion )
    conversation_screen.headerGrey = PresenceText.isGrey( user.isOnline, user.relayName )
    conversation_screen.isLegacyPeer = user.isLegacy === true
    conversation_screen.legacyVersion = user.legacyVersion || ""
    conversation_screen.legacyPreNative = user.legacyPreNative === true
    conversation_screen.legacyTooOld = user.legacyTooOld === true
    conversation_screen.linkSuggestionId = user.linkSuggestionId || 0
    conversation_screen.linkSuggestionName = user.linkSuggestionName || ""
    if( Object.keys( user ).length === 0 )
      conversation_screen.headerSubtitleText = ""
    else if( user.isOnline )
    {
      conversation_screen.headerOverBluetooth = user.overBluetooth === true
      conversation_screen.headerPresence = user.notResponding ? "" : ( user.presence || "" )
      conversation_screen.headerPresenceName = user.displayName
      //: A user's status when they are online and only Bluetooth connects you, no Wi-Fi or network.
      conversation_screen.headerSubtitleText = user.notResponding ? qsTr( "Not responding" )
                                             : conversation_screen.headerPresence.length > 0 ? PresenceText.word( conversation_screen.headerPresence )
                                             : user.overBluetooth ? qsTr( "Online via Bluetooth" ) : qsTr( "Online" )
    }
    else if( user.relayName )
      //: A user's status when only another BeeBEEP passes our messages on: %1 is the name of whoever runs that BeeBEEP.
      conversation_screen.headerSubtitleText = qsTr( "Online through %1" ).arg( user.relayName )
    else if( user.nearby )
    {
      // A hint, never "Online": heard over Bluetooth one hop away, with no connection yet.
      conversation_screen.headerNearby = true
      //: A contact's status when their phone or computer is heard one Bluetooth hop away, with no connection: a hint that they are near, not that they are online.
      conversation_screen.headerSubtitleText = qsTr( "Nearby over Bluetooth" )
    }
    else if( user.lastConnection )
      conversation_screen.headerSubtitleText = qsTr( "Last seen: %1" ).arg( DateTimeFormat.formatSmartTimestamp( user.lastConnection ) )
    else
      conversation_screen.headerSubtitleText = ""
  }

  Connections
  {
    target: userListModel
    function onDataChanged() { conversation_screen.refreshHeaderSubtitle() }
    function onModelReset() { conversation_screen.refreshHeaderSubtitle() }
    function onOnlineCountChanged() { conversation_screen.refreshHeaderSubtitle() }
  }

  Connections
  {
    target: appController
    function onDefaultChatReachChanged()
    {
      conversation_screen.refreshHeaderSubtitle()
      if( appController.defaultChatReach > 0 )
        conversation_screen.defaultChatNotice = ""
    }
  }

  // The room of whoever is online now: the bytes a BEEP has left
  // (Core's own count, AppController::utf8Size()), negative past the
  // limit; the pause Send keeps after each BEEP, as long as Core's pace
  // interval; and the result of a refused BEEP, said where it was sent.
  readonly property int defaultChatBytesLeft: conversation_screen.isDefaultChat
                                              ? appController.maxDefaultChatBytes - appController.utf8Size( message_text_area.text ) : 0
  readonly property bool defaultChatOverLimit: conversation_screen.isDefaultChat && conversation_screen.defaultChatBytesLeft < 0
  property bool defaultChatPausing: false
  property string defaultChatNotice: ""

  /** Moves when a rule of "Auto-delete messages" changes: the notice asks its own again. */
  property int keepMessagesRevision: 0

  Connections
  {
    target: keepMessagesController
    function onRulesChanged() { ++conversation_screen.keepMessagesRevision }
  }
  // Edit mode: what the composer held before the edit, given back when it
  // ends (saved, cancelled, or ended by the model: the message deleted, the
  // chat changed). The draft is not touched meanwhile.
  property bool editing: false
  property string textBeforeEdit: ""
  // Whom the last edit or deletion did not reach: BeeBEEP 5 peers.
  property string legacyChangeNotice: ""

  // States a picture or a test reaches without typing or tapping, set by
  // name (gui_show's properties): text in the composer as if typed, the
  // caret after it (so a text ending in "@" opens the group's list); a text
  // typed and sent as Send sends it; the Info screen of the newest message
  // of ours, opened once the history has loaded it; and a message brought
  // into view by its uuid, once the history holds it.
  // Undefined until set, so that setting "" on a fresh screen empties a
  // draft it restored.
  property var typedText
  onTypedTextChanged:
  {
    if( conversation_screen.typedText === undefined )
      return
    message_text_area.text = conversation_screen.typedText
    message_text_area.cursorPosition = message_text_area.length
  }
  property string sendAsked
  onSendAskedChanged:
  {
    if( conversation_screen.sendAsked.length === 0 )
      return
    message_text_area.text = conversation_screen.sendAsked
    conversation_screen.sendAsked = "" // asked again, it sends again
    send_row.sendCurrentText()
  }
  property bool newestOwnInfoAsked: false
  onNewestOwnInfoAskedChanged: conversation_screen.openNewestOwnInfo()
  // The newest own message (not deleted) edited, its Delete asked, or its menu opened.
  property bool newestOwnEditAsked: false
  onNewestOwnEditAskedChanged: conversation_screen.actOnNewestOwn( "edit" )
  property bool newestOwnDeleteAsked: false
  onNewestOwnDeleteAskedChanged: conversation_screen.actOnNewestOwn( "delete" )
  property bool newestOwnActionsAsked: false
  onNewestOwnActionsAskedChanged: conversation_screen.actOnNewestOwn( "actions" )
  // ...and its menu on its second page, "More" pressed.
  property bool newestOwnMoreActionsAsked: false
  onNewestOwnMoreActionsAskedChanged: conversation_screen.actOnNewestOwn( "moreActions" )
  // ...and its "Save as preset message" chosen.
  property bool presetFromNewestOwnAsked: false
  onPresetFromNewestOwnAskedChanged: conversation_screen.actOnNewestOwn( "savePreset" )
  // BeeBEEP's confirmation before sharing the screen, as its "Chat options"
  // entry opens it, once the screen has slid in.
  property bool shareScreenAsked: false
  onShareScreenAskedChanged: if( conversation_screen.shareScreenAsked ) share_screen_timer.restart()
  Timer
  {
    id: share_screen_timer
    interval: 400
    onTriggered:
    {
      conversation_screen.shareScreenAsked = false // asked again, it opens again
      const actions = pluginActionsModel.headerActions.concat( pluginActionsModel.communicationActions )
      for( let index = 0; index < actions.length; ++index )
      {
        if( actions[ index ].capturesScreen === true )
        {
          conversation_screen.popup( "shareScreen" ).ask( actions[ index ].pluginId, actions[ index ].modeId )
          return
        }
      }
    }
  }
  // The participant picker of a plugin's mode ("pluginId/modeId"), as the
  // "+" menu's Play and Tools open it, once the screen has slid in.
  property string pluginInviteAsked: ""
  onPluginInviteAskedChanged: if( conversation_screen.pluginInviteAsked.length > 0 ) plugin_invite_timer.restart()
  Timer
  {
    id: plugin_invite_timer
    interval: 400
    onTriggered:
    {
      const parts = conversation_screen.pluginInviteAsked.split( "/" )
      conversation_screen.pluginInviteAsked = "" // asked again, it opens again
      conversation_screen.StackView.view.push( Qt.resolvedUrl( "PluginInviteScreen.qml" ),
        { pluginId: parts[ 0 ], modeId: parts[ 1 ] || "",
          preselectedUserIds: conversation_screen.isCustomGroup ? ( conversation_screen.groupFields.memberIds || [] ) : [ conversation_screen.chatId ] } )
    }
  }
  // A text this side sent as a file, read from the vault for the code
  // screen: the last one asked; an answer for an older ask opens nothing.
  property string vaultTextAsked: ""
  property string vaultTextFileName: ""
  Connections
  {
    target: chatMessageListModel
    function onVaultTextReady( message_uuid, text, ok )
    {
      if( String( message_uuid ) !== conversation_screen.vaultTextAsked )
        return
      conversation_screen.vaultTextAsked = ""
      if( ok )
      {
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "CodeViewerScreen.qml" ),
          { code: text, fileName: conversation_screen.vaultTextFileName } )
        return
      }
      const row = chatMessageListModel.indexOfMessage( message_uuid )
      const bubble = row >= 0 ? message_list_view.itemAtIndex( row ) : null
      if( bubble )
        bubble.popup( "attachmentGone" ).open()
    }
  }
  // An album's screen, as its "+N" opens it, once the screen has slid in:
  // the album's id, its first photo's message uuid.
  property string albumOpenAsked: ""
  onAlbumOpenAskedChanged: if( conversation_screen.albumOpenAsked.length > 0 ) album_open_timer.restart()
  Timer
  {
    id: album_open_timer
    interval: 400
    onTriggered:
    {
      const album_id = conversation_screen.albumOpenAsked
      conversation_screen.albumOpenAsked = "" // asked again, it opens again
      conversation_screen.StackView.view.push( Qt.resolvedUrl( "AlbumScreen.qml" ), { albumId: album_id } )
    }
  }
  // BEEP's "Chat options" opened, its Delete conversation under the
  // header's button, once the screen has slid in.
  property bool chatOptionsAsked: false
  onChatOptionsAskedChanged: if( conversation_screen.chatOptionsAsked ) chat_options_timer.restart()
  Timer
  {
    id: chat_options_timer
    interval: 400
    onTriggered:
    {
      conversation_screen.chatOptionsAsked = false // asked again, it opens again
      if( chat_options_button.visible )
        conversation_screen.popup( "chatOptions" ).openUnder( chat_options_button )
    }
  }
  // "Screenshot" as the "+" menu asks it, once the screen has slid in.
  property bool screenshotAsked: false
  onScreenshotAskedChanged: if( conversation_screen.screenshotAsked ) screenshot_timer.restart()
  Timer
  {
    id: screenshot_timer
    interval: 400
    onTriggered:
    {
      conversation_screen.screenshotAsked = false // asked again, it opens again
      conversation_screen.takeScreenshot()
    }
  }
  // In the open Screenshot dialog, the tile of that title chosen as a click would.
  property string screenshotSourceAsked: ""
  onScreenshotSourceAskedChanged:
  {
    if( conversation_screen.screenshotSourceAsked.length === 0 )
      return
    const title = conversation_screen.screenshotSourceAsked
    conversation_screen.screenshotSourceAsked = "" // asked again, it chooses again
    const dialog = conversation_screen.popupsMade[ "screenshotSource" ]
    if( dialog && dialog.opened )
      dialog.chooseTitled( title )
  }
  // A choice of screen or window when there is one; else the screen at once.
  // Nothing while the system does not allow it: macOS would give a picture
  // of the wallpaper alone, every other window missing.
  function takeScreenshot()
  {
    if( !screenCapturePermission.allowed() )
      return
    if( screenshotSources.offersChoice() )
    {
      screenshotSources.refresh()
      conversation_screen.popup( "screenshotSource" ).open()
    }
    else
    {
      screenshotTaker.take( -1, conversation_screen )
    }
  }
  // The composer's "+" menu open, once the screen has slid in: a menu
  // opened during the slide would stay where the slide began.
  property bool composerActionsAsked: false
  onComposerActionsAskedChanged: if( conversation_screen.composerActionsAsked ) composer_actions_timer.restart()
  Timer
  {
    id: composer_actions_timer
    interval: 400
    onTriggered:
    {
      conversation_screen.composerActionsAsked = false // asked again, it opens again
      composer_actions_menu.open()
    }
  }
  // The preset messages' picker open, its filter holding a text, once the
  // screen has taken its own focus (the composer's, a moment after it is
  // shown); a preset sent by its label as a tap on its row sends it.
  property bool presetMessagesAsked: false
  onPresetMessagesAskedChanged:
  {
    if( !conversation_screen.presetMessagesAsked )
      return
    conversation_screen.presetMessagesAsked = false // asked again, it opens again
    preset_messages_timer.filterText = ""
    preset_messages_timer.restart()
  }
  property string presetMessagesFilterAsked
  onPresetMessagesFilterAskedChanged:
  {
    if( conversation_screen.presetMessagesFilterAsked.length === 0 )
      return
    preset_messages_timer.filterText = conversation_screen.presetMessagesFilterAsked
    conversation_screen.presetMessagesFilterAsked = ""
    preset_messages_timer.restart()
  }
  Timer
  {
    id: preset_messages_timer
    property string filterText
    interval: 400
    onTriggered:
    {
      composer_actions_menu.close() // as its entry closes it when tapped
      preset_message_picker.open( preset_messages_timer.filterText )
    }
  }
  property string presetSendAsked
  onPresetSendAskedChanged:
  {
    if( conversation_screen.presetSendAsked.length === 0 )
      return
    const label = conversation_screen.presetSendAsked
    conversation_screen.presetSendAsked = ""
    const preset = presetMessageListModel.matching( label ).find( row => row.label === label )
    if( preset )
      conversation_screen.sendPresetMessage( preset.presetId )
  }
  // The newest row from a stranger ("stranger") or a business ("venue") over
  // Bluetooth, its menu opened; "venueBlock": that business's Block asked,
  // its confirmation open -- the console's gui_show, for the screenshots.
  property string publicRowActionsAsked
  onPublicRowActionsAskedChanged: conversation_screen.actOnPublicRow()

  function actOnPublicRow()
  {
    const asked = conversation_screen.publicRowActionsAsked
    if( asked.length === 0 )
      return
    const origin = asked === "venueBlock" ? "venue" : asked
    for( let i = 0; i < message_list_view.count; ++i )
    {
      const bubble = message_list_view.itemAtIndex( i )
      if( !bubble || bubble.senderOrigin !== origin )
        continue
      conversation_screen.publicRowActionsAsked = "" // asked again, it opens again
      if( asked === "venueBlock" )
        bubble.askBlockBusiness()
      else
        bubble.openActions()
      return
    }
  }
  // The newest own message not delivered: its "!" pressed, "Not delivered" open.
  property bool newestOwnNotDeliveredAsked: false
  onNewestOwnNotDeliveredAskedChanged: conversation_screen.actOnNewestOwn( "notDelivered" )

  function actOnNewestOwn( action )
  {
    const asked = action === "edit" ? conversation_screen.newestOwnEditAsked
                : action === "delete" ? conversation_screen.newestOwnDeleteAsked
                : action === "notDelivered" ? conversation_screen.newestOwnNotDeliveredAsked
                : action === "moreActions" ? conversation_screen.newestOwnMoreActionsAsked
                : action === "savePreset" ? conversation_screen.presetFromNewestOwnAsked
                : conversation_screen.newestOwnActionsAsked
    if( !asked )
      return
    for( let i = 0; i < message_list_view.count; ++i )
    {
      const bubble = message_list_view.itemAtIndex( i )
      if( !bubble || bubble.isOwn !== true || bubble.isDeleted === true )
        continue
      if( action === "notDelivered" && bubble.deliveryFailed !== true )
        continue
      if( action === "edit" )
      {
        conversation_screen.newestOwnEditAsked = false // asked again, it acts again
        conversation_screen.startEditing( bubble.messageUuid )
      }
      else if( action === "delete" )
      {
        conversation_screen.newestOwnDeleteAsked = false
        bubble.askDelete()
      }
      else if( action === "notDelivered" )
      {
        conversation_screen.newestOwnNotDeliveredAsked = false
        bubble.openNotDelivered()
      }
      else if( action === "savePreset" )
      {
        conversation_screen.presetFromNewestOwnAsked = false
        bubble.saveAsPreset()
      }
      else if( action === "moreActions" )
      {
        conversation_screen.newestOwnMoreActionsAsked = false
        bubble.openActions( 1 )
      }
      else
      {
        conversation_screen.newestOwnActionsAsked = false
        bubble.openActions()
      }
      return
    }
  }
  property string shownMessage
  onShownMessageChanged: conversation_screen.showAskedMessage()
  /** The message shown is pointed out for a moment: BEEP's "More..." opened this chat on it. */
  property bool flashShownMessage: false
  /** shownMessage is older than the rows loaded and its page was asked for (ChatMessageListModel::showMessage()). */
  property bool shownMessageSought: false

  function showAskedMessage()
  {
    if( conversation_screen.shownMessage.length === 0 )
      return
    const row = chatMessageListModel.indexOfMessage( conversation_screen.shownMessage )
    if( row < 0 )
    {
      // Older than what is loaded: once the first page is here, the model brings in the page that holds it.
      if( message_list_view.count > 0 && !conversation_screen.shownMessageSought )
      {
        conversation_screen.shownMessageSought = true
        chatMessageListModel.showMessage( conversation_screen.shownMessage )
      }
      return
    }
    conversation_screen.revealRow( row )
  }

  function revealRow( row )
  {
    message_list_view.hasEngagedWithHistory = true
    message_list_view.positionViewAtIndex( row, ListView.Contain )
    if( conversation_screen.flashShownMessage )
      message_list_view.flashRow( row )
    conversation_screen.shownMessage = "" // asked again, it shows again
    conversation_screen.shownMessageSought = false
  }

  Connections
  {
    target: chatMessageListModel
    function onMessageShown( row )
    {
      if( !conversation_screen.shownMessageSought )
        return
      if( row >= 0 )
      {
        conversation_screen.revealRow( row )
        return
      }
      conversation_screen.shownMessage = ""
      conversation_screen.shownMessageSought = false
      copied_banner.showText( qsTr( "This message is no longer available" ) )
    }
  }

  // "top": the start of the conversation, as a person reaches it by
  // scrolling up -- every older page loaded, then the oldest message in
  // view. A picture's state (a programmatic jump never engages the view's
  // own moving, so the pages are asked for here).
  property string scrolledTo
  onScrolledToChanged: conversation_screen.scrollToTheStart()

  function scrollToTheStart()
  {
    if( conversation_screen.scrolledTo !== "top" || message_list_view.count === 0 )
      return // asked again by onOlderMessagesChanged once the first page is in
    if( chatMessageListModel.canLoadOlderMessages && !chatMessageListModel.olderMessagesFailed )
    {
      chatMessageListModel.loadOlderMessages()
      return // asked again by onOlderMessagesChanged once the page is in
    }
    message_list_view.hasEngagedWithHistory = true
    message_list_view.positionViewAtEnd()
    start_settle_timer.settled = 0
    start_settle_timer.rounds = 0
    start_settle_timer.restart()
    conversation_screen.scrolledTo = "" // asked again, it scrolls again
  }

  // **Deliberately again until the content's top stays put**: the jump lands by the heights the view estimated,
  // and the bubbles it makes there are measured only then, moving the top (originY) once more -- a long chat's
  // start would stop short, the encryption note above the view. Two frames without a move, or a second at most.
  Timer
  {
    id: start_settle_timer
    property int settled: 0
    property int rounds: 0
    interval: 16
    repeat: true
    onTriggered:
    {
      ++rounds
      if( message_list_view.contentY !== message_list_view.originY )
      {
        message_list_view.contentY = message_list_view.originY
        settled = 0
      }
      else
      {
        ++settled
      }
      if( settled >= 2 || rounds >= 60 )
        stop()
    }
  }

  // "Since when" for one offline person, as the header's "Last seen" says it.
  function waitingSinceText( since )
  {
    if( !since || isNaN( since.getTime() ) )
      return ""
    return DateTimeFormat.formatSmartTimestamp( since )
  }

  // The waiting line's sentence (ChatMessageListModel::waitingLine()).
  function waitingLineText( line )
  {
    if( !line.reason )
      return ""
    const count = line.count
    if( line.reason === "networkDown" )
      return qsTr( "%n message(s) waiting: your network is down.", "", count )
    const people = NameListText.join( line.names, line.others )
    if( line.reason === "keyChangeUnconfirmed" )
      return qsTr( "Waiting for you to confirm %1's new security key" ).arg( people )
    const one = line.names.length === 1 && line.others === 0
    if( line.reason === "outOfSight" )
      return one ? qsTr( "%n message(s) waiting: %1 is not visible to you (no circle in common).", "", count ).arg( people )
                 : qsTr( "%n message(s) waiting for %1: not visible to you (no circle in common).", "", count ).arg( people )
    if( one )
    {
      const since = conversation_screen.waitingSinceText( line.offlineSince )
      return since.length > 0 ? qsTr( "%n message(s) waiting: %1 is offline since %2.", "", count ).arg( people ).arg( since )
                              : qsTr( "%n message(s) waiting: %1 is offline.", "", count ).arg( people )
    }
    return qsTr( "%n message(s) waiting for %1: offline.", "", count ).arg( people )
  }

  function openNewestOwnInfo()
  {
    if( !conversation_screen.newestOwnInfoAsked )
      return
    for( let i = 0; i < message_list_view.count; ++i )
    {
      const bubble = message_list_view.itemAtIndex( i )
      if( bubble && bubble.isOwn === true )
      {
        conversation_screen.newestOwnInfoAsked = false // asked again, it opens again
        message_list_view.openMessageInfo( bubble.messageUuid )
        return
      }
    }
  }

  Timer
  {
    id: default_chat_pause_timer
    onTriggered: conversation_screen.defaultChatPausing = false
  }

  // Finds the oldest currently visible row via ListView.indexAt() --
  // inherently a QML/View geometry concern. With newestVisibleIndex() it goes
  // to ChatMessageListModel::markMessagesReadBetween(), which does
  // everything else (filtering, calling Core). indexAt() takes *content*
  // coordinates, not viewport-local ones, hence contentX/contentY added
  // back in; probing 1px in from the view's own top-left edge (rather than
  // exactly 0,0) avoids landing exactly on a delegate boundary. -1 (nothing
  // found right at that edge -- e.g. the whole model fits on screen with
  // room to spare, so there is no item at the very top edge) falls back to
  // "every currently loaded row", the same "everything visible" outcome a
  // literal edge hit would have produced anyway.
  function oldestVisibleIndex()
  {
    const index = message_list_view.indexAt( message_list_view.contentX + 1, message_list_view.contentY + 1 )
    return index === -1 ? message_list_view.count - 1 : index
  }

  // The same at the view's other end. Nothing found there is the space under the newest message, or who is typing.
  function newestVisibleIndex()
  {
    const index = message_list_view.indexAt( message_list_view.contentX + 1, message_list_view.contentY + message_list_view.height - 1 )
    return index === -1 ? 0 : index
  }

  // The rows with no height beside index, step after step: an album's photos drawn by its first one, an invitation not
  // shown. **Never in view by themselves**, they go with the row beside them, or they would stay unread for good.
  function pastRowsWithoutHeight( index, step )
  {
    for( let next = message_list_view.itemAtIndex( index + step ); next !== null && next.height === 0; next = message_list_view.itemAtIndex( index + step ) )
      index += step
    return index
  }

  // The view moves: a finger, a touchpad or the wheel. **Never a jump**: it ends the movement before it moves the view. An
  // end where no row is found is not guessed: what is there is noted at the next step, or marked at the rest.
  function noteRowsPassed()
  {
    if( !conversation_screen.seen )
      return
    const newest = message_list_view.indexAt( message_list_view.contentX + 1, message_list_view.contentY + message_list_view.height - 1 )
    const oldest = message_list_view.indexAt( message_list_view.contentX + 1, message_list_view.contentY + 1 )
    if( newest >= 0 && oldest >= 0 )
      chatMessageListModel.noteRowsPassed( conversation_screen.pastRowsWithoutHeight( newest, -1 ), conversation_screen.pastRowsWithoutHeight( oldest, 1 ) )
  }

  // At the view's rest: what is in view, and what went through it on the way there.
  function markVisibleMessagesRead()
  {
    if( !conversation_screen.seen )
    {
      chatMessageListModel.forgetPassedMessages()
      return
    }
    if( message_list_view.count === 0 )
      return

    chatMessageListModel.markPassedMessagesRead()
    chatMessageListModel.markMessagesReadBetween( conversation_screen.pastRowsWithoutHeight( conversation_screen.newestVisibleIndex(), -1 ),
                                                  conversation_screen.pastRowsWithoutHeight( conversation_screen.oldestVisibleIndex(), 1 ) )
  }

  // The compose-side half of the typing indicator. wasComposeEmpty
  // tracks the field's own previous emptiness so both Timers below only
  // ever react to a genuine empty<->non-empty transition, never to
  // every keystroke in between (a restart-on-every-keystroke timer
  // would mean a fast typist who never pauses would never actually
  // trigger it -- the opposite of what a debounce is for).
  // isTypingAnnounced tracks whether sendTypingIndicator(true) has
  // actually gone out at least once for the current compose session --
  // a quick type-then-delete that never reached typing_start_timer's
  // own 2.5s never announced anything, so there is nothing to
  // un-announce (the indicator is ephemeral).
  property bool wasComposeEmpty: true
  /**
   * The composer holds something to send: its text, or the word a phone's keyboard is still composing (its preedit,
   * underlined, outside `text` until a space or a suggestion commits it). The one test the send button and the typing
   * state use: reading `text` alone left the mic up while a word was being typed, and a tap started a voice note.
   * sendCurrentText() commits the preedit before it reads the text.
   */
  readonly property bool hasTextToSend: ( message_text_area.text + message_text_area.preeditText ).trim().length > 0
  /** Something here is the person's and not sent yet: a text, an edit, files put in the strip, a voice note being recorded. */
  readonly property bool holdsUnsentWork: conversation_screen.hasTextToSend || conversation_screen.editing
                                          || conversation_screen.stagedFiles.length > 0 || conversation_screen.recordingVoiceMessage
  property bool isTypingAnnounced: false
  // True only while Component.onCompleted puts the chat's draft back into
  // the composer: text coming back is not someone typing, so it announces
  // nothing -- the first real keystroke after it does.
  property bool restoringDraft: false
  // The recording counterpart of isTypingAnnounced: "recording a voice
  // note" goes out the moment recording starts (a tap on the mic is
  // deliberate, no 2.5s grace like typing) and stops with the recording
  // itself -- never kept up during the preview before sending, where
  // the user is no longer recording.
  property bool isRecordingAnnounced: false

  onRecordingVoiceMessageChanged:
  {
    if( conversation_screen.recordingVoiceMessage )
    {
      preset_message_picker.close() // the composer is the recording now
      conversation_screen.startRecordingIndicator()
    }
    else
      conversation_screen.stopRecordingIndicator()
  }

  function startRecordingIndicator()
  {
    conversation_screen.stopTyping()
    chatMessageListModel.sendRecordingIndicator( true )
    conversation_screen.isRecordingAnnounced = true
    recording_heartbeat_timer.start()
  }

  function stopRecordingIndicator()
  {
    if( !conversation_screen.isRecordingAnnounced )
      return

    recording_heartbeat_timer.stop()
    chatMessageListModel.sendRecordingIndicator( false )
    conversation_screen.isRecordingAnnounced = false
  }

  function handleComposeTextChanged( text )
  {
    var is_empty = text.length === 0
    if( is_empty === conversation_screen.wasComposeEmpty )
      return // no transition -- most keystrokes land here, deliberately a no-op

    conversation_screen.wasComposeEmpty = is_empty

    if( is_empty )
      conversation_screen.stopTyping()
    else
      typing_start_timer.restart()
  }

  // Cancels typing_start_timer if it hasn't fired yet, and -- only if it
  // already had, i.e. isTypingAnnounced is true -- stops the heartbeat
  // and sends the explicit "stopped" signal. Covers all three stop
  // conditions: the compose field emptying (called from
  // handleComposeTextChanged() above), the message actually sending
  // (send_row.sendCurrentText()'s own message_text_area.clear() re-enters
  // handleComposeTextChanged() with an empty string, same path), and this
  // screen being torn down (Component.onDestruction below).
  function stopTyping()
  {
    typing_start_timer.stop()

    if( conversation_screen.isTypingAnnounced )
    {
      typing_heartbeat_timer.stop()
      chatMessageListModel.sendTypingIndicator( false )
      conversation_screen.isTypingAnnounced = false
    }
  }

  // The typing banner's text --
  // ChatMessageListModel::typingSenderDisplayNames() supplies only the
  // raw ordered names, this owns the actual phrasing/pluralization (the
  // project's own "%n for plurals" QML convention). Reads
  // chatMessageListModel's own typingSenderDisplayNames property, so
  // this binding re-evaluates automatically whenever it changes, same as
  // any other QML function called from a property binding. Always names
  // the typer(s), private 1-to-1 chat included, over the "no name
  // needed, the header title already says who this is" framing this
  // started with; there is at most one name there regardless (the chat's
  // only other participant). Never names more than two people even in a
  // group with three or more typing at once -- WhatsApp/Telegram's own
  // convention this is modeled on collapses straight to a plain count
  // rather than listing everyone.
  //
  // Someone recording a voice note wins over someone typing: the banner
  // has one line, and a voice note on its way is the bigger news.
  function typingBannerText()
  {
    var recording_names = chatMessageListModel.recordingSenderDisplayNames
    if( recording_names.length === 1 )
      return qsTr( "%1 is recording audio…" ).arg( recording_names[ 0 ] )
    if( recording_names.length === 2 )
      return qsTr( "%1 and %2 are recording audio…" ).arg( recording_names[ 0 ] ).arg( recording_names[ 1 ] )
    if( recording_names.length > 2 )
      return qsTr( "%n people are recording audio…", "", recording_names.length )

    var names = chatMessageListModel.typingSenderDisplayNames
    if( names.length === 0 )
      return ""

    if( names.length === 1 )
      return qsTr( "%1 is typing…" ).arg( names[ 0 ] )

    if( names.length === 2 )
      return qsTr( "%1 and %2 are typing…" ).arg( names[ 0 ] ).arg( names[ 1 ] )

    return qsTr( "%n people are typing…", "", names.length )
  }

  Timer
  {
    id: typing_start_timer
    interval: 2500
    onTriggered:
    {
      chatMessageListModel.sendTypingIndicator( true )
      conversation_screen.isTypingAnnounced = true
      typing_heartbeat_timer.start()
    }
  }

  // Comfortably under Core's own 8-tick/~8s receive-side expiry --
  // each tick re-sends sendTypingIndicator(true) as a refresh,
  // keeping the receiving side's own counter from expiring while
  // composing continues.
  Timer
  {
    id: typing_heartbeat_timer
    interval: 4000
    repeat: true
    onTriggered: chatMessageListModel.sendTypingIndicator( true )
  }

  // Same refresh as typing_heartbeat_timer, for as long as a recording runs.
  Timer
  {
    id: recording_heartbeat_timer
    interval: 4000
    repeat: true
    onTriggered: chatMessageListModel.sendRecordingIndicator( true )
  }

  // The compose-side state machine: the send_row's own rightmost button
  // (existing Send arrow) plays mic/stop/send depending on which of these
  // three is true, in this priority -- voicePreviewReady beats
  // recordingVoiceMessage beats plain text-or-not, and the three are
  // mutually exclusive by construction (only one function below ever sets
  // any of them true at a time).
  property bool recordingVoiceMessage: false
  property int voiceRecordingElapsedMs: 0
  // The last seconds before the cap, said beside the clock: 0 before them (VoiceRecorder::countdownSeconds()).
  readonly property int voiceRecordingSecondsLeft: recordingVoiceMessage ? voiceRecorder.countdownSeconds( voiceRecordingElapsedMs ) : 0
  property bool voicePreviewReady: false
  // VoiceRecorder::finished()'s token: the note it holds in memory until sent or thrown away.
  property var voicePreviewToken: null
  property int voicePreviewDurationMs: 0
  // VoiceRecorder::finished()'s waveform as it arrived (an ArrayBuffer),
  // handed back untouched to sendVoiceMessage(); the preview row draws
  // voicePreviewWaveformBars, the same bytes as plain numbers.
  property var voicePreviewWaveform: null
  property var voicePreviewWaveformBars: []
  // Surfaced as a plain inline hint next to the mic button rather than a
  // dialog -- matches this row's own low-ceremony banners (reply_banner,
  // copied_banner) elsewhere on this screen; set by recordingFailed() below (a
  // refused microphone is the Shell's snackbar), cleared the next time recording starts.
  property string voiceRecorderErrorText: ""

  function toggleVoiceRecording()
  {
    if( conversation_screen.recordingVoiceMessage )
    {
      voiceRecorder.stop()
      return
    }

    conversation_screen.voiceRecorderErrorText = ""
    conversation_screen.voiceRecordingElapsedMs = 0
    conversation_screen.recordingVoiceMessage = true
    voiceRecorder.start( conversation_screen.chatId, conversation_screen )
  }

  // The trash-icon button next to the recording indicator -- discards
  // whatever was captured so far and returns straight to the normal input
  // row, never reaching the preview state at all.
  function cancelVoiceRecording()
  {
    voiceRecorder.cancel()
    conversation_screen.recordingVoiceMessage = false
  }

  function discardVoicePreview()
  {
    conversation_screen.resetVoicePreviewPlayer()
    voiceRecorder.discardPreview( conversation_screen.voicePreviewToken )
    conversation_screen.clearVoicePreview()
  }

  function sendVoicePreview()
  {
    conversation_screen.resetVoicePreviewPlayer()
    fileTransferController.sendVoiceMessage( conversation_screen.chatId,
      conversation_screen.voicePreviewToken,
      conversation_screen.voicePreviewDurationMs,
      conversation_screen.voicePreviewWaveform )
    conversation_screen.clearVoicePreview()
  }

  function clearVoicePreview()
  {
    conversation_screen.voicePreviewReady = false
    conversation_screen.voicePreviewToken = null
    conversation_screen.voicePreviewDurationMs = 0
    conversation_screen.voicePreviewWaveform = null
    conversation_screen.voicePreviewWaveformBars = []
  }

  // Starts (or resumes) the preview at position_ms -- the waveform's own seek.
  function playVoicePreviewFrom( position_ms )
  {
    voicePlaybackController.playPreviewFrom( conversation_screen.voicePreviewToken, position_ms )
  }

  // The preview is the loaded note of the one player (voicePlaybackController), played from the recorder's memory.
  readonly property bool voicePreviewLoaded: !!conversation_screen.voicePreviewToken
    && String( voicePlaybackController.currentMessageUuid ) === String( conversation_screen.voicePreviewToken )

  // Stops the preview in the one player before the note is sent or thrown away.
  function resetVoicePreviewPlayer()
  {
    if( conversation_screen.voicePreviewToken )
      voicePlaybackController.stopPreview( conversation_screen.voicePreviewToken )
  }

  Connections
  {
    target: voiceRecorder
    enabled: conversation_screen.recordingVoiceMessage // its own recording: another conversation's, in another window, is not this one's

    function onDurationChanged( duration_ms )
    {
      conversation_screen.voiceRecordingElapsedMs = duration_ms
    }

    function onFinished( token, duration_ms, waveform )
    {
      // A note this screen held before is let go: one preview per screen.
      if( conversation_screen.voicePreviewToken && String( conversation_screen.voicePreviewToken ) !== String( token ) )
        voiceRecorder.discardPreview( conversation_screen.voicePreviewToken )
      conversation_screen.recordingVoiceMessage = false
      conversation_screen.voicePreviewReady = true
      conversation_screen.voicePreviewToken = token
      conversation_screen.voicePreviewDurationMs = duration_ms
      conversation_screen.voicePreviewWaveform = waveform
      conversation_screen.voicePreviewWaveformBars = waveform ? Array.from( new Uint8Array( waveform ) ) : []
    }

    function onRecordingFailed( reason )
    {
      conversation_screen.recordingVoiceMessage = false
      conversation_screen.voiceRecorderErrorText = reason
    }

    // The refusal itself is the Shell's to say, in its snackbar, with the button to the system's settings.
    function onMicrophonePermissionDenied()
    {
      conversation_screen.recordingVoiceMessage = false
    }

    // Stopped at the cap, not by the person: the preview that follows says enough to the eye, so only the screen reader
    // is told why. On the send button, which stays on screen through the stop.
    function onStoppedAtCap()
    {
      send_button.Accessible.announce( voiceRecorder.capStopAnnouncement(), Accessible.Polite )
    }
  }

  Component.onDestruction:
  {
    if( conversation_screen.moved )
      return // all of it is the other window's
    // A recording still going is cancelled, a recorded note never sent let go, with the screen.
    if( conversation_screen.recordingVoiceMessage )
      voiceRecorder.cancel()
    if( conversation_screen.voicePreviewToken )
    {
      voicePlaybackController.stopPreview( conversation_screen.voicePreviewToken )
      voiceRecorder.discardPreview( conversation_screen.voicePreviewToken )
    }
    // What was left in the strip was abandoned: the screen it shows, the gallery's copy, is not kept.
    for( const file of conversation_screen.stagedFiles )
      conversation_screen.discardStagedFile( file )
    // An edit belongs to the composer that holds its text: it ends with it.
    if( conversation_screen.editing )
    {
      conversation_screen.editing = false
      chatMessageListModel.cancelEdit()
    }
    chatMessageListModel.flushDraft( conversation_screen.chatId ) // the composer left: its draft written now
    conversation_screen.stopBeingSeen() // cleared at once, whatever the status did on the way out
    if( pluginActionsModel.chatId === conversation_screen.chatId )
      pluginActionsModel.chatId = 0
    conversation_screen.stopTyping()
    conversation_screen.stopRecordingIndicator()
    // The search is this screen's: it does not outlive it (another chat's screen has already cleared it).
    if( chatMessageListModel.chatId === conversation_screen.chatId )
      chatMessageListModel.searchText = ""
  }

  // The chat changes place: out of the main window, or back to it. The text,
  // its reply, the files waiting, an edit and a voice message recorded go
  // with it (handOver()), and the other window's conversation takes them.
  //
  // **Not in the half second after it got here**: the window opens over the
  // column with its icon where the pointer is, and a double press would open
  // it and close it at once, as if nothing had happened.
  //
  // A message leaving is waited for: refused, its text is still here to carry.
  property bool placeChangeWaiting: false
  readonly property string placeChangeBlockedText: conversation_screen.recordingVoiceMessage
                                                   ? qsTr( "Finish the voice message you are recording first." ) : ""
  Timer
  {
    id: place_settle_timer
    interval: 500
  }

  function changePlace()
  {
    if( conversation_screen.moved || place_settle_timer.running )
      return
    if( conversation_screen.placeChangeBlockedText.length > 0 )
    {
      chat_place_button.confirm( conversation_screen.placeChangeBlockedText )
      return
    }
    if( chatMessageListModel.sendPending )
    {
      conversation_screen.placeChangeWaiting = true
      return
    }
    conversation_screen.StackView.view.placeChangeRequested( conversation_screen )
  }

  Connections
  {
    target: chatMessageListModel
    enabled: conversation_screen.placeChangeWaiting
    function onSendPendingChanged()
    {
      if( chatMessageListModel.sendPending )
        return
      conversation_screen.placeChangeWaiting = false
      Qt.callLater( conversation_screen.changePlace ) // after the answer itself, which empties the composer
    }
  }

  /** All this conversation is and its composer holds, for the same chat's in another window; from here on nothing here is the chat's. */
  function handOver()
  {
    conversation_screen.stopTyping()
    conversation_screen.resetVoicePreviewPlayer()
    const held = {
      text: message_text_area.text,
      cursorPosition: message_text_area.cursorPosition,
      mentionHints: conversation_screen.mentionHints,
      state: chatMessageListModel.composerState(), // the reply, the message being edited
      editing: conversation_screen.editing,
      textBeforeEdit: conversation_screen.textBeforeEdit,
      stagedFiles: conversation_screen.stagedFiles,
      voicePreviewReady: conversation_screen.voicePreviewReady,
      voicePreviewToken: conversation_screen.voicePreviewToken,
      voicePreviewDurationMs: conversation_screen.voicePreviewDurationMs,
      voicePreviewWaveform: conversation_screen.voicePreviewWaveform
    }
    conversation_screen.moved = true
    conversation_screen.stopBeingSeen()
    conversation_screen.editing = false
    conversation_screen.stagedFiles = []
    conversation_screen.clearVoicePreview()
    chatMessageListModel.chatId = 0 // its draft written; its rows are the other window's now
    return { chatId: conversation_screen.chatId, chatTitle: conversation_screen.chatTitle, chatColorHex: conversation_screen.chatColorHex,
             chatAvatarVersion: conversation_screen.chatAvatarVersion, composer: held }
  }

  // The other side of handOver(). Array.from(): what came through C++ only looks like an array.
  function takeOver( held )
  {
    conversation_screen.textBeforeEdit = held.textBeforeEdit
    conversation_screen.editing = held.editing
    chatMessageListModel.takeComposerState( held.state )
    message_text_area.text = held.text
    message_text_area.cursorPosition = held.cursorPosition
    conversation_screen.mentionHints = Array.from( held.mentionHints )
    conversation_screen.stagedFiles = Array.from( held.stagedFiles )
    if( held.voicePreviewReady )
    {
      conversation_screen.voicePreviewToken = held.voicePreviewToken
      conversation_screen.voicePreviewDurationMs = held.voicePreviewDurationMs
      conversation_screen.voicePreviewWaveform = held.voicePreviewWaveform
      conversation_screen.voicePreviewWaveformBars = held.voicePreviewWaveform ? Array.from( new Uint8Array( held.voicePreviewWaveform ) ) : []
      conversation_screen.voicePreviewReady = true
    }
    conversation_screen.composer = null
    place_settle_timer.start()
  }

  // Why a send was refused, said under the composer: the room's own
  // refusals (sendMessage()'s words); anything else leaves the text there
  // to try again, as before.
  function showSendRefusal( refusal )
  {
    if( refusal === "nobodyOnline" )
      conversation_screen.defaultChatNotice = qsTr( "Nobody online can receive this BEEP: it was not sent." )
    else if( refusal === "tooFast" )
      conversation_screen.defaultChatNotice = qsTr( "Wait a moment before the next BEEP" )
    else if( refusal === "tooLong" )
      conversation_screen.defaultChatNotice = qsTr( "Too long for a BEEP: it was not sent." )
  }

  // The room's pause after a BEEP of ours: Send dims until it ends.
  function startDefaultChatPause()
  {
    if( !conversation_screen.isDefaultChat )
      return
    default_chat_pause_timer.interval = appController.defaultChatSendPauseMsecs()
    conversation_screen.defaultChatPausing = true
    default_chat_pause_timer.restart()
  }

  // The picker's tap: the preset goes as a message of its own, judged as
  // Send; the composer's text, the draft and a reply stay as they are. A
  // refusal keeps the picker open, the reason above it.
  function sendPresetMessage( preset_id )
  {
    if( conversation_screen.defaultChatPausing )
    {
      conversation_screen.showSendRefusal( "tooFast" )
      return
    }
    if( chatMessageListModel.sendPending )
      return
    chatMessageListModel.sendPresetMessage( preset_id ) // Core's answer: takeSendAnswer()
  }

  // Core's answer to a send of this chat: a refusal keeps everything and
  // says why; a message sent empties the composer, a preset closes its
  // picker, and either starts the room's pause.
  function takeSendAnswer( what, refusal )
  {
    if( what !== "message" && what !== "preset" )
      return
    if( refusal.length > 0 )
    {
      conversation_screen.showSendRefusal( refusal )
      return
    }
    if( what === "message" )
    {
      message_text_area.clear()
      conversation_screen.mentionHints = []
      conversation_screen.closeEmojiPickerAfterSend()
    }
    else
    {
      conversation_screen.defaultChatNotice = ""
      preset_message_picker.close()
    }
    conversation_screen.startDefaultChatPause()
  }

  Connections
  {
    target: chatMessageListModel
    // What one sends is seen, as in WhatsApp and Telegram, also from higher up in the history.
    function onOwnMessageAdded()
    {
      if( chatMessageListModel.chatId !== conversation_screen.chatId )
        return
      message_list_view.readsNewest = true
      message_list_view.positionViewAtBeginning()
    }

    function onSendFinished( what, refusal )
    {
      if( chatMessageListModel.chatId === conversation_screen.chatId )
        conversation_screen.takeSendAnswer( what, refusal )
    }
  }

  /** The preset messages' key: the picker opened, or closed if open; false where there is no composer to hold it. */
  function togglePresetMessages()
  {
    if( !send_row.visible )
      return false
    if( preset_message_picker.opened )
      preset_message_picker.close()
    else
    {
      conversation_screen.closeMentionList()
      preset_message_picker.open( "" )
    }
    return true
  }

  // The search inside this chat (ChatMessageListModel's search): the banner
  // under the header, opened by the header's magnifier, "Search" in "Chat
  // options" or Ctrl+F (Shell.showSearch() asks this screen first).
  property bool chatSearchOpen: false

  /** Ctrl+F's answer here: the banner opened, or its field taken again with its text selected; true -- a conversation always searches its own history. */
  function revealChatSearch()
  {
    conversation_screen.chatSearchOpen = true
    chat_search_field.forceActiveFocus()
    chat_search_field.selectAll()
    return true
  }

  /** Closes the banner: its text, and the search with it, go too; the composer takes the keyboard back. */
  function closeChatSearch()
  {
    conversation_screen.chatSearchOpen = false
    chat_search_field.text = ""
    conversation_screen.focusComposer()
  }

  /** The banner's counter in words: nothing below three characters, "Searching..." and "No match" before the first, the place among the matches after -- with "..." while the history is still read. */
  function chatSearchCounterText()
  {
    if( !chatMessageListModel.searchValid )
      return ""
    if( chatMessageListModel.searchMatchCount === 0 )
      return chatMessageListModel.searchScanning ? qsTr( "Searching..." ) : qsTr( "No match" )
    if( chatMessageListModel.searchScanning )
      //: The current match's place among those found so far, while the chat's history is still being read: "2 of 14...".
      return qsTr( "%1 of %2..." ).arg( chatMessageListModel.searchMatchPosition ).arg( chatMessageListModel.searchMatchCount )
    //: The current match's place among all of them, the chat's whole history read: "2 of 37".
    return qsTr( "%1 of %2" ).arg( chatMessageListModel.searchMatchPosition ).arg( chatMessageListModel.searchMatchCount )
  }

  // A search typed as if by the person: the banner opened, the text written
  // anew (so the pause and "Searching..." come again), the field focused.
  property string searchAsked: ""
  onSearchAskedChanged:
  {
    if( conversation_screen.searchAsked.length === 0 )
      return
    conversation_screen.revealChatSearch()
    chat_search_field.text = ""
    chat_search_field.text = conversation_screen.searchAsked
    conversation_screen.searchAsked = "" // asked again, it searches again
  }
  // ...and that many older matches gone to once the history is read, as the up arrow would.
  property int olderMatchesAsked: 0
  onOlderMatchesAskedChanged: conversation_screen.stepToAskedMatches()
  function stepToAskedMatches()
  {
    if( conversation_screen.olderMatchesAsked <= 0 || chatMessageListModel.searchScanning || !chatMessageListModel.searchValid )
      return
    const steps = conversation_screen.olderMatchesAsked
    conversation_screen.olderMatchesAsked = 0
    for( let step = 0; step < steps; ++step )
      chatMessageListModel.goToSearchMatch( true )
  }

  /** The composer takes the keyboard focus, if this screen is still on screen. */
  function focusComposer()
  {
    if( conversation_screen.visible )
      message_text_area.forceActiveFocus()
  }

  /**
   * Something landed in the strip: on a computer the next letters are its message. **Deliberately not on a phone**, where
   * the focus opens the keyboard over the picture just put there: it opens when the field is tapped. A keyboard already
   * open stays.
   */
  function focusComposerAfterStaging()
  {
    if( !conversation_screen.softKeyboard )
      conversation_screen.focusComposer()
  }

  // On top of its stack again -- Back from the chat's information, or
  // Delete conversation there -- the composer takes the keyboard back, as
  // at the open: the next letters are a message. Desktop only, for the
  // open's reason (a phone's soft keyboard). **Deliberately deferred**: the
  // screen that leaves, and its dialog closing, give their own focus back
  // first. The search banner open keeps what it has: the person was
  // searching, not writing.
  StackView.onActivated:
  {
    if( conversation_screen.isDesktop && !conversation_screen.chatSearchOpen )
      Qt.callLater( conversation_screen.focusComposer )
  }

  // MessageActionsPopup.qml's Edit, through MessageBubble.qml: the
  // composer takes the message's text, the edit banner shows, Enter saves.
  function startEditing( message_uuid )
  {
    const saved_text = conversation_screen.editing ? conversation_screen.textBeforeEdit : message_text_area.text
    const text = chatMessageListModel.startEdit( message_uuid )
    if( text.length === 0 )
      return
    conversation_screen.textBeforeEdit = saved_text
    conversation_screen.editing = true
    message_text_area.text = text
    message_text_area.cursorPosition = message_text_area.length
    conversation_screen.focusComposer()
  }

  Connections
  {
    target: chatMessageListModel
    function onEditChanged()
    {
      if( chatMessageListModel.editActive || !conversation_screen.editing )
        return
      conversation_screen.editing = false
      message_text_area.text = conversation_screen.textBeforeEdit
      message_text_area.cursorPosition = message_text_area.length
    }
    function onChangeMissedLegacyPeers( names, count, is_delete )
    {
      //: %1 names the 5.x users the edit or the deletion did not reach.
      conversation_screen.legacyChangeNotice = qsTr( "Not changed for %1: a 5.x client cannot edit or delete a message." ).arg( names )
    }
  }

  Component.onCompleted:
  {
    chatMessageListModel.chatId = conversation_screen.chatId
    chatMessageListModel.cancelEdit() // one another screen left behind: this composer does not hold its text
    // A draft per chat: the text left unsent comes back, the caret at its
    // end; its reply comes back with the history (ChatMessageListModel).
    conversation_screen.restoringDraft = true
    if( conversation_screen.composer )
    {
      conversation_screen.takeOver( conversation_screen.composer )
    }
    else
    {
      message_text_area.text = chatMessageListModel.draftText()
      message_text_area.cursorPosition = message_text_area.length
      if( conversation_screen.inOwnWindow )
        place_settle_timer.start() // opened from the list's menu: over the column all the same
    }
    conversation_screen.restoringDraft = false
    conversation_screen.refreshGroupFields()
    // Desktop only: on a phone, focusing the composer opens the soft
    // keyboard over a chat the user may only want to read -- it opens when
    // they tap the field, as in any mobile messenger. **Deliberately
    // deferred**: here the screen is not in the window yet, and a chat
    // opened from another tab (Users) shows the Chats tab first, which
    // gives its own old focus back a moment later (TabPane.qml); queued
    // after that, the composer keeps it.
    if( conversation_screen.isDesktop )
    {
      message_text_area.forceActiveFocus()
      Qt.callLater( conversation_screen.focusComposer )
    }

    // Covers a genuine open and a re-open of an already-open chat
    // alike -- debounced through mark_read_settle_timer below
    // since layout needs a moment to stabilize before indexAt()
    // reflects reality.
    mark_read_settle_timer.restart()
  }

  Connections
  {
    target: chatListModel
    function onDataChanged() { conversation_screen.refreshGroupFields() }
    function onModelReset() { conversation_screen.refreshGroupFields() }
  }

  // The full reaction picker behind MessageActionsPopup.qml's "+" --
  // one per screen, not one per bubble, opened through
  // message_list_view.pickReaction(). Centered and modal: the pill that
  // asked for it is already gone, so there is no bubble-relative spot
  // left worth hugging.
  EmojiPicker
  {
    id: reaction_emoji_picker

    property string messageUuid: ""

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    closeOnPick: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onEmojiPicked: ( emoji ) => chatMessageListModel.toggleReaction( reaction_emoji_picker.messageUuid, emoji )
  }

  // The chat's own tinted ground behind the message list, and the
  // composer bar's chrome under everything below the list (send_row, the
  // reply/copied/selection banners, the voice-error hint) -- painted here,
  // under the ColumnLayout, so the layout's own children stay as they are.
  Rectangle
  {
    id: chat_background
    anchors.fill: parent
    color: theme.chatBackgroundColor
  }

  Rectangle
  {
    objectName: "composerGround"
    x: 0
    width: parent.width
    y: chat_column.y + message_list_view.y + message_list_view.height // the column starts lower in a low page (low_room)
    height: parent.height - y
    color: theme.headerColor

    Rectangle
    {
      height: 1
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.top: parent.top
      color: theme.dividerColor
    }
  }

  // A phone on its side, its keyboard open: what waits in the strip goes on
  // one line, then the header goes, and the field stays. Counted on what does
  // not follow the stage: the header's own margin over it would.
  LowRoom
  {
    id: low_room
    readonly property real chatLine: 40 // of the list, or the header goes
    readonly property real header: Math.max( header_identity_row.implicitHeight, theme.touchTargetSize ) + 16
    // All the rest of the column: the banners, the lines over the field, none of them hidden.
    readonly property real others: chat_column.implicitHeight - ( header_bar.visible ? header_bar.implicitHeight : 0 )
                                   - ( staged_strip.visible ? staged_strip.implicitHeight : 0 ) - ( send_row.visible ? send_row.implicitHeight + 16 : 0 )
    readonly property real fieldAtOneLine: send_row.visible ? Math.max( theme.touchTargetSize, send_row.singleLineHeight + message_text_area.topPadding + message_text_area.bottomPadding + 16 ) + 16 : 0
    height: conversation_screen.height - chat_background.SafeArea.margins.top - chat_background.SafeArea.margins.bottom
    needed: header + others + staged_strip.fullHeight + fieldAtOneLine + chatLine
    neededShorter: needed - staged_strip.fullHeight + staged_strip.compactHeight
  }

  // The bottom margin keeps the composer (send_row, the recording bar that
  // replaces it, the strips above it) clear of the home indicator / gesture
  // handle when this screen reaches the bottom edge -- zero while Shell's
  // TabBar sits underneath. The composer chrome Rectangle above is sized to
  // the screen's own bottom, so headerColor still runs to the edge. Read on
  // chat_background, a full-size sibling, never on conversation_screen:
  // header_bar reads its own SafeArea, and an ancestor reading one leaves
  // it stuck at zero on a pushed screen (Shell.qml's shell_safe_area).
  ColumnLayout
  {
    id: chat_column
    objectName: "chatColumn"
    // **The field last to go**: with the header away and still no room, banners included, the column passes the top edge and not the bottom one.
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    height: low_room.stage < 2 ? parent.height - anchors.bottomMargin
                               : Math.max( low_room.height, chat_column.implicitHeight )
    anchors.bottomMargin: chat_background.SafeArea.margins.bottom
    spacing: 0

    // The pushed-screen header: back chevron, the chat's avatar, its title
    // over a live subtitle (headerSubtitleText), on theme.headerColor with
    // a 1px divider.
    Rectangle
    {
      id: header_bar
      objectName: "conversationHeader"
      Layout.fillWidth: true
      visible: low_room.stage < 2
      // Grows by the top safe-area inset when topmost, as PageHeader.qml.
      readonly property real naturalHeight: Math.max( header_identity_row.implicitHeight, theme.touchTargetSize ) + 16 + header_bar.SafeArea.margins.top
      // Beside the list, at least the list's title part: its strip's top line is this header's bottom line (ScreenHeader.qml).
      readonly property real alignedHeight: conversation_screen.StackView.view && conversation_screen.StackView.view.besideList
                                            ? ( conversation_screen.StackView.view.listHeaderHeight ?? 0 ) : 0
      implicitHeight: Math.max( header_bar.naturalHeight, header_bar.alignedHeight )
      color: theme.headerColor

      Rectangle
      {
        height: 1
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        color: theme.dividerColor
      }

      RowLayout
      {
        anchors.fill: parent
        anchors.leftMargin: 4
        anchors.rightMargin: 12
        anchors.topMargin: header_bar.SafeArea.margins.top
        spacing: 6

        // Hidden at the root of the right column on a wide window: there is
        // nothing under it to go back to -- the list is right there beside it.
        // Over the list on a narrow window, back closes the column.
        //
        // WhatsApp's "< 3": the messages waiting in the other chats beside
        // the chevron, so the person knows something waits without leaving
        // -- the Chats badge's number without this chat's own, drawn by
        // IconButton's count. Read through totalUnreadCount so the binding
        // follows its signal.
        IconButton
        {
          id: back_button
          objectName: "conversationBackButton"
          readonly property int otherUnreadCount: chatListModel.totalUnreadCount > 0 ? chatListModel.unreadCountOutside( conversation_screen.chatId ) : 0
          visible: conversation_screen.StackView.view ? conversation_screen.StackView.index > 0 || conversation_screen.StackView.view.rootHasBack
                                                        || conversation_screen.StackView.view.rootBackChatId === conversation_screen.chatId
                                                      : true
          name: "back"
          mirrorInRtl: true
          count: otherUnreadCount
          //: The chat's Back with the messages waiting in the other chats beside it; %n is how many.
          text: otherUnreadCount > 0 ? qsTr( "Back, %n unread", "", otherUnreadCount ) : qsTr( "Back" )
          onClicked: conversation_screen.StackView.view.back()
        }

        // Tappable into profile/group info -- private chat opens the
        // peer's ContactDetailScreen.qml (userId == chatId, see
        // ContactsScreen.qml's own comment on why no translation is
        // needed); a CustomGroup opens GroupDetailScreen.qml; BEEP, while
        // somebody is reachable, the people a BEEP reaches now
        // (DefaultChatPeopleScreen.qml). Avatar and title are one control
        // rather than two, so tapping either half of the header opens the
        // same screen.
        //
        // **One control for a screen reader too**: the chat's title is its
        // name and the line under it ("Online", "%n reachable people", the
        // member count) its description, read together as the eye reads
        // them; the labels inside stay silent so nothing is said twice.
        // BEEP's header with nobody reachable opens nothing, so there it is
        // plain text the Tab key passes by.
        AbstractButton
        {
          id: header_identity_button
          objectName: "headerIdentityButton"
          readonly property bool opensSomething: !conversation_screen.isDefaultChat || appController.defaultChatReach > 0
          Layout.fillWidth: true
          Layout.preferredHeight: Math.max( theme.touchTargetSize, header_identity_row.implicitHeight ) // the platform's tap, the row centred in it
          padding: 0
          focusPolicy: header_identity_button.opensSomething ? Qt.StrongFocus : Qt.NoFocus
          hoverEnabled: false
          background: null
          Accessible.role: header_identity_button.opensSomething ? Accessible.Button : Accessible.StaticText
          Accessible.name: conversation_screen.headerTitle
          //: Said first by a screen reader on a group's row and header, before the rest of what it reads.
          Accessible.description: ( conversation_screen.isCustomGroup ? qsTr( "Group." ) + " " : "" )
                                  + conversation_screen.headerSubtitleLine
          Accessible.focusable: header_identity_button.opensSomething
          Accessible.onPressAction: header_identity_button.clicked()
          Keys.onReturnPressed: header_identity_button.clicked()
          Keys.onEnterPressed: header_identity_button.clicked()
          onClicked:
          {
            if( !header_identity_button.opensSomething )
              return
            if( conversation_screen.isDefaultChat )
              conversation_screen.StackView.view.push( Qt.resolvedUrl( "DefaultChatPeopleScreen.qml" ), {} )
            else if( conversation_screen.isCustomGroup )
              conversation_screen.StackView.view.push(
                Qt.resolvedUrl( "GroupDetailScreen.qml" ),
                { groupId: conversation_screen.chatId } )
            else
              conversation_screen.StackView.view.push(
                Qt.resolvedUrl( "ContactDetailScreen.qml" ),
                { userId: conversation_screen.chatId } )
          }

          contentItem: RowLayout
          {
            id: header_identity_row
            spacing: 10

            AvatarImage
            {
              objectName: "headerAvatar"
              Layout.preferredWidth: theme.avatarHeaderSize
              Layout.preferredHeight: theme.avatarHeaderSize
              userId: conversation_screen.chatId
              avatarVersion: conversation_screen.chatAvatarVersion
              displayName: conversation_screen.chatTitle
              colorHex: conversation_screen.chatColorHex
              desaturated: conversation_screen.headerGrey
              Accessible.ignored: true

              BluetoothBadge
              {
                side: 16
                visible: conversation_screen.headerOverBluetooth || conversation_screen.headerNearby
                outlined: conversation_screen.headerNearby
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.rightMargin: -2
                anchors.bottomMargin: -2
              }
            }

            ColumnLayout
            {
              Layout.fillWidth: true
              spacing: 1

              RowLayout
              {
                Layout.fillWidth: true
                spacing: 8

                // The title, then the tag right after its text, then the
                // filler Item taking the rest (an over-long title still
                // elides, the filler shrinks first).
                PlainLabel
                {
                  // Free to shrink (so a long title elides instead of running
                  // under the bell) but never wider than its text, so the tag
                  // stays right after it. **Deliberately not a cap from
                  // parent.width**: the row's width is what this layout
                  // itself decides, and binding to it made Qt Quick Layouts
                  // abort a recursive rearrange. Ceiled: the layout floors a
                  // fractional width, which would elide a title that fits.
                  objectName: "headerTitle"
                  Layout.fillWidth: true
                  Layout.maximumWidth: Math.ceil( implicitWidth )
                  text: conversation_screen.headerTitle
                  elide: Text.ElideRight
                  font.bold: true
                  font.pointSize: theme.fontSizeBody + 1
                  color: theme.textPrimaryColor
                  Accessible.ignored: true
                }

                // The "5.x" tag of a legacy peer (isLegacyPeer), the list
                // rows' own; by touch the note at the top of the chat
                // (legacy_chip) says what its tooltip says.
                LegacyTag
                {
                  id: header_legacy_tag
                  visible: conversation_screen.isLegacyPeer
                  personName: conversation_screen.chatTitle
                  version: conversation_screen.legacyVersion
                  preNative: conversation_screen.legacyPreNative
                  tooOld: conversation_screen.legacyTooOld
                }

                Item { Layout.fillWidth: true }
              }

              RowLayout
              {
                Layout.fillWidth: true
                visible: header_subtitle.text.length > 0
                spacing: 4

                // Nearby over Bluetooth: the glyph says it too, not the colour alone.
                Icon
                {
                  visible: conversation_screen.headerNearby
                  name: "bluetooth"
                  size: 14
                  color: theme.accentColor
                  Accessible.ignored: true
                }

                PlainLabel
                {
                  id: header_subtitle
                  Layout.fillWidth: true
                  objectName: "headerSubtitle"
                  text: conversation_screen.headerSubtitleLine
                  horizontalAlignment: Text.AlignLeft // leading edge, under the title, whatever the text's own script
                  elide: Text.ElideRight
                  font.pointSize: theme.fontSizeCaption
                  font.weight: conversation_screen.headerNearby ? Font.Medium : Font.Normal
                  // The status's colour only while the line is its word: someone typing says so in the usual colour.
                  color: conversation_screen.headerNearby ? theme.accentColor
                       : conversation_screen.typingBannerText().length === 0 ? PresenceText.wordColor( conversation_screen.headerPresence, theme )
                       : theme.textSecondaryColor
                  Accessible.ignored: true
                }
              }
            }
          }

          // The keyboard's focus (a tap never gives it), as on the settings rows.
          Rectangle
          {
            objectName: "focusRing"
            visible: header_identity_button.visualFocus
            anchors.fill: parent
            anchors.margins: -2
            radius: 4
            color: "transparent"
            border.width: 2
            border.color: theme.accentColor
          }
        }

        // A mode with a button of its own (a call): one icon per mode the
        // chat's contact may be rung in, private chats only -- the model
        // decides (pluginActionsModel.headerActions). While a live session
        // runs here, while a ring of ours is still out, with no microphone
        // listed (talkBlockedText()), or for someone who is not a Contact,
        // it stays, its name and description say why, and a press says it
        // too instead of ringing. **Deliberately drawn disabled yet enabled**:
        // the disabled colour, as a disabled IconButton's, so a thin glyph
        // reads as unavailable at a glance; enabled, so it keeps focus and a
        // press still says why.
        Repeater
        {
          model: pluginActionsModel.headerActions

          IconButton
          {
            id: header_action_button
            required property var modelData
            readonly property string blockedText: conversation_screen.talkBlockedText( modelData )
            objectName: "headerAction_" + modelData.modeId
            Accessible.description: blockedText // a screen reader hears why before a press
            name: modelData.iconName.length > 0 ? modelData.iconName : "ball"
            text: blockedText.length > 0 ? blockedText : modelData.text
            color: blockedText.length === 0 ? theme.textPrimaryColor : theme.textDisabledColor
            onClicked: conversation_screen.startTalkAction( modelData, header_action_button.blockedText, header_action_button )
          }
        }

        // The search inside this chat: its banner, under the header. In
        // "Chat options" on a window of one column.
        IconButton
        {
          id: chat_search_button
          objectName: "chatSearchButton"
          visible: !conversation_screen.headerCollapsed
          name: "search"
          //: The verb: a button, or the hint of a search field.
          text: qsTr( "Search" )
          onClicked: conversation_screen.revealChatSearch()
        }

        // This chat's own mute: it holds the OS notification only -- the
        // unread count and the chat's place in the list stay. Here for
        // every chat, the chat with everyone included, which has no detail
        // screen of its own.
        IconButton
        {
          id: mute_button
          objectName: "muteChatButton"
          visible: !conversation_screen.headerCollapsed // in "Chat options" on a window of one column
          name: chat_state.muted ? "bell-off" : "bell"
          color: chat_state.muted ? theme.textSecondaryColor : theme.textPrimaryColor
          text: chat_state.muted ? qsTr( "Unmute notifications" ) : qsTr( "Mute notifications" )
          onClicked: chat_state.toggleMuted()
        }

        // This chat under "Archive" or back in the chat list: it leaves the
        // list, its messages stay, and it stays archived when one arrives.
        // In "Chat options" on a window of one column.
        IconButton
        {
          id: archive_button
          objectName: "archiveChatButton"
          visible: !conversation_screen.headerCollapsed && chat_state.canArchive
          name: chat_state.archiveIcon
          text: chat_state.archiveText
          onClicked: chat_state.toggleArchived()
        }

        // Play / Tools: one entry per plugin mode this chat's contact(s) may
        // be invited to, from pluginActionsModel; the button itself is there
        // only while there is something to offer -- an empty plugin folder
        // shows nothing. On a window of one column the same sub-menus are in
        // "Chat options" instead.
        IconButton
        {
          id: plugins_button
          objectName: "pluginsButton"
          visible: !conversation_screen.headerCollapsed && pluginActionsModel.count > 0
          name: "ball"
          text: qsTr( "Mini Apps and tools" )
          onClicked: conversation_screen.popup( "chatOptions" ).openUnder( plugins_button )
        }

        // "Chat options", a window of one column's: what does not fit
        // beside the bell -- archive, the Play / Tools sub-menus. A list of
        // entries, each with its own visibility; the button is there only
        // while one of them is. BEEP's on every window: its header opens no
        // information screen, so its Delete conversation is here.
        IconButton
        {
          id: chat_options_button
          objectName: "chatOptionsButton"
          visible: ( conversation_screen.headerCollapsed || conversation_screen.isDefaultChat || pluginActionsModel.communicationActions.length > 0 )
                   && conversation_screen.chatOptionsOffered
          name: "more"
          text: qsTr( "Chat options" )
          onClicked: conversation_screen.popup( "chatOptions" ).openUnder( chat_options_button )
        }

        // The chat out of the main window, or back to it: always the last of
        // the header, in both windows, so that the one who pressed it by
        // mistake finds the way back under the pointer. **It stays on a
        // narrow window too**, where search, mute and archive go into "Chat
        // options": in a chat's own window it is the way back. Drawn
        // disabled yet pressable while a voice message is recorded, as a
        // blocked call: a press says why.
        IconButton
        {
          id: chat_place_button
          objectName: "chatPlaceButton"
          visible: conversation_screen.inOwnWindow || ( chatWindows !== null && chatWindows.enabled )
          name: conversation_screen.inOwnWindow ? "window-attach" : "window-detach"
          mirrorInRtl: true
          color: conversation_screen.placeChangeBlockedText.length === 0 ? theme.textPrimaryColor : theme.textDisabledColor
          text: conversation_screen.inOwnWindow
            //: The button that takes a chat's own window back into the main one: the verb to join again, as the opposite of "Detach".
            ? qsTr( "Attach: bring this chat back to the main window" )
            //: The button that takes a chat out of the main window, into a window of its own.
            : qsTr( "Detach: open this chat in its own window" )
          Accessible.description: conversation_screen.placeChangeBlockedText
          onClicked: conversation_screen.changePlace()
        }

        // One menu for both buttons: on a wide window the ball's (Play,
        // Tools), on a narrow one "Chat options" (archive too).
        Component
        {
          id: chat_options_menu_component

          HeaderMenu
          {
            id: chat_options_menu
            objectName: "chatOptionsMenu"

            /** Each entry: whether it shows now. Play and Tools are re-read on each open: the lists are plain invokable values. */
            readonly property bool searchEntry: conversation_screen.headerCollapsed
            readonly property bool muteEntry: conversation_screen.headerCollapsed
            readonly property bool archiveEntry: conversation_screen.headerCollapsed && chat_state.canArchive
            readonly property bool deleteEntry: conversation_screen.isDefaultChat

            // Below the header bar, its trailing edge on the button's -- never at the pointer, never over the icons.
            // A Popup's x is never mirrored and a Popup has no LayoutMirroring of its own (Qt refuses one on a
            // non-Item): the button's, an Item under the window's, says which edge is the trailing one.
            function openUnder( button )
            {
              chat_options_menu.parent = button
              chat_options_menu.x = Qt.binding( () => button.LayoutMirroring.enabled ? 0 : button.width - chat_options_menu.width )
              chat_options_menu.y = header_bar.mapToItem( button, 0, header_bar.height ).y
              chat_options_menu.open()
            }

            // A finger's height on a phone (the menu's touch target), a card menu's own elsewhere.
            readonly property int entryPadding: formFactor.isPhone ? 15 : 8

            width: conversation_screen.headerMenuWidth( chat_options_menu )
            // Play's and Tools' own rows: made by the menu, drawn as its other entries.
            delegate: CardMenuItem
            {
              topPadding: chat_options_menu.entryPadding
              bottomPadding: chat_options_menu.entryPadding
            }

            // An entry that is not offered is hidden, not shown empty: a
            // sub-menu's row is the one the menu's delegate made for it
            // (itemAt), given here the plugin glyph of the button it
            // stands for.
            function showEntry( item, shown, icon_name )
            {
              if( icon_name )
                item.iconName = icon_name
              item.visible = shown
              item.height = shown ? item.implicitHeight : 0
            }
            onAboutToShow:
            {
              // The ways to talk sit between the archive and Play: the entries after them move down by their count.
              const after_talk = pluginActionsModel.communicationActions.length
              showEntry( chat_options_menu.itemAt( 0 ), chat_options_menu.searchEntry, "" )
              showEntry( chat_options_menu.itemAt( 1 ), chat_options_menu.muteEntry, "" )
              showEntry( chat_options_menu.itemAt( 2 ), chat_options_menu.archiveEntry, "" )
              showEntry( chat_options_menu.itemAt( 3 + after_talk ), pluginActionsModel.gameActions.length > 0, "ball" )
              showEntry( chat_options_menu.itemAt( 4 + after_talk ), pluginActionsModel.toolActions.length > 0, "ball" )
              showEntry( chat_options_menu.itemAt( 5 + after_talk ), chat_options_menu.deleteEntry, "" )
            }

            // The search, first: the header's magnifier on a wide window.
            CardMenuItem
            {
              objectName: "chatSearchEntry"
              topPadding: chat_options_menu.entryPadding
              bottomPadding: chat_options_menu.entryPadding
              //: The verb: a button, or the hint of a search field.
              text: qsTr( "Search" )
              iconName: "search"
              onTriggered: conversation_screen.revealChatSearch()
            }

            // The bell's entry says the state, never the action: the bell and
            // "Notifications on", the struck bell and "Notifications off" -- the subtitle's words; a
            // tap turns it over. No check box: every entry's icon in one column. A screen reader
            // hears one fixed name and the state, "Notifications, checked", never two words at odds.
            CardMenuItem
            {
              id: mute_entry
              objectName: "muteChatEntry"
              topPadding: chat_options_menu.entryPadding
              bottomPadding: chat_options_menu.entryPadding
              //: The "Chat options" entry while this chat's notifications are on; a tap turns them off.
              text: !chat_state.muted ? qsTr( "Notifications on" ) : qsTr( "Notifications off" )
              iconName: chat_state.muted ? "bell-off" : "bell"
              //: The spoken name of the "Chat options" entry that turns this chat's notifications on and off.
              Accessible.name: qsTr( "Notifications" )
              checkable: true // its own state, the one Windows hears; the owner decides the choice, so a tap's own turn is undone
              checked: !chat_state.muted
              onToggled: toggle()
              onTriggered: chat_state.toggleMuted()
            }

            CardMenuItem
            {
              objectName: "archiveChatEntry"
              topPadding: chat_options_menu.entryPadding
              bottomPadding: chat_options_menu.entryPadding
              text: chat_state.archiveText
              iconName: chat_state.archiveIcon
              onTriggered: chat_state.toggleArchived()
            }

            // The ways to talk without a header button (the screen share): one
            // entry each, by the mode's name and icon. While it cannot start
            // (a live session here, a ring of ours out) it stays, its icon
            // drawn disabled and its label the reason, and a press says it
            // too -- as the call's button.
            Instantiator
            {
              model: pluginActionsModel.communicationActions
              delegate: CardMenuItem
              {
                id: talk_entry
                required property var modelData
                readonly property string blockedText: conversation_screen.talkBlockedText( modelData )
                objectName: "chatOptionsAction_" + modelData.modeId
                Accessible.description: blockedText
                topPadding: chat_options_menu.entryPadding
                bottomPadding: chat_options_menu.entryPadding
                text: blockedText.length > 0 ? blockedText : modelData.name
                iconName: modelData.iconName.length > 0 ? modelData.iconName : "ball"
                muted: blockedText.length > 0
                unavailable: blockedText.length > 0
                onTriggered: conversation_screen.startTalkAction( modelData, blockedText, chat_options_button ) // the menu is closing: its button says it
              }
              onObjectAdded: ( index, object ) => chat_options_menu.insertItem( 3 + index, object )
              onObjectRemoved: ( index, object ) => chat_options_menu.removeItem( object )
            }

            HeaderMenu
            {
              id: play_menu
              objectName: "playMenu"
              width: conversation_screen.headerMenuWidth( play_menu )
              title: qsTr( "Mini Apps", "the menu of the Mini Apps this chat can start, beside Tools" )

              Instantiator
              {
                model: pluginActionsModel.gameActions
                delegate: AppMenuItem
                {
                  required property var modelData
                  appAction: modelData
                  topPadding: chat_options_menu.entryPadding
                  bottomPadding: chat_options_menu.entryPadding
                }
                onObjectAdded: ( index, object ) => play_menu.insertItem( index, object )
                onObjectRemoved: ( index, object ) => play_menu.removeItem( object )
              }
            }

            HeaderMenu
            {
              id: tools_menu
              objectName: "toolsMenu"
              width: conversation_screen.headerMenuWidth( tools_menu )
              title: qsTr( "Tools" )

              Instantiator
              {
                model: pluginActionsModel.toolActions
                delegate: AppMenuItem
                {
                  required property var modelData
                  appAction: modelData
                  topPadding: chat_options_menu.entryPadding
                  bottomPadding: chat_options_menu.entryPadding
                }
                onObjectAdded: ( index, object ) => tools_menu.insertItem( index, object )
                onObjectRemoved: ( index, object ) => tools_menu.removeItem( object )
              }
            }

            // BEEP's Delete conversation, last and in the danger colour as on
            // a chat's information screen; it asks first.
            CardMenuItem
            {
              objectName: "deleteConversationEntry"
              topPadding: chat_options_menu.entryPadding
              bottomPadding: chat_options_menu.entryPadding
              text: qsTr( "Delete conversation" )
              iconName: "trash"
              destructive: true
              onTriggered: conversation_screen.popup( "deleteConversation" ).open()
            }
          }
        }
      }
    }

    // The search inside this chat -- right under the header, on its colour
    // and with its divider: the field, the counter, the previous (older)
    // and next (newer) match, close. Tab goes field, up, down, close, as
    // the eye reads them. The model searches; this says where it stands
    // and moves the view to the current match.
    Rectangle
    {
      id: chat_search_bar
      objectName: "chatSearchBar"
      Layout.fillWidth: true
      visible: conversation_screen.chatSearchOpen
      implicitHeight: visible ? chat_search_row.implicitHeight + 12 : 0
      color: theme.headerColor

      /** What the counter last said to a screen reader: the first match and the end of the read are announced, never each batch. */
      property int announcedCount: 0
      property bool announcedScanning: false

      Rectangle
      {
        height: 1
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        color: theme.dividerColor
      }

      RowLayout
      {
        id: chat_search_row
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 12
        anchors.rightMargin: 8
        spacing: 4

        // Enter is the previous (older) match, Shift+Enter the next; Up and Down the same; Escape closes.
        SearchField
        {
          id: chat_search_field
          objectName: "chatSearchField"
          Layout.fillWidth: true
          placeholderText: qsTr( "Search in this chat" )
          Accessible.name: qsTr( "Search in this chat" )
          Accessible.description: chat_search_counter.text
          onTextChanged: chatMessageListModel.searchText = chat_search_field.text
          Keys.onReturnPressed: ( event ) => chatMessageListModel.goToSearchMatch( !( event.modifiers & Qt.ShiftModifier ) )
          Keys.onEnterPressed: ( event ) => chatMessageListModel.goToSearchMatch( !( event.modifiers & Qt.ShiftModifier ) )
          Keys.onUpPressed: chatMessageListModel.goToSearchMatch( true )
          Keys.onDownPressed: chatMessageListModel.goToSearchMatch( false )
          Keys.onEscapePressed: conversation_screen.closeChatSearch()
        }

        // Read with the field (its description) and announced, never a stop of its own.
        PlainLabel
        {
          id: chat_search_counter
          objectName: "chatSearchCounter"
          visible: text.length > 0
          text: conversation_screen.chatSearchCounterText()
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          Accessible.ignored: true
        }

        // Older: enabled while an older one is known, or may still be found; an arrow at its end is greyed.
        IconButton
        {
          objectName: "chatSearchPrevious"
          name: "chevron-up"
          text: qsTr( "Previous match" )
          enabled: chatMessageListModel.searchMatchCount > 0
                   && ( chatMessageListModel.searchMatchPosition < chatMessageListModel.searchMatchCount || chatMessageListModel.searchScanning )
          onClicked: chatMessageListModel.goToSearchMatch( true )
        }

        IconButton
        {
          objectName: "chatSearchNext"
          name: "chevron-down"
          text: qsTr( "Next match" )
          enabled: chatMessageListModel.searchMatchPosition > 1
          onClicked: chatMessageListModel.goToSearchMatch( false )
        }

        IconButton
        {
          objectName: "chatSearchClose"
          name: "close"
          text: qsTr( "Close search" )
          onClicked: conversation_screen.closeChatSearch()
        }
      }

      Connections
      {
        target: chatMessageListModel
        function onSearchChanged()
        {
          const count = chatMessageListModel.searchMatchCount
          const scanning = chatMessageListModel.searchScanning
          const first_match = chat_search_bar.announcedCount === 0 && count > 0
          const read_ended = chat_search_bar.announcedScanning && !scanning && chatMessageListModel.searchValid
          if( chat_search_bar.visible && ( first_match || read_ended ) )
            chat_search_counter.Accessible.announce( chat_search_counter.text, Accessible.Polite )
          chat_search_bar.announcedCount = count
          chat_search_bar.announcedScanning = scanning
          conversation_screen.stepToAskedMatches()
        }
        // **Deliberately not counted as engagement**, unlike the unread
        // chip's jump: a search looks one message up, it does not read the
        // history, and "Mark all as read" appearing at the first match,
        // with nothing scrolled, looked like a fault. A scroll by hand
        // during a search still counts.
        function onSearchMatchLoaded( row )
        {
          if( row < 0 )
            return
          message_list_view.positionViewAtIndex( row, ListView.Center )
        }
      }
    }

    // The pinned-message bar -- "pinned to the top", literally: above
    // even the "mark all as read" banner below, and persistently
    // visible while scrolling the conversation (unlike the reply
    // banner/selection bar, this isn't gated on any compose-time or
    // multi-select state). Tapping the text jumps to the pinned message
    // via message_list_view's own jumpToMessage(), loading it first when
    // it is older than the rows loaded. The ✕ button unpins outright, no
    // confirmation dialog -- unlike Elimina, unpinning loses nothing (the
    // message itself is untouched), so none is asked for here.
    Rectangle
    {
      id: pinned_message_bar
      objectName: "pinnedMessageBar"
      Layout.fillWidth: true
      visible: chatMessageListModel.hasPinnedMessage
      implicitHeight: visible ? pinned_message_row.implicitHeight + 12 : 0
      color: theme.pinnedBannerColor
      border.color: theme.pinnedBannerBorderColor
      border.width: visible ? 1 : 0

      RowLayout
      {
        id: pinned_message_row
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        Icon
        {
          name: "pin"
          size: 16
          color: theme.textOnHoneyColor
        }

        // A pinned voice note or file: its glyph before the text, same as
        // reply_banner below.
        Icon
        {
          visible: chatMessageListModel.pinnedMessagePreviewIconName.length > 0
          name: chatMessageListModel.pinnedMessagePreviewIconName.length > 0 ? chatMessageListModel.pinnedMessagePreviewIconName : "file"
          size: 14
          color: theme.textOnHoneyColor
        }

        PlainLabel
        {
          id: pinned_message_label
          objectName: "pinnedMessageLabel"
          Layout.fillWidth: true
          elide: Text.ElideRight
          text: chatMessageListModel.pinnedMessagePreviewText
          color: theme.textOnHoneyColor

          MouseArea
          {
            anchors.fill: parent
            onClicked: message_list_view.jumpToMessage( chatMessageListModel.pinnedMessageUuid )
          }
        }

        IconButton
        {
          name: "close"
          color: theme.textOnHoneyColor
          text: qsTr( "Unpin" )
          onClicked: chatMessageListModel.unpinCurrentMessage()
        }
      }
    }

    // A changed E2E key for this private chat's contact
    // (E2EIdentityController). A fixed bar under the header rather than
    // a row in the conversation, so it can't scroll away, and never a
    // popup of its own -- the report arrives whenever the contact
    // connects, and a dialog appearing on its own then invites a
    // distracted tap. Three kinds:
    // - "unconfirmed": a new key accepted automatically in place of another
    //   -- what the person writes to this contact waits until they confirm
    //   it (persisted: back after a restart, no Close);
    // - "changed": a new key already in use (the default, accepted
    //   automatically) -- a neutral note, nothing to decide;
    // - "mismatch": the user turned automatic acceptance off; relaying with
    //   this contact fails until they update the key, which needs a second,
    //   deliberate step (change_key_dialog below);
    // - "rejected": a network-sourced key for a contact verified in person,
    //   already ignored by Core.
    // `presented` on the last two: a direct link proved the other key --
    // someone presented this identity with it. Keyed by chatId, which is
    // the contact's own user id for a private chat; group/Default chat ids
    // never appear in warningsByUserId (VNumbers are unique across users
    // and groups).
    Rectangle
    {
      id: e2e_warning_bar

      readonly property var warning: e2eIdentityController.warningsByUserId[ String( conversation_screen.chatId ) ]
      readonly property string kind: warning !== undefined ? warning.kind : ""
      readonly property bool isNeutral: kind === "changed"
      // **Never more than half of the page**: at the largest text sizes the words alone are higher than a phone, and
      // would push away the header with its Back, or the field. The buttons are always whole; the words get the
      // rest, two lines at least.
      readonly property real wordsHeight: Math.max( e2e_warning_text.font.pixelSize * 3,
                                                    conversation_screen.height / 2 - e2e_warning_buttons.implicitHeight - e2e_warning_column.spacing - 16 )

      Layout.fillWidth: true
      // Layout.preferredHeight, not height: a Layout reads a plain height
      // only once, at creation, as a fallback preferred size -- this bar is
      // usually created hidden, so the layout would keep it 0px tall and lay
      // message_list_view over its buttons, swallowing every click.
      Layout.preferredHeight: visible ? e2e_warning_column.implicitHeight + 16 : 0
      visible: kind !== ""
      color: isNeutral ? theme.infoBannerColor : theme.warningBannerColor
      border.color: isNeutral ? theme.infoBannerBorderColor : theme.warningBannerBorderColor
      border.width: visible ? 1 : 0

      ColumnLayout
      {
        id: e2e_warning_column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8
        spacing: 6

        RowLayout
        {
          Layout.fillWidth: true
          spacing: 8

          Icon
          {
            Layout.alignment: Qt.AlignTop
            name: e2e_warning_bar.isNeutral ? "lock" : "alert"
            size: 18
            color: e2e_warning_bar.isNeutral ? theme.accentColor : theme.warningColor
          }

          // The words scroll in what the bar's half of the page leaves them, a scroll bar always beside them: on a
          // phone too, whose own shows only while it moves, a line cut at the edge would be all that says there is
          // more. Scrolled by the keyboard as well: then a stop of Tab, told whole to a screen reader.
          NoticeBar.HeldPart
          {
            id: e2e_warning_words
            objectName: "keyWarningWords"
            content: e2e_warning_lines
            heightLimit: e2e_warning_bar.wordsHeight
            Layout.preferredHeight: Math.min( e2e_warning_lines.implicitHeight, heightLimit )
            onHeightLimitChanged: measureAgain()

            activeFocusOnTab: overflows
            Accessible.role: Accessible.StaticText
            Accessible.name: e2e_warning_text.text
            Accessible.focusable: overflows
            Accessible.ignored: !overflows

            function scrollTo( y ) { contentY = Math.max( 0, Math.min( y, contentHeight - height ) ) }

            Keys.enabled: overflows
            Keys.onPressed: ( event ) =>
            {
              const line = e2e_warning_text.font.pixelSize * 1.5
              const page = Math.max( line, height - line )
              switch( event.key )
              {
              case Qt.Key_Up: scrollTo( contentY - line ); break
              case Qt.Key_Down: scrollTo( contentY + line ); break
              case Qt.Key_PageUp: scrollTo( contentY - page ); break
              case Qt.Key_PageDown:
              case Qt.Key_Space: scrollTo( contentY + page ); break
              case Qt.Key_Home: scrollTo( 0 ); break
              case Qt.Key_End: scrollTo( contentHeight ); break
              default: return
              }
              event.accepted = true
            }

            Binding
            {
              target: e2e_warning_words.ScrollBar.vertical
              property: "policy"
              value: e2e_warning_words.overflows ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
            }

            ColumnLayout
            {
              id: e2e_warning_lines
              x: LayoutMirroring.enabled ? e2e_warning_words.barRoom : 0 // mirrored, the scroll bar is on the left
              width: e2e_warning_words.width - e2e_warning_words.barRoom

              PlainLabel
              {
                id: e2e_warning_text
                objectName: "keyWarningText"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                Accessible.ignored: e2e_warning_words.overflows // said by what holds it
                onTextChanged:
                {
                  e2e_warning_words.contentY = 0
                  e2e_warning_words.measureAgain()
                }
                text: e2e_warning_bar.kind === "unconfirmed" && e2e_warning_bar.warning.movedToNew
                  //: A colleague known as a BeeBEEP 5.x user now presents a new-generation identity; %1 is their name. Anyone who knows their account could present it.
                  ? qsTr( "%1 moved to the new BeeBEEP. Messages to %1 wait until you confirm it is really %1; if it is not, they keep going to %1's BeeBEEP 5.x." ).arg( conversation_screen.chatTitle )
                  : e2e_warning_bar.kind === "unconfirmed"
                  ? qsTr( "%1's security key has changed. Messages to %1 wait until you confirm." ).arg( conversation_screen.chatTitle )
                  : e2e_warning_bar.kind === "changed"
                  ? qsTr( "%1's security key has changed." ).arg( conversation_screen.chatTitle )
                  : e2e_warning_bar.kind === "rejected" && e2e_warning_bar.warning.presented
                    ? qsTr( "Someone presented %1's identity with another security key. It was ignored: the key verified in person stays in use." ).arg( conversation_screen.chatTitle )
                    : e2e_warning_bar.kind === "rejected"
                      ? qsTr( "A different security key for %1 arrived over the network and was ignored: the key verified in person stays in use." ).arg( conversation_screen.chatTitle )
                      : e2e_warning_bar.kind === "mismatch" && e2e_warning_bar.warning.inPerson
                        ? qsTr( "The security key exchanged in person with %1 doesn't match the one used so far. Earlier messages may not have been private." ).arg( conversation_screen.chatTitle )
                        : e2e_warning_bar.kind === "mismatch" && e2e_warning_bar.warning.presented
                          ? qsTr( "Someone presented %1's identity with another security key. Messages in this chat may come from them. Update the key only if %1 tells you, in person or another way you trust, not in this chat, that they started again on a new device or lost their data." ).arg( conversation_screen.chatTitle )
                          : e2e_warning_bar.kind === "mismatch"
                            ? qsTr( "%1's security key has changed. Until you update it here too, messages with %1 that pass through other users (relay) can't be delivered. Ask %1, in person or another way you trust, not in this chat, whether they started again on a new device or lost their data." ).arg( conversation_screen.chatTitle )
                            : ""
              }
            }

            // The keyboard's focus, inside the words' own edge.
            Rectangle
            {
              parent: e2e_warning_words // over the words, not scrolled with them
              anchors.fill: parent
              visible: e2e_warning_words.activeFocus
              color: "transparent"
              border.color: theme.accentColor
              border.width: 2
              radius: 4
            }
          }
        }

        // Flow, not RowLayout: two buttons with translated labels don't
        // always fit side by side on a phone, and wrap onto a second line
        // instead of pushing past the right edge.
        ButtonFlow
        {
          id: e2e_warning_buttons
          Layout.fillWidth: true
          spacing: 8

          ActionButton
          {
            objectName: "confirmKeyButton"
            visible: e2e_warning_bar.kind === "unconfirmed"
            iconName: "check"
            // The name in the word, never a pronoun; a long one cut in its middle, the button at most the bar's width.
            //: The person confirms the colleague who moved to the new BeeBEEP is really that colleague; %1 is the colleague's name.
            text: !!e2e_warning_bar.warning && e2e_warning_bar.warning.movedToNew ? qsTr( "It's %1" ).arg( conversation_screen.chatTitle ) : qsTr( "Confirm" )
            width: Math.min( implicitWidth, e2e_warning_buttons.width )
            textElide: Text.ElideMiddle
            onClicked: e2eIdentityController.confirmKeyChange( conversation_screen.chatId )
          }

          ActionButton
          {
            objectName: "refuseKeyButton"
            visible: e2e_warning_bar.kind === "unconfirmed" && e2e_warning_bar.warning.movedToNew === true
            iconName: "close"
            //: The person says it is not the colleague: messages keep going to the colleague's BeeBEEP 5.x; %1 is the colleague's name.
            text: qsTr( "Not %1" ).arg( conversation_screen.chatTitle )
            width: Math.min( implicitWidth, e2e_warning_buttons.width )
            textElide: Text.ElideMiddle
            onClicked: e2eIdentityController.refuseKeyChange( conversation_screen.chatId )
          }

          ActionButton
          {
            objectName: "changeKeyButton"
            visible: e2e_warning_bar.kind === "mismatch"
            iconName: "edit"
            text: qsTr( "Update key…" )
            onClicked: conversation_screen.popup( "changeKey" ).open()
          }

          ActionButton
          {
            objectName: "keyNoticeCloseButton"
            visible: e2e_warning_bar.kind !== "unconfirmed" // it waits for an answer: messages are held meanwhile
            iconName: "close"
            text: qsTr( "Close" )
            onClicked: e2e_warning_bar.kind === "mismatch"
              ? e2eIdentityController.keepCurrentKey( conversation_screen.chatId )
              : e2eIdentityController.dismissNotice( conversation_screen.chatId )
          }
        }
      }
    }

    // A new identity bearing the name of a Contact: BeeBEEP asks whether it
    // is the same person, as a line above the messages. Link warns first
    // (link_contact_dialog_component); Keep both is kept, the pair never
    // asked again.
    Rectangle
    {
      id: link_suggestion_bar
      objectName: "linkSuggestionBar"

      Layout.fillWidth: true
      // Layout.preferredHeight, not height: e2e_warning_bar above says why.
      Layout.preferredHeight: visible ? link_suggestion_column.implicitHeight + 16 : 0
      visible: !conversation_screen.isDefaultChat && !conversation_screen.isCustomGroup && conversation_screen.linkSuggestionId > 0
      color: theme.infoBannerColor
      border.color: theme.infoBannerBorderColor
      border.width: visible ? 1 : 0

      ColumnLayout
      {
        id: link_suggestion_column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8
        spacing: 6

        RowLayout
        {
          Layout.fillWidth: true
          spacing: 8

          Icon
          {
            Layout.alignment: Qt.AlignTop
            name: "users"
            size: 18
            color: theme.accentColor
          }

          PlainLabel
          {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            //: Above a chat with someone met now: %1 the name of a contact you already have, which they bear too -- the same person on a new device or after a reinstall?
            text: qsTr( "You already have %1 as a contact: is this the same person?" ).arg( conversation_screen.linkSuggestionName )
          }
        }

        // Flow, not RowLayout: e2e_warning_bar's buttons say why.
        ButtonFlow
        {
          Layout.fillWidth: true
          spacing: 8

          ActionButton
          {
            objectName: "linkSuggestionLinkButton"
            kind: "filled"
            //: Says yes: the person met now is the contact already known; their chats become one.
            text: qsTr( "Link" )
            onClicked:
            {
              const dialog = conversation_screen.popup( "linkContact" )
              dialog.newUserId = conversation_screen.chatId
              dialog.oldUserId = conversation_screen.linkSuggestionId
              dialog.contactName = conversation_screen.linkSuggestionName
              dialog.open()
            }
          }

          ActionButton
          {
            objectName: "linkSuggestionKeepBothButton"
            //: Says no to that question: two separate contacts, never asked again for these two.
            text: qsTr( "Keep both" )
            onClicked: userListModel.keepBoth( conversation_screen.chatId )
          }
        }
      }
    }

    Component
    {
      id: link_contact_dialog_component

      LinkContactDialog
      {
        objectName: "linkContactDialog"
        anchors.centerIn: parent
        width: Math.min( conversation_screen.width * 0.9, 320 )
      }
    }

    Component
    {
      id: change_key_dialog_component

      ConfirmDialog
      {
        id: change_key_dialog
        anchors.centerIn: parent
        width: Math.min( conversation_screen.width * 0.9, 320 )
        heading: qsTr( "Update the security key?" )
        actions: ConfirmAction
        {
          text: qsTr( "Update key" )
          accessibleName: qsTr( "Update the security key of %1" ).arg( conversation_screen.chatTitle )
          onTriggered: e2eIdentityController.acceptNewKey( conversation_screen.chatId )
        }
        modal: true

        PlainLabel
        {
          // availableWidth, not parent.width -- see delete_selected_messages_dialog below.
          width: change_key_dialog.availableWidth
          wrapMode: Text.WordWrap
          text: e2e_warning_bar.kind === "mismatch" && e2e_warning_bar.warning.inPerson
            ? qsTr( "From now on BeeBEEP will use the key exchanged in person with %1." ).arg( conversation_screen.chatTitle )
            : e2e_warning_bar.kind === "mismatch" && e2e_warning_bar.warning.presented
              ? qsTr( "Update it only if you're sure this really is %1: a confirmation written in this chat is not enough, since whoever presented the other key can write here too." ).arg( conversation_screen.chatTitle )
              : qsTr( "Update it only if %1 told you, in person or another way you trust, not in this chat, that they started again on a new device or lost their data." ).arg( conversation_screen.chatTitle )
        }
      }
    }

    // The explicit "mark all as read" action -- a full-width bar under the
    // header rather than a header icon (an earlier iteration), hidden
    // whenever there is nothing worth offering it for. Visibility needs
    // two things: the chat still has unread messages, AND the user has
    // actually engaged with the history (scrolled, or tapped the jump chip
    // below) -- message_list_view's own hasEngagedWithHistory, driven by
    // onContentYChanged, which fires only from a real scroll gesture or
    // from the jump chip's own positionViewAtIndex() call, never from the
    // passive auto-marking that already runs on open (that never moves
    // contentY at all). An earlier attempt derived this purely from
    // ChatMessageListModel::unreadCount()'s own value stream (a high-water
    // mark, resetting whenever the count reached 0) -- reverted:
    // unreadCount() drops one message at a time as each async
    // Core::markMessageRead() round trip completes, including the ones
    // auto-marked on open, so that approach showed the banner immediately
    // on opening any chat with more unread than fits on screen, before the
    // user had done anything at all.
    Rectangle
    {
      Layout.fillWidth: true
      visible: chatMessageListModel.unreadCount > 0 && message_list_view.hasEngagedWithHistory
      implicitHeight: visible ? mark_all_read_row.implicitHeight + 16 : 0
      color: theme.infoBannerColor
      border.color: theme.infoBannerBorderColor
      border.width: visible ? 1 : 0

      RowLayout
      {
        id: mark_all_read_row
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        Icon
        {
          name: "check-double"
          size: 18
          color: theme.accentColor
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          text: qsTr( "Mark all as read" )
          elide: Text.ElideRight
          color: theme.accentColor
          font.bold: true
          font.pixelSize: 13
        }
      }

      MouseArea
      {
        anchors.fill: parent
        onClicked: chatMessageListModel.markAllRead()
      }
    }

    ListView
    {
      id: message_list_view
      objectName: "messageListView"
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true
      verticalLayoutDirection: ListView.BottomToTop
      // **Deliberately no current row**: the list makes the first message that arrives its current one and follows it,
      // so that message, lower again as a reaction is taken off it, was left cut at the bottom.
      currentIndex: -1
      model: chatMessageListModel
      delegate: MessageBubble {}

      // Who is typing, as on WhatsApp: a received bubble with three dots
      // after the newest message -- the list's header, which BottomToTop
      // places at the bottom, so it is part of the conversation and never
      // covers a bubble. In a group the avatar of who types beside it, two
      // at most (the header's line names them). Only seen: the header's
      // line, in its accessible description, is what a screen reader hears.
      header: Item
      {
        id: typing_bubble_slot
        objectName: "typingBubbleSlot"

        readonly property var senders: chatMessageListModel.typingSenders

        width: message_list_view.width
        visible: senders.length > 0
        height: visible ? typing_bubble_row.height + 12 : 0
        Accessible.ignored: true

        // Grown below the newest message, the bubble is past the view's end: brought in for a reader there.
        onHeightChanged: if( height > 0 && message_list_view.readsNewest ) message_list_view.positionViewAtBeginning()

        Row
        {
          id: typing_bubble_row
          anchors.left: parent.left
          anchors.leftMargin: 8
          anchors.top: parent.top
          anchors.topMargin: 6
          spacing: 6

          Repeater
          {
            model: conversation_screen.isCustomGroup ? typing_bubble_slot.senders.slice( 0, 2 ) : []

            // As tall as the bubble, the avatar at its foot.
            Item
            {
              id: typing_avatar_slot
              objectName: "typingAvatar"
              required property var modelData
              width: 28
              height: 40

              AvatarImage
              {
                y: parent.height - height
                width: 28
                height: 28
                userId: typing_avatar_slot.modelData.userId
                avatarVersion: typing_avatar_slot.modelData.avatarVersion
                displayName: typing_avatar_slot.modelData.displayName
                colorHex: typing_avatar_slot.modelData.colorHex
              }
            }
          }

          Rectangle
          {
            objectName: "typingBubble"
            width: typing_dots.width + 32
            height: 40
            radius: theme.bubbleRadius
            bottomLeftRadius: typing_bubble_slot.LayoutMirroring.enabled ? theme.bubbleRadius : 4
            bottomRightRadius: typing_bubble_slot.LayoutMirroring.enabled ? 4 : theme.bubbleRadius
            color: theme.bubbleReceivedColor
            border.color: theme.bubbleBorderColor
            border.width: 1

            // One after the other, each rising and darkening, then a rest -- the rhythm of WhatsApp's.
            Row
            {
              id: typing_dots
              anchors.centerIn: parent
              spacing: 5

              Repeater
              {
                model: 3

                // A slot as tall as the rise, so the row and the bubble never move with it.
                Item
                {
                  id: typing_dot_slot
                  required property int index
                  width: 8
                  height: 11

                  Rectangle
                  {
                    id: typing_dot
                    y: 3
                    width: 8
                    height: 8
                    radius: 4
                    color: theme.textSecondaryColor
                    opacity: 0.35
                  }

                  SequentialAnimation
                  {
                    running: typing_bubble_slot.visible
                    loops: Animation.Infinite
                    PauseAnimation { duration: typing_dot_slot.index * 160 }
                    ParallelAnimation
                    {
                      NumberAnimation { target: typing_dot; property: "opacity"; to: 1; duration: 260; easing.type: Easing.OutQuad }
                      NumberAnimation { target: typing_dot; property: "y"; to: 0; duration: 260; easing.type: Easing.OutQuad }
                    }
                    ParallelAnimation
                    {
                      NumberAnimation { target: typing_dot; property: "opacity"; to: 0.35; duration: 260; easing.type: Easing.InQuad }
                      NumberAnimation { target: typing_dot; property: "y"; to: 3; duration: 260; easing.type: Easing.InQuad }
                    }
                    PauseAnimation { duration: ( 2 - typing_dot_slot.index ) * 160 + 420 }
                  }
                }
              }
            }
          }
        }
      }

      // The honey "encrypted" note above the oldest loaded message --
      // a footer, which BottomToTop places at the top. Honest
      // wording: every direct connection is session-encrypted and
      // relayed messages are end-to-end encrypted, and nothing ever
      // touches a server.
      footer: Item
      {
        width: message_list_view.width
        height: ( archive_card.visible ? archive_card.height + 12 : 0 ) + encrypted_chip.height + ( legacy_chip.visible ? legacy_chip.height + 8 : 0 )
                + ( joined_chip.visible ? joined_chip.height + 8 : 0 ) + ( keep_messages_notice.visible ? keep_messages_notice.height + 8 : 0 )
                + 20 + older_messages_line.height

        // The chat's history from BeeBEEP 5.x, when it has one: above
        // everything else in it, before its first message.
        ArchiveCard
        {
          id: archive_card
          anchors.horizontalCenter: parent.horizontalCenter
          anchors.top: parent.top
          anchors.topMargin: 12
          width: message_list_view.width * 0.86
          archive: { chatArchiveListModel.revision; return chatArchiveListModel.archiveForChat( conversation_screen.chatId ) }
          onClicked: conversation_screen.StackView.view.push( Qt.resolvedUrl( "ArchiveViewerScreen.qml" ), { archiveId: archive.archiveId } )
        }

        InfoChip
        {
          id: encrypted_chip
          objectName: "encryptedChip"
          anchors.horizontalCenter: parent.horizontalCenter
          anchors.top: archive_card.visible ? archive_card.bottom : parent.top
          anchors.topMargin: 12
          iconName: "lock"
          maxWidth: message_list_view.width * 0.86
          text: qsTr( "Messages are encrypted and never pass through a server." )
        }

        // Under the encryption note, for a legacy peer (isLegacyPeer): what
        // the header's "5.x" tag means, readable on every platform -- the
        // tag's own sentence, with the version while it is known.
        InfoChip
        {
          id: legacy_chip
          objectName: "legacyChip"
          visible: conversation_screen.isLegacyPeer
          anchors.horizontalCenter: parent.horizontalCenter
          anchors.top: encrypted_chip.bottom
          anchors.topMargin: 8
          iconName: "info"
          maxWidth: message_list_view.width * 0.86
          text: legacy_chip_note.text

          LegacyPeerNote
          {
            id: legacy_chip_note
            personName: conversation_screen.chatTitle
            version: conversation_screen.legacyVersion
            preNative: conversation_screen.legacyPreNative
            tooOld: conversation_screen.legacyTooOld
          }
        }

        // A group joined by invitation: membership starts at
        // acceptance, so nothing older exists here -- the line sits
        // above the oldest message, where it happened. Derived from the
        // group's joinedByInvitationAt, never a stored message.
        InfoChip
        {
          id: joined_chip
          visible: conversation_screen.isCustomGroup && ( conversation_screen.groupFields.joinedByInvitationAt || 0 ) > 0
          anchors.horizontalCenter: parent.horizontalCenter
          anchors.top: legacy_chip.visible ? legacy_chip.bottom : encrypted_chip.bottom
          anchors.topMargin: 8
          iconName: "info"
          maxWidth: message_list_view.width * 0.86
          text: qsTr( "You joined. Earlier messages are not available." )
        }

        // How long the messages stay on this device, in every chat not kept
        // forever, whoever chose it: "on this device", or a person would
        // believe the others lose their copy too. A tap opens the choice;
        // BEEP has none of its own, so there the general one. Set by the
        // administrator there is nothing to choose: words to read, no button.
        Item
        {
          id: keep_messages_notice
          objectName: "keepMessagesNotice"
          readonly property string rule: { conversation_screen.keepMessagesRevision; return keepMessagesController.ruleOf( conversation_screen.chatId ) }
          readonly property string text: KeepMessagesText.notice( keep_messages_notice.rule )
          readonly property Item shownItem: keepMessagesController.locked ? keep_messages_locked_chip : keep_messages_button
          visible: keep_messages_notice.rule !== "Forever"
          anchors.horizontalCenter: parent.horizontalCenter
          anchors.top: joined_chip.visible ? joined_chip.bottom : legacy_chip.visible ? legacy_chip.bottom : encrypted_chip.bottom
          anchors.topMargin: 8
          width: shownItem.implicitWidth
          height: shownItem.implicitHeight

          InfoChip
          {
            id: keep_messages_locked_chip
            objectName: "keepMessagesLockedNotice"
            visible: keepMessagesController.locked
            iconName: "clock"
            maxWidth: message_list_view.width * 0.86
            text: keep_messages_notice.text + "\n" + qsTr( "Set by your administrator." )
          }

          AbstractButton
          {
            id: keep_messages_button
            objectName: "keepMessagesNoticeButton"
            visible: !keepMessagesController.locked
            implicitWidth: keep_messages_chip.implicitWidth
            implicitHeight: Math.max( theme.touchTargetSize, keep_messages_chip.implicitHeight )
            padding: 0
            background: null
            focusPolicy: Qt.TabFocus
            Accessible.role: Accessible.Button
            Accessible.name: keep_messages_chip.text
            Accessible.description: qsTr( "Change when messages are deleted" )
            Accessible.onPressAction: keep_messages_button.clicked()
            Keys.onReturnPressed: keep_messages_button.clicked()
            Keys.onEnterPressed: keep_messages_button.clicked()
            onClicked: conversation_screen.StackView.view.push( Qt.resolvedUrl( "KeepMessagesScreen.qml" ),
                                                                { chatId: conversation_screen.isDefaultChat ? 0 : conversation_screen.chatId } )

            InfoChip
            {
              id: keep_messages_chip
              anchors.centerIn: parent
              iconName: "clock"
              navigates: true
              maxWidth: message_list_view.width * 0.86
              text: keep_messages_notice.text
            }

            Rectangle
            {
              objectName: "focusRing"
              visible: keep_messages_button.visualFocus
              anchors.fill: keep_messages_chip
              anchors.margins: -3
              radius: theme.chipRadius + 3
              color: "transparent"
              border.width: 2
              border.color: theme.accentColor
            }
          }
        }

        // Between the chips and the oldest loaded message: what the paging
        // is doing. An older page is read when the view reaches its top in
        // a real drag or flick (never a layout shift: Flickable's own
        // moving, the same answer hasEngagedWithHistory rests on); while
        // it is in flight a small indicator turns here; a page unanswered
        // shows its line with the retry; the start reached says so once.
        // Heights from the content, a line never clipped.
        Item
        {
          id: older_messages_line
          anchors.horizontalCenter: parent.horizontalCenter
          anchors.bottom: parent.bottom
          width: message_list_view.width * 0.86
          height: older_messages_busy.visible ? older_messages_busy.height + 8
                : older_messages_failed_column.visible ? older_messages_failed_column.implicitHeight + 8
                : start_of_conversation_label.visible ? start_of_conversation_label.implicitHeight + 8 : 0

          BusyIndicator
          {
            id: older_messages_busy
            objectName: "olderMessagesBusy"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            implicitWidth: 24
            implicitHeight: 24
            padding: 0
            running: visible
            visible: chatMessageListModel.loadingOlderMessages
            Accessible.role: Accessible.Indicator
            Accessible.name: qsTr( "Loading earlier messages..." )
            onVisibleChanged: if( visible ) older_messages_busy.Accessible.announce( older_messages_busy.Accessible.name, Accessible.Polite )
          }

          Label
          {
            id: start_of_conversation_label
            objectName: "startOfConversationLabel"
            textFormat: Text.PlainText
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            width: parent.width
            visible: chatMessageListModel.reachedStart && message_list_view.count > 0 && !older_messages_busy.visible
            text: qsTr( "Start of the conversation" )
            color: theme.textSecondaryColor
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            Accessible.role: Accessible.StaticText
            Accessible.name: text
          }

          ColumnLayout
          {
            id: older_messages_failed_column
            objectName: "olderMessagesFailedLine"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            width: parent.width
            spacing: 0
            visible: chatMessageListModel.olderMessagesFailed

            Label
            {
              id: older_messages_failed_label
              textFormat: Text.PlainText
              Layout.fillWidth: true
              text: qsTr( "Earlier messages could not be loaded." )
              color: theme.textSecondaryColor
              font.pixelSize: 12
              horizontalAlignment: Text.AlignHCenter
              wrapMode: Text.Wrap
              Accessible.role: Accessible.StaticText
              Accessible.name: text
              onVisibleChanged: if( visible ) older_messages_failed_label.Accessible.announce( older_messages_failed_label.text, Accessible.Polite )
            }

            ActionButton
            {
              objectName: "olderMessagesRetryButton"
              Layout.alignment: Qt.AlignHCenter
              text: qsTr( "Try again" )
              focusPolicy: Qt.TabFocus
              onClicked: chatMessageListModel.loadOlderMessages()
            }
          }
        }
      }

      // The top reached by a real gesture: the next older page. A page in
      // flight or the start reached make it a no-op in the model.
      onAtYBeginningChanged: if( message_list_view.atYBeginning && message_list_view.moving ) chatMessageListModel.loadOlderMessages()
      onMovementEnded:
      {
        message_list_view.readsNewest = message_list_view.atYEnd
        if( message_list_view.atYBeginning )
          chatMessageListModel.loadOlderMessages()
      }

      // Read by MessageBubble.qml (via ListView.view.isGroupChat) to decide
      // whether to show a per-sender name header -- true for both the
      // Default chat and a CustomGroup (groupFields is non-empty for
      // either), false for a private 1-to-1 chat, where the header's own
      // title already says who this is.
      property bool isGroupChat: Object.keys( conversation_screen.groupFields ).length > 0
      // Read by MessageBubble.qml the same way: in the room of whoever is
      // online now an own message says beside its time how many have it.
      property bool isDefaultChat: conversation_screen.isDefaultChat

      // Called by MessageBubble.qml's own swipe-left gesture via
      // message_bubble.ListView.view -- message_list_view itself isn't
      // inside a StackView, conversation_screen is, hence reaching up
      // to its own id here rather than
      // message_list_view.StackView.view.
      function editMessage( message_uuid )
      {
        conversation_screen.startEditing( message_uuid )
      }

      /** For a bubble's Reply: the next letters are its text. */
      function focusComposer()
      {
        conversation_screen.focusComposer()
      }

      // A code message's Edit: the code screen, filled, Save in place of Send.
      function editCode( message_uuid, code, language )
      {
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "CodeComposeScreen.qml" ),
          { chatId: conversation_screen.chatId, editingMessageUuid: String( message_uuid ), typedCode: code, typedLanguage: language } )
      }

      // A code block's Open: the whole code, read only.
      function openCodeViewer( code, language, sender_name )
      {
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "CodeViewerScreen.qml" ), { code: code, language: language, subtitle: sender_name } )
      }

      /** A line's "Verify %1": the person's details, where Mark as verified contact is. */
      function openPersonDetails( user_id )
      {
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "ContactDetailScreen.qml" ), { userId: user_id } )
      }

      function openMessageInfo( message_uuid )
      {
        conversation_screen.StackView.view.push(
          Qt.resolvedUrl( "MessageInfoScreen.qml" ),
          { messageUuid: message_uuid } )
      }

      // A poll card's "View votes", via MessageBubble.qml.
      function openPollVotes( message_uuid, question )
      {
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "PollVotesScreen.qml" ), { messageUuid: message_uuid, question: question } )
      }

      // A text, code or screenshot this side sent with no file, via
      // MessageBubble.qml: a screenshot as an album of one, a text read
      // whole -- once the vault answers (vaultTextReady below).
      function openVaultAttachment( message_uuid, mime_type, file_name )
      {
        if( mime_type.indexOf( "image/" ) === 0 )
        {
          conversation_screen.StackView.view.push( Qt.resolvedUrl( "AlbumScreen.qml" ), { albumId: message_uuid } )
          return
        }
        conversation_screen.vaultTextAsked = String( message_uuid )
        conversation_screen.vaultTextFileName = file_name
        chatMessageListModel.fetchVaultText( message_uuid )
      }

      // An album's "+N", via MessageBubble.qml: every photo of it.
      function openAlbum( album_id )
      {
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "AlbumScreen.qml" ), { albumId: album_id } )
      }

      // MessageActionsPopup.qml's "+" after the quick reactions, via
      // MessageBubble.qml -- reaction_emoji_picker above does the rest.
      function pickReaction( message_uuid )
      {
        reaction_emoji_picker.messageUuid = message_uuid
        reaction_emoji_picker.open()
      }

      // The Copia action -- called from MessageBubble.qml's own context
      // menu with a single-element array today, already shaped for
      // multi-select's own Copia to reuse verbatim with more than one
      // element. Joined with a plain newline, matching how a user would
      // expect a multi-message paste elsewhere to read back.
      function copyMessages( texts )
      {
        // Never "" over whatever the clipboard held -- the callers already
        // hide/disable Copy in that case.
        if( texts.length === 0 )
          return
        clipboardController.setText( texts.join( "\n" ) ) // copies: a message menu's Copy or the selection's, its banner counting them
        copied_banner.show( texts.length )
      }

      // Tapping a reply's quote (MessageBubble.qml's reply_quote_block) or
      // the pinned-message bar: the original is brought into view and
      // pointed out for a moment, as WhatsApp and Telegram do. The same
      // way as BEEP's "More...": older than the rows loaded, the model
      // loads the page that holds it first; gone from the chat, a banner
      // says so.
      function jumpToMessage( message_uuid )
      {
        const asked = String( message_uuid )
        if( asked.length === 0 )
          return
        message_list_view.readsNewest = false
        conversation_screen.flashShownMessage = true
        conversation_screen.shownMessageSought = false
        conversation_screen.shownMessage = ""
        conversation_screen.shownMessage = asked
      }

      // Whether the reader is at the newest message (the view's end, under
      // BottomToTop): true on opening, then what the last drag or flick left
      // -- never contentY, which content loading moves too. What the typing
      // bubble follows: at the end it brings the bubble into view, scrolled
      // up it leaves the reader where they are.
      property bool readsNewest: true

      // A row pointed out for a moment, with the border of the search's
      // current match (MessageBubble.qml): where BEEP's "More..." lands.
      property int flashedRow: -1
      function flashRow( row )
      {
        message_list_view.flashedRow = row
        flash_timer.restart()
      }
      Timer
      {
        id: flash_timer
        interval: 2000
        onTriggered: message_list_view.flashedRow = -1
      }

      // BEEP's "More...": the private chat with the sender, on the message
      // kept whole there (SmartDefaultChatPlacement), pointed out once shown.
      function openWholeMessage( preview )
      {
        const chat = chatListModel.chatAsMap( preview.senderId )
        conversation_screen.StackView.view.openConversation( {
          chatId: preview.senderId,
          chatTitle: chat.title !== undefined ? chat.title : "",
          chatColorHex: chat.colorHex !== undefined ? chat.colorHex : "",
          chatAvatarVersion: chat.avatarVersion !== undefined ? chat.avatarVersion : 0,
          shownMessage: String( preview.messageUuid ),
          flashShownMessage: true
        } )
      }

      // The Inoltra action -- called from MessageBubble.qml's context
      // menu with a single-element array, or the selection bar's own
      // menu with chatMessageListModel.selectedMessagesForForward()'s
      // output. A navigation concern (which screen this pushes), hence
      // living here rather than on the model, same split every other
      // cross-screen action in this file already follows.
      // A message's "Save as preset message": the new preset's edit screen
      // over the conversation, its text already written -- a name may be
      // added before Save; Back keeps nothing.
      // A sent file's original edited since: sent again as it is now, an ordinary new offer.
      function sendChangedFile( local_path )
      {
        fileTransferController.sendFile( conversation_screen.chatId, fileTransferController.fileUrl( local_path ) )
      }

      function savePresetMessage( text )
      {
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "PresetMessageEditScreen.qml" ), { presetId: 0, typedText: text } )
      }

      function forwardMessages( messages )
      {
        conversation_screen.StackView.view.push(
          Qt.resolvedUrl( "ForwardScreen.qml" ),
          { messagesToForward: messages } )
      }

      // Set once real user engagement is observed -- see the "mark all as
      // read" banner's own doc comment just above for why this, and not a
      // count-based heuristic, is what gates it. Never reset back to false
      // for the lifetime of this screen instance (a fresh ConversationScreen.qml
      // is pushed for every chat visit, so there is nothing to reset
      // between opens). Driven by onMovingChanged below, not
      // onContentYChanged -- contentY also shifts as a pure layout
      // side-effect of the history page loading in and the view
      // positioning itself for the first time (BottomToTop content growing
      // from 0 rows to N), which onContentYChanged cannot tell apart from
      // a real scroll; Flickable's own moving/dragging state machine is
      // Qt's purpose-built answer to exactly that (true only while the
      // user is actually dragging or a wheel-driven flick is animating,
      // never from a programmatic content/geometry change) -- confirmed
      // the hard way, an onContentYChanged-based first attempt showed the
      // banner immediately on every open with more unread than fits on
      // screen. positionViewAtIndex() (the jump chip below) does not
      // engage moving either -- that MouseArea sets this flag directly.
      property bool hasEngagedWithHistory: false

      // Whether an unread message is somewhere the jump chips can take to. **Unread is not out of view**: with another
      // program in front, a message arrives in plain sight and waits unread for the person to come back -- an arrow
      // beside it would lead nowhere. Asked after the layout, so a message that arrives at the bottom never flashes a chip.
      property bool unreadOutOfView: false
      property bool mentionOutOfView: false // the same, for the oldest unread mention of me
      function lookForUnreadOutOfView()
      {
        const oldest_visible_index = conversation_screen.oldestVisibleIndex()
        unreadOutOfView = chatMessageListModel.unreadCount > 0 && !( atYEnd && chatMessageListModel.isEveryUnreadUpTo( oldest_visible_index ) )
        const mention_index = chatMessageListModel.indexOfOldestUnreadMention()
        mentionOutOfView = chatMessageListModel.unreadMentionCount > 0 && !( atYEnd && mention_index >= 0 && mention_index <= oldest_visible_index )
      }
      onHeightChanged: Qt.callLater( message_list_view.lookForUnreadOutOfView )
      onContentHeightChanged: Qt.callLater( message_list_view.lookForUnreadOutOfView )

      // WhatsApp/Telegram's own floating "sticky" day pill -- names
      // whichever day is currently scrolled through, shown only while a
      // real drag/flick is in progress (moving, same reasoning as
      // hasEngagedWithHistory just above -- a programmatic content change
      // must never trigger it either) and faded out shortly after the
      // gesture settles, via sticky_day_pill_timer below. Approximates
      // WhatsApp's own "disappears once the real inline separator scrolls
      // into view" by a plain settle timeout instead of exact geometric
      // overlap tracking against MessageBubble.qml's own day_separator --
      // close enough in practice: scrolling to rest anywhere away from a
      // day boundary has no inline separator on screen either, matching
      // the pill fading there too.
      function updateStickyDayPill()
      {
        if( message_list_view.count === 0 )
          return

        var oldest_visible_index = message_list_view.indexAt( message_list_view.contentX + 1, message_list_view.contentY + 1 )
        if( oldest_visible_index === -1 )
          oldest_visible_index = message_list_view.count - 1

        sticky_day_pill.dayLabel = DateTimeFormat.formatDaySeparator( chatMessageListModel.dayKeyForRow( oldest_visible_index ) )
      }

      onMovingChanged:
      {
        if( moving )
          chatMessageListModel.endPassing() // a jump may have come after the last movement
        conversation_screen.noteRowsPassed()
        if( moving )
        {
          hasEngagedWithHistory = true
          message_list_view.updateStickyDayPill()
          sticky_day_pill.opacity = 1
          sticky_day_pill_timer.stop()
        }
        else
        {
          sticky_day_pill_timer.restart()
        }
      }

      // The other two triggers, alongside Component.onCompleted above:
      // contentYChanged covers any visible-area change regardless of cause
      // (real scroll, the jump chip, or content loading in) -- restarting
      // the debounce is correct and harmless for all three, since it only
      // ever recomputes "what's visible now"; countChanged covers a new
      // message arriving (via ChatMessageListModel::upsertMessage()) while
      // this screen stays open and already at/near the bottom.
      onContentYChanged:
      {
        mark_read_settle_timer.restart()
        Qt.callLater( message_list_view.lookForUnreadOutOfView )

        if( message_list_view.moving )
        {
          conversation_screen.noteRowsPassed()
          message_list_view.updateStickyDayPill()
        }
      }
      onCountChanged:
      {
        mark_read_settle_timer.restart()
        Qt.callLater( message_list_view.lookForUnreadOutOfView )
        conversation_screen.openNewestOwnInfo() // a request made before the rows arrived
        conversation_screen.showAskedMessage() // the same
        conversation_screen.actOnNewestOwn( "edit" ) // the same
        conversation_screen.actOnNewestOwn( "delete" )
        conversation_screen.actOnNewestOwn( "actions" )
        conversation_screen.actOnNewestOwn( "notDelivered" )
        conversation_screen.actOnNewestOwn( "moreActions" )
        conversation_screen.actOnNewestOwn( "savePreset" )
        conversation_screen.actOnPublicRow()
      }

      Rectangle
      {
        id: sticky_day_pill
        property string dayLabel: ""

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 8
        radius: theme.chipRadius - 2
        color: theme.surfaceColor
        border.color: theme.dividerColor
        border.width: 1
        width: sticky_day_pill_label.implicitWidth + 24
        height: sticky_day_pill_label.implicitHeight + 10
        opacity: 0
        visible: opacity > 0

        Behavior on opacity { NumberAnimation { duration: 150 } }

        PlainLabel
        {
          id: sticky_day_pill_label
          anchors.centerIn: parent
          text: sticky_day_pill.dayLabel
          font.pointSize: theme.fontSizeCaption
          font.bold: true
          color: theme.textSecondaryColor
        }

        Timer
        {
          id: sticky_day_pill_timer
          interval: 600
          onTriggered: sticky_day_pill.opacity = 0
        }
      }

      // The "N messages to read" indicator -- floats above the input row
      // (message_list_view's own bottom-right corner already sits right
      // above it, no extra anchor math needed). A circular jump chip
      // with a count badge rather than a text pill -- the text label
      // read as too visually loud for something shown on every chat with
      // any unread history. A plain child of the ListView, not part of
      // its model-driven content -- the standard QtQuick idiom for an
      // overlay floating on top of a Flickable's own viewport,
      // unaffected by scrolling.
      Rectangle
      {
        id: unread_banner
        objectName: "unreadChip"
        visible: chatMessageListModel.unreadCount > 0 && message_list_view.unreadOutOfView
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        // **Deliberately 40, the other chips' size**: a received bubble's strip on the right holds it (78 % of the row is
        // the bubble's cap); the tap reaches 48 px past its edges, the platform's minimum on Android, more than 44 elsewhere.
        width: 40
        height: 40
        radius: 20
        color: theme.surfaceColor
        border.color: theme.dividerColor
        border.width: 1

        Icon
        {
          anchors.centerIn: parent
          name: "arrow-down"
          color: theme.accentColor
        }

        // The unread pill of the rows and the tab, on the chip's corner, ringed with the chip's ground.
        Rectangle
        {
          objectName: "unreadJumpBadge"
          visible: chatMessageListModel.unreadCount > 0
          anchors.top: parent.top
          anchors.right: parent.right
          anchors.topMargin: -6
          anchors.rightMargin: -6
          radius: height / 2
          height: 20
          width: Math.max( unread_banner_badge_label.implicitWidth + 12, 20 )
          color: theme.unreadBadgeColor
          border.color: theme.surfaceColor
          border.width: 2

          PlainLabel
          {
            id: unread_banner_badge_label
            anchors.centerIn: parent
            text: chatMessageListModel.unreadCount > 99 ? "99+" : chatMessageListModel.unreadCount
            color: theme.textOnUnreadBadgeColor
            font.pixelSize: 12
            font.bold: true
          }
        }

        // Jumps to the oldest unread message: the model loads older pages
        // until it holds it (ChatMessageListModel::loadUntilOldestUnread()),
        // then says its row -- at once when it is already here; -1 (none
        // loaded even so) is a silent no-op rather than a wrong jump.
        MouseArea
        {
          anchors.fill: parent
          anchors.margins: -4
          onClicked:
          {
            // positionViewAtIndex() below is a direct jump, not a
            // drag/flick -- it never engages Flickable's own moving state,
            // so this tap counts as engagement explicitly (see
            // hasEngagedWithHistory's own doc comment above).
            message_list_view.hasEngagedWithHistory = true
            chatMessageListModel.loadUntilOldestUnread()
          }
        }

        Connections
        {
          target: chatMessageListModel
          function onOldestUnreadMessageLoaded( row )
          {
            if( row >= 0 )
              message_list_view.positionViewAtIndex( row, ListView.Contain )
          }
          function onOlderMessagesChanged() { conversation_screen.scrollToTheStart() }
          function onUnreadCountChanged() { Qt.callLater( message_list_view.lookForUnreadOutOfView ) }
          function onUnreadMentionCountChanged() { Qt.callLater( message_list_view.lookForUnreadOutOfView ) }
        }
      }

      // The unread mentions of me: an "@" chip above the unread one, which
      // takes to the oldest of them loaded (indexOfOldestUnreadMention(),
      // the unread chip's own limit); gone once none is left unread.
      AbstractButton
      {
        id: mention_chip
        objectName: "mentionChip"
        visible: chatMessageListModel.unreadMentionCount > 0 && message_list_view.mentionOutOfView
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 12 + ( unread_banner.width - width ) / 2
        anchors.bottomMargin: unread_banner.visible ? ( 12 + unread_banner.height + 8 ) : 12
        width: 40
        height: 40
        focusPolicy: Qt.TabFocus
        text: qsTr( "Go to the oldest unread mention of you" )
        Accessible.name: mention_chip.text
        Accessible.onPressAction: mention_chip.clicked()
        PlainToolTip
        {
          visible: mention_chip.hovered
          delay: 600
          plainText: mention_chip.text
        }
        hoverEnabled: true

        background: Rectangle
        {
          radius: width / 2
          color: theme.surfaceColor
          border.color: mention_chip.visualFocus ? theme.accentColor : theme.dividerColor
          border.width: mention_chip.visualFocus ? 2 : 1
        }

        contentItem: Label
        {
          textFormat: Text.PlainText
          text: "@"
          horizontalAlignment: Text.AlignHCenter
          verticalAlignment: Text.AlignVCenter
          font.bold: true
          font.pixelSize: 18
          color: theme.accentColor
        }

        onClicked:
        {
          message_list_view.hasEngagedWithHistory = true // a direct jump, as the unread chip's
          const oldest_mention_index = chatMessageListModel.indexOfOldestUnreadMention()
          if( oldest_mention_index >= 0 )
            message_list_view.positionViewAtIndex( oldest_mention_index, ListView.Contain )
        }
      }

      // Jump-to-latest, shown once the user has scrolled far enough back
      // into history that the newest message is no longer just a flick
      // away: more than a view's height from the end. **Never contentY by
      // itself**: the list is BottomToTop, where it is negative and falls as
      // one goes back. Stacks directly above unread_banner (own
      // bottom margin grows by that chip's own height + gap) rather than
      // risking an overlap when both are visible at once -- a chat can
      // easily have unread history far enough back that both conditions
      // are true simultaneously.
      Rectangle
      {
        id: scroll_to_bottom_chip
        objectName: "scrollToBottomChip"
        visible: message_list_view.originY + message_list_view.contentHeight - message_list_view.contentY - message_list_view.height > message_list_view.height
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 12
        anchors.bottomMargin: 12 + ( unread_banner.visible ? unread_banner.height + 8 : 0 ) + ( mention_chip.visible ? mention_chip.height + 8 : 0 )
        width: 40
        height: 40
        radius: 20
        color: theme.surfaceColor
        border.color: theme.dividerColor
        border.width: 1

        Icon
        {
          anchors.centerIn: parent
          name: "chevron-down"
          color: theme.accentColor
        }

        MouseArea
        {
          anchors.fill: parent
          anchors.margins: -4 // 48 px to a finger, as the unread chip's
          onClicked:
          {
            message_list_view.hasEngagedWithHistory = true
            message_list_view.positionViewAtIndex( 0, ListView.Contain )
          }
        }
      }
    }

    // ~300ms light debounce, restarted on every scroll/row-count event and
    // fired once things settle -- purely to avoid recomputing "what's
    // visible" on every single contentY tick (a performance concern, not a
    // network one: the actual wire-level batching of the resulting
    // Core::markMessageRead() calls is entirely Core's own job).
    Timer
    {
      id: mark_read_settle_timer
      interval: 300
      onTriggered: conversation_screen.markVisibleMessagesRead()
    }

    Label
    {
      textFormat: Text.PlainText
      Layout.fillWidth: true
      Layout.margins: 8
      visible: conversation_screen.isCustomGroup && !conversation_screen.isLocalUserMember
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.Wrap
      color: theme.textSecondaryColor
      font.italic: themeController.drawsItalic( text, themeController.fontRevision )
      text: qsTr( "You are no longer a member of this group." )
    }

    Label
    {
      textFormat: Text.PlainText
      Layout.fillWidth: true
      Layout.margins: 8
      visible: conversation_screen.isWaitingForAcceptance
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.Wrap
      color: theme.textSecondaryColor
      font.italic: themeController.drawsItalic( text, themeController.fontRevision )
      text: qsTr( "Waiting for someone to accept the invitation." )
    }

    // What replaces the composer when the rc lets this computer only receive in BEEP; a screen reader reads it in the composer's place.
    PlainLabel
    {
      objectName: "beepReceiveOnlyLine"
      Layout.fillWidth: true
      Layout.margins: 8
      visible: conversation_screen.isDefaultChatReceiveOnly
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.Wrap
      color: theme.textSecondaryColor
      font.italic: themeController.drawsItalic( text, themeController.fontRevision )
      //: %1 is the room's name, BEEP.
      text: qsTr( "You can only receive messages in %1." ).arg( appController.defaultChatTitle )
      Accessible.role: Accessible.StaticText
      Accessible.name: text
    }

    PlainLabel
    {
      Layout.fillWidth: true
      Layout.margins: 8
      visible: conversation_screen.isDefaultChatCapped && !conversation_screen.isDefaultChatReceiveOnly
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.Wrap
      color: theme.textSecondaryColor
      font.italic: themeController.drawsItalic( text, themeController.fontRevision )
      //: %1 is the room's name, BEEP.
      text: qsTr( "Too many people are online for %1 right now: write to the people you need in a group." ).arg( appController.defaultChatTitle )
    }

    // BEEP's line while ClockGuard distrusts this device's clock: a BEEP over
    // Bluetooth carries its time, and a receiver drops one too far from its
    // own. Said before the sending, never as a refusal: the LAN's copy still
    // goes. A clock beside the words, never a colour alone.
    RowLayout
    {
      id: beep_clock_line
      objectName: "beepClockLine"
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.topMargin: 6
      Layout.bottomMargin: 6
      visible: conversation_screen.isDefaultChat && !conversation_screen.isDefaultChatCapped && !conversation_screen.isDefaultChatReceiveOnly && appController.clockLooksWrong
      spacing: 6

      Icon
      {
        Layout.alignment: Qt.AlignTop
        name: "clock"
        size: 16
        color: theme.textSecondaryColor
      }

      PlainLabel
      {
        objectName: "beepClockText"
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: theme.textSecondaryColor
        //: The BEEP composer while this device's clock looks wrong. BEEP: the message, always upper case.
        text: qsTr( "Your clock looks wrong: people nearby may not see your BEEP" )
      }
    }

    // The contact Busy or in a call, above the composer: "Laura: busy", the
    // mark's glyph beside it in red. Words, glyph and colour together.
    RowLayout
    {
      objectName: "presenceLine"
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.topMargin: 6
      Layout.bottomMargin: 6
      visible: presence_line_text.text.length > 0 && !conversation_screen.isDefaultChat && !conversation_screen.isCustomGroup
      spacing: 6

      Icon
      {
        Layout.alignment: Qt.AlignTop
        name: PresenceText.markIcon( conversation_screen.headerPresence )
        size: 16
        color: theme.dangerColor
      }

      PlainLabel
      {
        id: presence_line_text
        objectName: "presenceLineText"
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: theme.dangerColor
        text: PresenceText.chatBarLine( conversation_screen.headerPresence, conversation_screen.headerPresenceName )
        Accessible.role: Accessible.StaticText
        Accessible.name: text
      }
    }

    // Own messages still waiting to be sent, and why, in one sentence: the
    // facts and the one reason are ChatMessageListModel::waitingLine()'s,
    // the words are here. A clock beside it, never a colour alone.
    RowLayout
    {
      id: waiting_line
      objectName: "waitingLine"
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.topMargin: 6
      Layout.bottomMargin: 6
      visible: !!chatMessageListModel.waitingLine.reason && !conversation_screen.isDefaultChat
      spacing: 6

      Icon
      {
        Layout.alignment: Qt.AlignTop
        name: "clock"
        size: 16
        color: theme.textSecondaryColor
      }

      PlainLabel
      {
        objectName: "waitingLineText"
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: theme.textSecondaryColor
        font.italic: themeController.drawsItalic( text, themeController.fontRevision )
        text: conversation_screen.waitingLineText( chatMessageListModel.waitingLine )
        Accessible.role: Accessible.StaticText
        Accessible.name: text
      }
    }

    // The Copia confirmation: a banner above the input confirming "N
    // messages copied". A transient toast (show()/copied_banner_timer
    // below), not gated on any persistent state the way the header's
    // own "mark all as read" bar is -- unlike the reply banner
    // declared further down (its own similar slot), which stays up
    // until sent/canceled.
    Rectangle
    {
      id: copied_banner
      objectName: "copiedBanner"

      function show( count )
      {
        copied_banner.shownText = ""
        copied_banner.messageCount = count
        copied_banner.opacity = 1
        copied_banner_timer.restart()
      }

      // The same short line for another outcome said where it happened ("This message is no longer available").
      function showText( text )
      {
        copied_banner.shownText = text
        copied_banner.opacity = 1
        copied_banner_timer.restart()
        copied_banner.Accessible.announce( text, Accessible.Polite )
      }

      property int messageCount: 0
      property string shownText: ""

      Layout.fillWidth: true
      Layout.margins: opacity > 0 ? 8 : 0
      implicitHeight: opacity > 0 ? copied_banner_label.implicitHeight + 12 : 0
      opacity: 0
      visible: opacity > 0
      color: theme.infoBannerColor
      border.color: theme.infoBannerBorderColor
      border.width: opacity > 0 ? 1 : 0
      radius: theme.chipRadius

      Behavior on opacity { NumberAnimation { duration: 150 } }

      PlainLabel
      {
        id: copied_banner_label
        anchors.centerIn: parent
        width: Math.min( implicitWidth, parent.width - 16 )
        elide: Text.ElideRight
        color: theme.accentColor
        font.bold: true
        font.pixelSize: 13
        text: copied_banner.shownText.length > 0 ? copied_banner.shownText : qsTr( "%n message(s) copied", "", copied_banner.messageCount )
      }

      Timer
      {
        id: copied_banner_timer
        interval: 1500
        onTriggered: copied_banner.opacity = 0
      }
    }

    // The multi-select bottom bar -- replaces send_row below while active
    // (its own visible already excludes selectionActive) rather than
    // sitting alongside it: a bottom banner shows the running count plus a
    // menu ('hamburger'-triggered) offering Copia, Inoltra, a separator,
    // then Elimina. All three are wired to real actions.
    Rectangle
    {
      id: selection_bar
      objectName: "selectionBar"
      Layout.fillWidth: true
      visible: chatMessageListModel.selectionActive
      implicitHeight: visible ? selection_bar_row.implicitHeight + 16 : 0
      color: theme.infoBannerColor
      border.color: theme.infoBannerBorderColor
      border.width: visible ? 1 : 0

      RowLayout
      {
        id: selection_bar_row
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        IconButton
        {
          name: "close"
          text: qsTr( "Cancel selection" )
          onClicked: chatMessageListModel.clearSelection()
        }

        PlainLabel
        {
          Layout.fillWidth: true
          objectName: "selectionBarLabel"
          font.bold: true
          text: qsTr( "%n selected", "", chatMessageListModel.selectedCount )
          elide: Text.ElideRight
        }

        IconButton
        {
          id: selection_menu_button
          name: "more"
          text: qsTr( "Actions" )
          onClicked: conversation_screen.popup( "selectionActions", selection_menu_button.parent ).popup()
        }
      }

      Component
      {
        id: selection_actions_menu_component

        ThemedMenu
        {
          id: selection_actions_menu
          y: selection_menu_button.height

          // Re-checked on every open, not bound: selectedMessageTexts() is a
          // plain invokable with no notify of its own. Hidden rather than
          // disabled, like MessageActionsPopup.qml's own Copy; the explicit
          // height keeps a hidden item from leaving an empty row.
          onAboutToShow: selection_copy_item.visible = chatMessageListModel.selectedMessageTexts().length > 0

          MenuItem
          {
            id: selection_copy_item
            height: visible ? implicitHeight : 0
            text: qsTr( "Copy" )
            onTriggered:
            {
              message_list_view.copyMessages( chatMessageListModel.selectedMessageTexts() )
              chatMessageListModel.clearSelection()
            }
          }
          MenuItem
          {
            text: qsTr( "Forward" )
            onTriggered:
            {
              const messages = chatMessageListModel.selectedMessagesForForward()
              chatMessageListModel.clearSelection()
              message_list_view.forwardMessages( messages )
            }
          }
          MenuSeparator {}
          MenuItem
          {
            text: qsTr( "Delete" )
            onTriggered: conversation_screen.popup( chatMessageListModel.canDeleteSelectedMessagesForEveryone() ? "deleteSelectedChoice" : "deleteSelected" ).open()
          }
        }
      }
    }

    // "Delete" always asks first, through the one ConfirmDialog, as a
    // bubble's own delete does, just centered on this screen's own root (declared at the
    // top level here, not inside a delegate, so anchors.centerIn:
    // parent already reaches the whole screen -- no need for
    // Overlay.overlay the way the per-row dialog does).
    Component
    {
      id: delete_selected_messages_dialog_component

      ConfirmDialog
      {
        id: delete_selected_messages_dialog
        anchors.centerIn: parent
        width: Math.min( conversation_screen.width * 0.9, 320 )
        heading: qsTr( "Delete messages" )
        actions: ConfirmAction
        {
          text: qsTr( "Delete" )
          accessibleName: qsTr( "Delete %n message(s) for me only", "", chatMessageListModel.selectedCount )
          destructive: true
          onTriggered: chatMessageListModel.deleteSelectedMessages()
        }
        modal: true

        PlainLabel
        {
          // availableWidth, not parent.width -- avoids QQC2 Dialog's own
          // known implicitHeight binding loop, see MessageBubble.qml's own
          // delete_message_dialog comment.
          width: delete_selected_messages_dialog.availableWidth
          wrapMode: Text.WordWrap
          text: qsTr( "Delete %n message(s)? They will only be removed for you.", "", chatMessageListModel.selectedCount )
        }
      }
    }

    // Every selected message may also go for everyone: the same choice a bubble's Delete offers.
    Component
    {
      id: delete_selected_choice_dialog_component

      DeleteMessageDialog
      {
        id: delete_selected_choice_dialog
        anchors.centerIn: parent
        width: Math.min( conversation_screen.width * 0.9, 340 )
        count: chatMessageListModel.selectedCount
        onDeleteForEveryone: chatMessageListModel.deleteSelectedMessagesForEveryone()
        onDeleteForMe: chatMessageListModel.deleteSelectedMessages()
      }
    }

    // An edit or a deletion that did not reach BeeBEEP 5 peers: said once, kept until read.
    NoticeBar
    {
      id: legacy_change_notice
      objectName: "legacyChangeNotice"
      Layout.margins: visible ? 8 : 0
      visible: conversation_screen.legacyChangeNotice.length > 0
      card: true
      warning: true
      text: conversation_screen.legacyChangeNotice
      Accessible.role: Accessible.AlertMessage
      Accessible.name: text
      onVisibleChanged: if( visible ) legacy_change_notice.Accessible.announce( text, Accessible.Polite )

      acknowledgeable: true
      onAcknowledged: conversation_screen.legacyChangeNotice = ""
    }

    // Edit mode: the banner names what is being edited, as the reply
    // banner names what is quoted; the composer holds the new text and
    // Enter saves it.
    Rectangle
    {
      id: edit_banner
      objectName: "editBanner"
      Layout.fillWidth: true
      Layout.margins: visible ? 8 : 0
      visible: chatMessageListModel.editActive
      // The layout's own size, never height: a banner already visible
      // when the screen is built would get none and overlap the composer.
      Layout.preferredHeight: visible ? edit_banner_row.implicitHeight + 12 : 0
      color: theme.infoBannerColor
      border.color: theme.infoBannerBorderColor
      border.width: visible ? 1 : 0
      radius: theme.chipRadius
      Accessible.role: Accessible.Grouping
      Accessible.name: qsTr( "Editing" )

      RowLayout
      {
        id: edit_banner_row
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        Icon
        {
          name: "edit"
          size: 16
          color: theme.accentColor
          Accessible.ignored: true
        }

        ColumnLayout
        {
          Layout.fillWidth: true
          spacing: 0

          Label
          {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: qsTr( "Editing" )
            elide: Text.ElideRight
            color: theme.accentColor
            font.bold: true
            font.pointSize: theme.fontSizeCaption
          }

          PlainLabel
          {
            Layout.fillWidth: true
            text: chatMessageListModel.editPreviewText
            font.pixelSize: 12
            font.italic: themeController.drawsItalic( text, themeController.fontRevision )
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
          }
        }

        IconButton
        {
          name: "close"
          text: qsTr( "Cancel editing" )
          onClicked: chatMessageListModel.cancelEdit()
        }
      }
    }

    // Reply mode: a banner appears above the input field showing the
    // quoted text (and, in a group chat, who sent it); sending while
    // that banner is up sends a reply referencing that message. Unlike
    // the selection bar, this sits *above* send_row rather than
    // replacing it -- the input itself stays usable the whole time,
    // sendMessage() already picks up whatever startReply() set up on its
    // own (see ChatMessageListModel's own doc comment), nothing to wire
    // through here beyond showing/hiding this banner and offering a way
    // to cancel it.
    Rectangle
    {
      id: reply_banner
      Layout.fillWidth: true
      Layout.margins: visible ? 8 : 0
      visible: chatMessageListModel.replyActive
      Layout.preferredHeight: visible ? reply_banner_row.implicitHeight + 12 : 0 // the layout's size, as the edit banner's
      color: theme.infoBannerColor
      border.color: theme.infoBannerBorderColor
      border.width: visible ? 1 : 0
      radius: theme.chipRadius

      RowLayout
      {
        id: reply_banner_row
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        ColumnLayout
        {
          Layout.fillWidth: true
          spacing: 0

          PlainLabel
          {
            Layout.fillWidth: true
            // Only in a group chat -- same convention MessageBubble.qml's
            // own sender_label/reply_quote_block already establish; a
            // private 1-to-1 chat needs no name line to disambiguate who
            // said the quoted text.
            visible: text.length > 0 && message_list_view.isGroupChat
            text: chatMessageListModel.replyPreviewSenderName
            color: chatMessageListModel.replyPreviewSenderColor.length > 0 ? chatMessageListModel.replyPreviewSenderColor : theme.accentColor
            font.bold: true
            font.pointSize: theme.fontSizeCaption
            elide: Text.ElideRight
          }

          RowLayout
          {
            Layout.fillWidth: true
            spacing: 4

            // Quoting a voice note or a file: its glyph before the text, same
            // as MessageBubble.qml's own reply_quote_block.
            Icon
            {
              visible: chatMessageListModel.replyPreviewIconName.length > 0
              name: chatMessageListModel.replyPreviewIconName.length > 0 ? chatMessageListModel.replyPreviewIconName : "file"
              size: 14
              color: theme.textSecondaryColor
            }

            PlainLabel
            {
              Layout.fillWidth: true
              text: chatMessageListModel.replyPreviewText
              font.pixelSize: 12
              font.italic: themeController.drawsItalic( text, themeController.fontRevision )
              // WhatsApp/Telegram-style cap, matching MessageBubble.qml's
              // own reply_quote_block Text -- the 140-char data-layer cap
              // (ChatMessageListModel::truncatedExcerpt()) alone still let a
              // long single-word-free message wrap several lines here before
              // ever eliding.
              wrapMode: Text.Wrap
              maximumLineCount: 2
              elide: Text.ElideRight
            }
          }
        }

        IconButton
        {
          name: "close"
          text: qsTr( "Cancel reply" )
          onClicked: chatMessageListModel.cancelReply()
        }
      }
    }

    // The chat text limit (TextRules::c_maxChatTextLength, counted in the
    // same UTF-16 units as TextArea.length): a counter in the last 500
    // characters, and past the limit Send is disabled and the text can go
    // as a .txt attachment instead. Not in the room of whoever is online
    // now, whose own counter (inside the field) stops a BEEP long before.
    RowLayout
    {
      id: text_limit_row
      readonly property int length: message_text_area.length
      readonly property bool isOverLimit: length > appController.maxChatTextLength
      // "Send as file" refused this text: past the bound of a file made here. Until the text changes.
      property bool tooLongForAFile: false
      onLengthChanged: text_limit_row.tooLongForAFile = false
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.topMargin: 4
      visible: send_row.visible && !conversation_screen.isDefaultChat && length > appController.maxChatTextLength - 500
      spacing: 8

      PlainLabel
      {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.pointSize: theme.fontSizeCaption
        color: text_limit_row.isOverLimit ? theme.dangerColor : theme.textSecondaryColor
        text: text_limit_row.tooLongForAFile ? qsTr( "Too long to send as a file." )
          : text_limit_row.isOverLimit
          ? qsTr( "Too long for a message: %1 of %2 characters." ).arg( text_limit_row.length ).arg( appController.maxChatTextLength )
          : qsTr( "%1 of %2 characters" ).arg( text_limit_row.length ).arg( appController.maxChatTextLength )
      }

      ActionButton
      {
        objectName: "sendAsFileButton"
        visible: text_limit_row.isOverLimit
        iconName: "paperclip"
        text: qsTr( "Send as file" )
        onClicked:
        {
          // Cleared on sentAsFile(); refused at once past the bound of a file made here, the text kept and the row saying so.
          text_limit_row.tooLongForAFile = !fileTransferController.sendTextAsFile( conversation_screen.chatId, message_text_area.text )
        }
      }
    }

    // Why the room's last BEEP was not sent, until the text changes or
    // somebody arrives -- the result where the person acted.
    PlainLabel
    {
      id: default_chat_notice_label
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.topMargin: 6
      visible: send_row.visible && conversation_screen.isDefaultChat && text.length > 0
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.Wrap
      font.pointSize: theme.fontSizeCaption
      color: theme.dangerColor
      text: conversation_screen.defaultChatNotice
      Accessible.role: Accessible.AlertMessage
      Accessible.name: text
      onTextChanged: function() { if( default_chat_notice_label.text.length > 0 ) default_chat_notice_label.Accessible.announce( default_chat_notice_label.text, Accessible.Polite ) }
    }

    // The "@" list, right above the field it completes (MentionPicker.qml).
    MentionPicker
    {
      id: mention_picker
      objectName: "mentionPicker"
      Layout.fillWidth: true
      Layout.leftMargin: 8
      Layout.rightMargin: 8
      Layout.topMargin: 6
      Layout.preferredHeight: implicitHeight
      showsCurrent: conversation_screen.isDesktop
      groupId: conversation_screen.chatId
      groupAvatarVersion: conversation_screen.chatAvatarVersion
      groupColorHex: conversation_screen.chatColorHex
      onPicked: ( candidate ) => conversation_screen.pickMention( candidate )
      onClosed: conversation_screen.mentionAt = -1
    }

    // The preset messages, opened from the "+" menu (PresetMessagePicker.qml).
    // While the composer holds an edit or a reply a tap inserts: sending
    // something else then would surprise.
    PresetMessagePicker
    {
      id: preset_message_picker
      objectName: "presetMessagePicker"
      Layout.fillWidth: true
      Layout.leftMargin: 8
      Layout.rightMargin: 8
      Layout.topMargin: 6
      Layout.preferredHeight: implicitHeight
      showsCurrent: conversation_screen.isDesktop
      focusesFilter: conversation_screen.isDesktop
      insertsOnTap: conversation_screen.editing || chatMessageListModel.replyActive
      onSendRequested: ( preset_id ) => conversation_screen.sendPresetMessage( preset_id )
      onInsertRequested: ( text ) =>
      {
        preset_message_picker.close()
        send_row.insertText( text )
      }
      // The keyboard's focus goes back to the composer on a desktop; on a
      // phone that would open the keyboard nobody asked for.
      onClosed: if( conversation_screen.isDesktop ) conversation_screen.focusComposer()
      // Over the conversation in its own column: Back gives it back.
      onManageRequested:
      {
        preset_message_picker.close()
        conversation_screen.StackView.view.push( Qt.resolvedUrl( "PresetMessagesScreen.qml" ) )
      }
    }

    // What Send will send besides the text: a screenshot today.
    StagedAttachmentStrip
    {
      id: staged_strip
      objectName: "stagedAttachmentStrip"
      Layout.fillWidth: true
      Layout.preferredHeight: implicitHeight
      compact: low_room.stage > 0
      files: conversation_screen.stagedFiles
      onRemoveRequested: ( index ) => conversation_screen.unstageFile( index )
    }

    RowLayout
    {
      id: send_row
      Layout.fillWidth: true
      Layout.margins: 8
      Layout.leftMargin: 4
      spacing: 4
      visible: ( !conversation_screen.isCustomGroup || conversation_screen.isLocalUserMember ) && !conversation_screen.isWaitingForAcceptance
               && !conversation_screen.isDefaultChatCapped && !conversation_screen.isDefaultChatReceiveOnly && !chatMessageListModel.selectionActive
      onVisibleChanged: if( !send_row.visible ) preset_message_picker.close() // it goes with the composer

      // TextArea's own natural line height, used below to cap growth at 5
      // lines -- QtQuick.Controls has no separate "MultiLineEdit" type;
      // TextArea is the multi-line counterpart to TextField (Text vs.
      // TextEdit underneath), the standard "grows with content, inside a
      // ScrollView once it outgrows its cap" idiom.
      readonly property real singleLineHeight: Math.ceil( message_text_area.font.pixelSize * 1.3 )
      // Fewer in a low page: the field scrolls its text sooner, never past the page's edge.
      readonly property real maxInputHeight: Math.min( singleLineHeight * 5 + message_text_area.topPadding + message_text_area.bottomPadding,
        low_room.stage < 2 ? Infinity : Math.max( singleLineHeight + message_text_area.topPadding + message_text_area.bottomPadding,
                                                  low_room.height - staged_strip.compactHeight - 32 ) )

      function sendCurrentText()
      {
        // A phone's keyboard may still hold the word being typed apart (its
        // preedit), outside the field's text: it is part of the message.
        Qt.inputMethod.commit()
        // What waits in the strip leaves with Send, before the text: the text reads as its caption.
        if( !chatMessageListModel.editActive && conversation_screen.stagedFiles.length > 0 )
          conversation_screen.sendStagedFiles()
        if( message_text_area.text.trim().length === 0 || text_limit_row.isOverLimit )
          return
        if( conversation_screen.defaultChatOverLimit || conversation_screen.defaultChatPausing || chatMessageListModel.sendPending )
          return

        // Editing: the text replaces the edited message's; the composer gets
        // back what it held before (the model's editChanged() does it).
        if( chatMessageListModel.editActive )
        {
          chatMessageListModel.sendMessage( message_text_area.text, conversation_screen.mentionHints )
          conversation_screen.mentionHints = []
          return
        }

        // A refusal keeps the text (and the draft): only a sent message
        // empties the field, when Core answers (takeSendAnswer()).
        chatMessageListModel.sendMessage( message_text_area.text, conversation_screen.mentionHints )
      }

      // Replaces the selection, if any, else inserts at the caret -- what
      // typing the text would have done: an emoji, a preset message.
      function insertText( text )
      {
        if( message_text_area.selectionStart !== message_text_area.selectionEnd )
          message_text_area.remove( message_text_area.selectionStart, message_text_area.selectionEnd )
        message_text_area.insert( message_text_area.cursorPosition, text )
        message_text_area.forceActiveFocus()
      }

      // Leftmost slot: the "+" menu normally, a trash button once
      // recording or previewing a voice note -- same 40x40 slot, never
      // both at once since the three states are mutually exclusive.
      ComposerActionsMenu
      {
        id: composer_actions_menu
        visible: !conversation_screen.recordingVoiceMessage && !conversation_screen.voicePreviewReady
        // Every chat but BEEP takes a file -- a legacy peer's too: the
        // bridge's file transfer engine carries it over its file port.
        canSendFile: !conversation_screen.isDefaultChat
        // A group or a private chat, never BEEP; never a BeeBEEP 5 peer's private chat, which reads a poll as text and cannot vote.
        canSendPoll: !conversation_screen.isDefaultChat && !conversation_screen.isLegacyPeer
        canTakeScreenshot: screenshotTaker.available && !screenshotTaker.busy && !screenshotTaker.full && !conversation_screen.stripFull
                           && !conversation_screen.isDefaultChat && screenshotTaker.takeBlockedNote.length === 0
        // Turned off by the administrator, the entry stays, its note the reason (a press says it too).
        screenshotNote: screenshotTaker.available && !conversation_screen.isDefaultChat ? screenshotTaker.takeBlockedNote : ""
        canPickMedia: mediaPicker.available && !mediaPicker.busy && !conversation_screen.isDefaultChat
        // A desktop, where code is pasted; never BEEP, the room of one short line.
        canSendCode: conversation_screen.isDesktop && !conversation_screen.isDefaultChat
        // What they make is sent as a file: where a file goes.
        miniApps: conversation_screen.isDefaultChat ? [] : pluginController.chatMenuApps
        onTriggered: ( action ) =>
        {
          if( action === "pickMedia" )
            conversation_screen.pickMedia()
          else if( action === "sendFile" )
            attachment_file_dialog.open()
          else if( action === "poll" )
          {
            conversation_screen.closeMentionList()
            conversation_screen.StackView.view.push( Qt.resolvedUrl( "PollCreateScreen.qml" ), { chatId: conversation_screen.chatId } )
          }
          else if( action === "sendCode" )
          {
            conversation_screen.closeMentionList()
            conversation_screen.StackView.view.push( Qt.resolvedUrl( "CodeComposeScreen.qml" ), { chatId: conversation_screen.chatId } )
          }
          else if( action === "screenshot" )
            conversation_screen.takeScreenshot()
          else if( action === "presetMessages" )
          {
            conversation_screen.closeMentionList()
            preset_message_picker.open( "" )
          }
          else if( action.startsWith( "miniApp/" ) )
          {
            const app = pluginController.chatMenuApps.find( candidate => "miniApp/" + candidate.id === action )
            if( app )
              pluginController.playAlone( app.id, app.modeId, conversation_screen.chatId )
          }
        }
      }

      IconButton
      {
        visible: conversation_screen.recordingVoiceMessage || conversation_screen.voicePreviewReady
        name: "trash"
        color: theme.textSecondaryColor
        text: qsTr( "Delete" )
        onClicked:
        {
          if( conversation_screen.recordingVoiceMessage )
            conversation_screen.cancelVoiceRecording()
          else
            conversation_screen.discardVoicePreview()
        }
      }

      FileDialog
      {
        id: attachment_file_dialog
        title: qsTr( "Choose a file to send" )
        // The administrator's file types alone, when beebeep.rc lists them; Core refuses whatever else gets through.
        nameFilters: fileTransferController.pickerNameFilters()
        // The home folder at first, whatever folder the process started in (started from a menu,
        // that was the home folder by chance); afterwards wherever the person last went.
        Component.onCompleted: attachment_file_dialog.currentFolder = appController.homeFolderUrl
        // A computer's file waits in the strip as a drop's does; a phone's picker gives what the strip cannot always read (a content URL).
        onAccepted:
        {
          if( conversation_screen.isDesktop )
            conversation_screen.stageFiles( [ selectedFile ] )
          else
            fileTransferController.sendFile( conversation_screen.chatId, selectedFile )
        }
      }

      // Desktop only: Android/iOS already have the system keyboard's
      // own emoji pane. Hidden, like the composer pill, while recording
      // or previewing a voice note. Qt.NoFocus on the button and no
      // focus on the picker: the caret stays in message_text_area, so
      // typing continues while it is open.
      IconButton
      {
        id: emoji_button
        visible: conversation_screen.isDesktop && !conversation_screen.recordingVoiceMessage && !conversation_screen.voicePreviewReady
        name: "smile"
        color: composer_emoji_picker.opened ? theme.accentColor : theme.textSecondaryColor
        text: qsTr( "Emoji" )
        focusPolicy: Qt.NoFocus
        onClicked:
        {
          if( composer_emoji_picker.opened )
            composer_emoji_picker.close()
          else
            composer_emoji_picker.open()
        }
        onVisibleChanged:
        {
          if( !visible )
            composer_emoji_picker.close()
        }
      }

      // Parented to send_row with CloseOnPressOutsideParent: a click on
      // the composer itself (moving the caret, the emoji button toggling
      // it shut) never closes it first; one anywhere else does.
      EmojiPicker
      {
        id: composer_emoji_picker
        // Opens towards the composer from the emoji button's leading edge:
        // a Popup's x is never mirrored, so right to left it is computed
        // from the button's right edge instead.
        x: emoji_button.LayoutMirroring.enabled ? emoji_button.x + emoji_button.width - width : emoji_button.x
        y: -height - 8
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        onEmojiPicked: ( emoji ) => send_row.insertText( emoji )
      }


      // Recording indicator -- replaces the input box below for as long as
      // conversation_screen.recordingVoiceMessage is true. Deliberately no
      // blinking/color-changing polish -- a plain red dot + the elapsed clock, "0:03"
      // is enough to ship.
      Rectangle
      {
        Layout.fillWidth: true
        Layout.preferredHeight: 40
        visible: conversation_screen.recordingVoiceMessage
        radius: theme.touchTargetSize / 2
        color: theme.inputFieldColor
        border.color: theme.inputBorderColor
        border.width: 1

        RowLayout
        {
          anchors.fill: parent
          anchors.margins: 8
          spacing: 8

          Rectangle
          {
            width: 10
            height: 10
            radius: 5
            color: theme.dangerColor
          }

          // "4:31 · 29 seconds left" in the last 30 seconds: words, never a colour alone. Announced once, when the
          // countdown appears -- not at each second.
          PlainLabel
          {
            id: voice_recording_clock
            objectName: "voiceRecordingClock"
            readonly property bool countdownShown: conversation_screen.voiceRecordingSecondsLeft > 0
            readonly property string countdownText: qsTr( "%n seconds left", "", conversation_screen.voiceRecordingSecondsLeft )
            Layout.fillWidth: true
            text: appController.clockDuration( conversation_screen.voiceRecordingElapsedMs )
              + ( countdownShown ? " \u00b7 " + countdownText : "" )
            elide: Text.ElideRight
            font.pointSize: theme.fontSizeCaption
            onCountdownShownChanged: if( countdownShown ) voice_recording_clock.Accessible.announce( countdownText, Accessible.Polite )
          }
        }
      }

      // Preview state -- recording stopped, not yet sent. Play/pause +
      // seekable waveform + elapsed/total, the same shape as the bubble
      // side, played by voicePlaybackController from the recorder's memory.
      Rectangle
      {
        id: voice_preview_row
        Layout.fillWidth: true
        Layout.preferredHeight: 40
        visible: conversation_screen.voicePreviewReady
        radius: theme.touchTargetSize / 2
        color: theme.inputFieldColor
        border.color: theme.inputBorderColor
        border.width: 1

        RowLayout
        {
          anchors.fill: parent
          anchors.margins: 8
          spacing: 8

          RoundIconButton
          {
            objectName: "voicePreviewPlayButton"
            readonly property bool isPlaying: conversation_screen.voicePreviewLoaded && voicePlaybackController.isPlaying
            Layout.preferredWidth: 30
            Layout.preferredHeight: 30
            iconSize: 18
            name: isPlaying ? "pause" : "play"
            text: isPlaying ? qsTr( "Pause" ) : qsTr( "Play" )
            onClicked: voicePlaybackController.togglePreview( conversation_screen.voicePreviewToken )
          }

          VoiceWaveform
          {
            readonly property real positionMs: conversation_screen.voicePreviewLoaded ? voicePlaybackController.positionMs : 0
            readonly property real totalMs: Math.max( conversation_screen.voicePreviewLoaded ? voicePlaybackController.durationMs : 0, conversation_screen.voicePreviewDurationMs, 1 )
            Layout.fillWidth: true
            Layout.preferredHeight: 22
            bars: conversation_screen.voicePreviewWaveformBars
            progress: positionMs / totalMs
            onSeekRequested: ( fraction ) => conversation_screen.playVoicePreviewFrom( Math.round( fraction * totalMs ) )
          }

          PlainLabel
          {
            text: appController.clockDuration( conversation_screen.voicePreviewLoaded ? voicePlaybackController.positionMs : 0 ) + " / " + appController.clockDuration( conversation_screen.voicePreviewDurationMs )
            font.pointSize: theme.fontSizeCaption
            color: theme.textPrimaryColor
          }
        }
      }

      // The composer pill: a plain ScrollView/TextArea pair has no
      // visible boundary of its own, so it sits in an explicit rounded
      // field -- a full pill at one line, rounded-rect as it grows.
      Rectangle
      {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min( message_text_area.implicitHeight, send_row.maxInputHeight ) + 16
        visible: !conversation_screen.recordingVoiceMessage && !conversation_screen.voicePreviewReady
        radius: theme.touchTargetSize / 2
        color: theme.inputFieldColor
        border.color: theme.inputBorderColor
        border.width: 1

        ScrollView
        {
          anchors.fill: parent
          anchors.margins: 8
          anchors.leftMargin: 14
          // The room's counter sits inside the field's trailing edge: the text never runs under it.
          anchors.rightMargin: default_chat_counter.visible ? default_chat_counter.width + 12 : 8
          clip: true

          ManyLineField
          {
            id: message_text_area
            objectName: "messageTextArea"
            wrapMode: TextArea.Wrap
            color: theme.textPrimaryColor
            placeholderTextColor: "transparent" // FieldHint shows it
            background: null
            // Short on purpose -- the field is narrow enough on a phone-
            // width window (attach/send buttons + margins on both sides)
            // that a longer phrase truncates to near-illegibility instead
            // of actually helping.
            placeholderText: conversation_screen.isDefaultChat ? qsTr( "Send a BEEP…" ) : qsTr( "Message" )
            // Named by what it shows when empty: the field has no label of its own.
            Accessible.name: placeholderText

            FieldHint
            {
              field: message_text_area
            }

            // The compose-side hook --
            // conversation_screen.handleComposeTextChanged() does all the
            // actual empty<->non-empty transition detection, this just
            // forwards every raw change to it. Every change is also the
            // chat's draft (blank clears it), named by this screen's own
            // chatId, never by whichever chat the model shows by then.
            // A word still being composed is typing too: the keyboard holds it apart from `text`.
            onPreeditTextChanged:
            {
              if( !conversation_screen.restoringDraft )
                conversation_screen.handleComposeTextChanged( text + preeditText )
            }
            onTextChanged:
            {
              if( !conversation_screen.restoringDraft )
                conversation_screen.handleComposeTextChanged( text + preeditText )
              if( !conversation_screen.editing ) // an edit is not the draft
                chatMessageListModel.saveDraft( conversation_screen.chatId, text )
              conversation_screen.defaultChatNotice = ""
              if( text.length === 0 )
                conversation_screen.mentionHints = []
              Qt.callLater( conversation_screen.updateMentionList )
            }
            onCursorPositionChanged: Qt.callLater( conversation_screen.updateMentionList )

            // While the "@" list is open the keys that move in it, pick
            // and close it are its own; otherwise the field's.
            Keys.onUpPressed: ( event ) =>
            {
              event.accepted = mention_picker.opened
              if( mention_picker.opened )
                mention_picker.moveUp()
            }
            Keys.onDownPressed: ( event ) =>
            {
              event.accepted = mention_picker.opened
              if( mention_picker.opened )
                mention_picker.moveDown()
            }
            tabPicks: mention_picker.opened
            onTabPicked: mention_picker.pickCurrent()

            // Return sends (matching the single-line TextField's own
            // onAccepted behavior this replaces); Shift+Return inserts an
            // actual newline for whoever wants one, the usual chat-app
            // convention once Return itself is claimed for sending.
            Keys.onEscapePressed: ( event ) =>
            {
              if( mention_picker.opened )
              {
                conversation_screen.dismissedMentionAt = conversation_screen.mentionAt
                conversation_screen.closeMentionList()
                event.accepted = true
                return
              }
              if( composer_emoji_picker.opened )
              {
                composer_emoji_picker.close()
                event.accepted = true
                return
              }
              if( preset_message_picker.opened )
              {
                preset_message_picker.close()
                event.accepted = true
                return
              }
              if( chatMessageListModel.editActive )
              {
                chatMessageListModel.cancelEdit()
                event.accepted = true
                return
              }
              event.accepted = false
            }

            // The main Enter (Key_Return) and a number pad's (Key_Enter) alike: each sends, with Shift each
            // starts a new line.
            function onEnter( event )
            {
              if( mention_picker.opened )
              {
                mention_picker.pickCurrent()
                event.accepted = true
                return
              }
              if( event.modifiers & Qt.ShiftModifier )
              {
                event.accepted = false // let TextArea insert the newline itself
                return
              }
              send_row.sendCurrentText()
              event.accepted = true
            }
            Keys.onReturnPressed: ( event ) => message_text_area.onEnter( event )
            Keys.onEnterPressed: ( event ) => message_text_area.onEnter( event )

            // Ctrl+V (Cmd+V, Shift+Insert): before the field's own paste (Keys run before the item), a picture or
            // files are the screen's; anything else is left to the field, which pastes text as ever.
            Keys.onPressed: ( event ) =>
            {
              event.accepted = event.matches( StandardKey.Paste ) && conversation_screen.pasteFromClipboard()
            }

            // A long-press on the message input field opens a context menu
            // with "Paste" -- "Paste image" for a picture -- only when the
            // clipboard actually has something to paste.
            // Two TapHandlers, not one MouseArea: a TapHandler keeps its
            // passive grab until its own gesture is recognized, so neither
            // one interferes with message_text_area's own normal
            // left-click-to-position-caret/touch-to-select handling -- an
            // ordinary MouseArea sitting on top would exclusively grab every
            // press, breaking that. pasteKind() is checked before popup() is
            // even called, rather than via the MenuItem's own visible
            // property, so a clipboard with nothing useful in it never shows
            // an empty menu at all.
            function maybeOpenPasteMenu()
            {
              const kind = clipboardController.pasteKind()
              if( kind.length === 0 )
                return
              const menu = conversation_screen.popup( "paste", message_text_area )
              menu.pastesImage = kind === "image"
              menu.popup()
            }

            TapHandler
            {
              acceptedButtons: Qt.RightButton
              // Not a touchscreen's: Qt checks acceptedButtons only on a single-point
              // event, so a finger's tap would open it too (a touch has the long press).
              acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
              onTapped: message_text_area.maybeOpenPasteMenu()
            }

            TapHandler
            {
              onLongPressed: message_text_area.maybeOpenPasteMenu()
            }

            Component
            {
              id: paste_menu_component

              Menu
              {
                id: paste_menu
                /** The clipboard holds a picture to paste, read as the menu opens. */
                property bool pastesImage: false

                // A picture the administrator's file types block: the entry stays, its note the reason.
                CardMenuItem
                {
                  objectName: "pasteMenuItem"
                  text: paste_menu.pastesImage ? qsTr( "Paste image" ) : qsTr( "Paste" ) // plain: our own two words
                  note: paste_menu.pastesImage ? screenshotTaker.pasteBlockedNote : ""
                  muted: note.length > 0
                  onTriggered:
                  {
                    if( muted )
                      composer_actions_menu.notify( note ) // the menu is closing: the "+" says it
                    else if( !conversation_screen.pasteFromClipboard() )
                      message_text_area.paste()
                  }
                }
              }
            }
          } // TextArea
        } // ScrollView

        // The bytes a BEEP has left, a bare number counting down: the
        // secondary colour, the warning one from 20 left, the danger one
        // below 0 -- where the number itself is negative, so the state is
        // never told by the colour alone. Announced politely as it crosses
        // 20, 10 and 0 going down, never at every keystroke.
        PlainLabel
        {
          id: default_chat_counter
          property int lastAnnounced: appController.maxDefaultChatBytes
          visible: conversation_screen.isDefaultChat
          anchors.right: parent.right
          anchors.rightMargin: 14
          anchors.bottom: parent.bottom
          anchors.bottomMargin: 8 + message_text_area.topPadding
          // Wide enough for the number with its sign, in tabular figures: the field's text keeps its place as it changes.
          width: default_chat_counter_metrics.advanceWidth
          horizontalAlignment: Text.AlignRight
          font.pointSize: theme.fontSizeCaption
          font.features: { "tnum": 1 }
          color: conversation_screen.defaultChatBytesLeft < 0 ? theme.dangerColor
            : conversation_screen.defaultChatBytesLeft <= 20 ? theme.warningTextColor
            : theme.textSecondaryColor
          text: conversation_screen.defaultChatBytesLeft
          Accessible.role: Accessible.StaticText
          Accessible.name: qsTr( "%n left", "", conversation_screen.defaultChatBytesLeft )

          TextMetrics
          {
            id: default_chat_counter_metrics
            font: default_chat_counter.font
            text: appController.maxDefaultChatBytes < 1000 ? "-999" : "-9999"
          }

          Connections
          {
            target: conversation_screen
            function onDefaultChatBytesLeftChanged()
            {
              const left = conversation_screen.defaultChatBytesLeft
              const previous = default_chat_counter.lastAnnounced
              default_chat_counter.lastAnnounced = left
              if( !conversation_screen.isDefaultChat || conversation_screen.restoringDraft )
                return
              for( const mark of [ 20, 10, 0 ] )
              {
                if( previous > mark && left <= mark )
                {
                  default_chat_counter.Accessible.announce( default_chat_counter.Accessible.name, Accessible.Polite )
                  return
                }
              }
            }
          }
        }
      } // Rectangle (bordered input container)

      // The one accent circle at the row's end: this exact slot swaps to
      // the mic icon whenever there's no text to send and this chat can
      // actually take a voice note (Core::sendVoiceMessage() rejects
      // ID_DEFAULT_CHAT exactly like sendFile() does, so the mic never
      // appears there either -- same isDefaultChat gate the "Send a
      // file" button above already uses). Recording/preview each take
      // over this same button (stop / send-the-preview) rather than
      // adding new buttons elsewhere.
      IconButton
      {
        id: send_button
        objectName: "sendButton"
        /** The microphone it would record with is not there: greyed, its description and a tap say why -- live with the devices. */
        readonly property bool microphoneMissing: send_button.name === "mic" && audioDevices.microphoneMissing
        //: The voice message button's reason, said by a screen reader and a tap: no microphone is connected.
        readonly property string microphoneMissingText: qsTr( "No microphone found: connect one to record" )
        /** Another conversation, in a window of its own, is recording: one microphone for all. Still pressable, as without one. */
        readonly property bool microphoneTaken: send_button.name === "mic" && !!voiceRecorder.user && voiceRecorder.user !== conversation_screen
        readonly property string microphoneTakenText: qsTr( "Another chat is recording a voice message" )
        /**
         * It cannot be used now -- disabled, or the microphone missing (still pressable: a tap says why): the disc grey.
         *
         * **Deliberately a grey disc, not a faded accent one**: half the accent still read as a live
         * button, in the dark theme above all; the glyph keeps its colour on it, as on the accent.
         */
        readonly property bool unusable: !send_button.enabled || send_button.microphoneMissing || send_button.microphoneTaken
        /** Nothing to send would make it the mic; never while the administrator turns voice messages off: then a Send with nothing to send. */
        readonly property bool sendsWhenIdle: conversation_screen.hasTextToSend || conversation_screen.isDefaultChat
          || conversation_screen.stagedFiles.length > 0 || !appController.mayRecordVoiceMessages
        name: conversation_screen.editing ? "check"
          : conversation_screen.recordingVoiceMessage ? "stop"
          : conversation_screen.voicePreviewReady ? "send"
          : send_button.sendsWhenIdle ? "send"
          : "mic"
        color: theme.textOnAccentColor
        icon.color: theme.textOnAccentColor // disabled too: on the grey disc, never IconButton's disabled grey on grey
        // The paper plane flies along the reading direction; the mic and
        // the stop square are symmetric, so flipping them changes nothing.
        mirrorInRtl: true
        panelOnFocus: true
        // **Deliberately never the focus on a press** (Tab still reaches it):
        // a phone's keyboard stays open across a send, as in WhatsApp. Taken
        // on the press, the focus closed the keyboard, the resized window slid
        // the composer down under the finger and the release missed the
        // button: nothing was sent.
        focusPolicy: Qt.TabFocus

        background: Rectangle
        {
          radius: width / 2
          color: send_button.unusable ? theme.textDisabledColor : send_button.down ? theme.accentStrongColor : theme.accentColor
        }
        // Text kept for accessibility/tooltip even though the button is
        // icon-only -- Qt Quick Controls surfaces AbstractButton.text as
        // the accessible name regardless of display mode.
        text: conversation_screen.editing ? qsTr( "Save edit" )
          : conversation_screen.recordingVoiceMessage ? qsTr( "Stop recording" )
          : conversation_screen.voicePreviewReady ? qsTr( "Send" )
          : send_button.sendsWhenIdle ? qsTr( "Send" )
          : qsTr( "Record a voice message" )
        // The mic works for a legacy peer too: the old side receives the
        // voice note as a downloadable file and plays it.
        enabled: conversation_screen.editing ? ( conversation_screen.hasTextToSend && !text_limit_row.isOverLimit )
          : conversation_screen.recordingVoiceMessage || conversation_screen.voicePreviewReady
          || ( conversation_screen.hasTextToSend && !text_limit_row.isOverLimit
               && !conversation_screen.defaultChatOverLimit && !conversation_screen.defaultChatPausing )
          || ( !conversation_screen.hasTextToSend && !conversation_screen.isDefaultChat
               && ( appController.mayRecordVoiceMessages || conversation_screen.stagedFiles.length > 0 ) )
        // The room's pause after a BEEP, said in words: the dimmed button alone would be a state told by its look.
        Accessible.description: send_button.microphoneMissing ? send_button.microphoneMissingText
          : send_button.microphoneTaken ? send_button.microphoneTakenText
          : conversation_screen.isDefaultChat && conversation_screen.defaultChatPausing ? qsTr( "Wait a moment before the next BEEP" ) : ""
        onClicked:
        {
          if( conversation_screen.editing )
            send_row.sendCurrentText()
          else if( conversation_screen.voicePreviewReady )
            conversation_screen.sendVoicePreview()
          else if( conversation_screen.hasTextToSend || conversation_screen.stagedFiles.length > 0 )
            send_row.sendCurrentText()
          else if( send_button.microphoneMissing )
            send_button.confirm( send_button.microphoneMissingText )
          else if( send_button.microphoneTaken )
            send_button.confirm( send_button.microphoneTakenText )
          else
            conversation_screen.toggleVoiceRecording()
        }
      }
    }

    // The recordingFailed() surface -- a
    // plain inline hint under send_row rather than a dialog, cleared the
    // next time recording starts (toggleVoiceRecording()).
    PlainLabel
    {
      Layout.fillWidth: true
      Layout.leftMargin: 8
      Layout.rightMargin: 8
      visible: text.length > 0
      text: conversation_screen.voiceRecorderErrorText
      // Centred like the room's notice above it: an error under the composer reads as the screen's, not the field's.
      horizontalAlignment: Text.AlignHCenter
      color: theme.dangerColor
      font.pointSize: theme.fontSizeCaption
      wrapMode: Text.Wrap
      Accessible.role: Accessible.AlertMessage
      Accessible.name: text
    }
  }

  // A message of another chat, while this one covers the chat list: one
  // line over the top of the messages, under whatever the chat keeps there.
  OtherChatLine
  {
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.margins: 8
    y: message_list_view.y + 8
    shown: conversation_screen.onScreen && !conversation_screen.besideList && !conversation_screen.inOwnWindow && notificationController.inChatNotice.shown
  }

  // Files dragged from the desktop onto the open chat wait in its strip until Send
  // (FileDropArea.qml; desktop only, refused where attaching leads nowhere).
  FileDropArea
  {
    id: conversation_drop_area
    anchors.fill: parent
    chatId: conversation_screen.chatId
    chatTitle: conversation_screen.chatTitle
    onFilesDropped: ( urls ) => conversation_screen.stageFiles( urls )
  }
}
