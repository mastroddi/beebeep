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
import QtQuick.Layouts
import "DateTimeFormat.js" as DateTimeFormat
import "FileSizeText.js" as FileSizeText

// One row in ConversationScreen.qml's ListView, bound to
// ChatMessageListModel's roles (see src/ui/ChatMessageListModel.h). Own
// messages align right on the tinted bubbleOwnColor with no border;
// everyone else's align left on the neutral bubbleReceivedColor with a
// thin border, both on the chat's own tinted background (the mainstream
// convention). The corner nearest the sender is drawn sharper so the
// bubble points at them. Plain Rectangle/Text, no style-specific
// properties, so it looks identical under every Quick Controls style.
// deliveryState is only meaningful (and only shown) for isOwnMessage --
// one tick until Delivered, a double tick from then on, in the accent
// once Read, "!" on Failed.
Item
{
  id: message_bubble

  // A pack received in a chat, the words of its card to come: worded and
  // translated before the code, so every language has them on the day it
  // lands. **Deliberately never called until then**: a function, not a
  // property, so no instance holds the list.
  function packCardWords()
  {
    return [
      //: A received pack's caption, as "Picture: %1": %1 the pack's name.
      QT_TR_NOOP( "Pack: %1" ),
      //: The received pack's button, once the file is here.
      //: A button: the verb.
      QT_TR_NOOP( "Install" ),
      //: The name a screen reader says for that button: %1 the pack's name.
      QT_TR_NOOP( "Install the pack %1" ),
      //: The received pack's card once it is in place.
      QT_TR_NOOP( "Installed" )
    ]
  }

  // A style received in a chat, the words of its card to come (the pack's
  // Install and Installed serve it too). **Deliberately never called until
  // then**: a function, not a property, so no instance holds the list.
  function styleCardWords()
  {
    return [
      //: A received style's caption, as "Pack: %1": a style for BeeBEEP, colors, corners and a chat background. %1 the style's name.
      QT_TR_NOOP( "Style: %1" ),
      //: The name a screen reader says for the card's Install: %1 the style's name.
      QT_TR_NOOP( "Install the style %1" )
    ]
  }

  readonly property bool isOwn: model.isOwnMessage
  /** The side the bubble hugs: an own one the trailing edge -- the right, or the left under a right-to-left layout (LayoutMirroring swaps the anchors, not these explicit radii). */
  readonly property bool hugsRight: isOwn !== message_bubble.LayoutMirroring.enabled
  readonly property real maxBubbleWidth: width * 0.78

  // A photo album (ChatMessageListModel's album roles): its first message
  // draws every tile, the others -- and a photo deleted from it -- nothing.
  readonly property bool isAlbumHead: model.albumIndex === 0
  readonly property bool isAlbumHiddenRow: model.albumIndex > 0 || model.albumHidden === true
  // ChatMessage::ReceiptState's own values: Pending 0, Sent 1, Delivered 2,
  // Read 3, Failed 4. An album shows one tick: the least advanced of its photos.
  readonly property int shownDeliveryState: isAlbumHead ? model.albumDeliveryState : model.deliveryState
  readonly property bool deliveryFailed: shownDeliveryState === 4

  width: ListView.view ? ListView.view.width : implicitWidth
  // The reaction chips overlap the bubble's bottom edge by
  // reactionChipOverlap; whatever of them sticks out below still needs
  // room before the next row.
  visible: !message_bubble.isHiddenPluginInvitation && !message_bubble.isAlbumHiddenRow
  Accessible.ignored: !visible
  height: message_bubble.isHiddenPluginInvitation || message_bubble.isAlbumHiddenRow ? 0
          : ( message_bubble.isAnswerLine ? answer_line.height : bubble_rect.height ) + 8 + day_separator.height + ( reaction_chips.visible ? reaction_chips.height - message_bubble.reactionChipOverlap + 2 : 0 )

  readonly property int reactionChipOverlap: 10

  // Captured at the delegate level: inside reaction_chips' own Repeater
  // delegate, `model` is the Repeater's (the chip's modelData), not this
  // row's, so the chips reach the message through these instead. A group
  // invitation (its fields and where it stands, derived in
  // ChatMessageListModel) and an answer to one, drawn as a centered system
  // line instead of a bubble.
  readonly property var invitationFields: model.invitation
  readonly property bool isInvitation: message_bubble.invitationFields !== undefined && message_bubble.invitationFields.state !== undefined
  // An invitation to a plugin session (chess, a tool), its card built the
  // same way; one the rc policy suppresses (an older bubble, the category
  // disabled since) collapses to nothing.
  readonly property var pluginInvitationFields: model.pluginInvitation
  readonly property bool isPluginInvitation: message_bubble.pluginInvitationFields !== undefined && message_bubble.pluginInvitationFields.state !== undefined
  readonly property bool isHiddenPluginInvitation: model.pluginRowHidden === true
  // Someone tried to reach the local user through a mode that rings and
  // missed (or our own attempt at someone away): one line of the
  // conversation, as an answer is.
  readonly property var missedAttemptFields: model.pluginMissedAttempt
  readonly property bool isMissedAttempt: message_bubble.missedAttemptFields !== undefined && message_bubble.missedAttemptFields.line !== undefined
  // A line BeeBEEP itself wrote (the upgrade nudge and "not delivered")
  // draws the same way: centred, no bubble, nothing to select or react
  // to; its web address is a link.
  readonly property bool isSystemLine: model.systemLine !== undefined && model.systemLine.length > 0
  // A poll: its card in place of the text, which is its question.
  readonly property var pollFields: model.poll
  readonly property bool isPoll: message_bubble.pollFields !== undefined && message_bubble.pollFields.answers !== undefined
  // A code message: its block in place of the text, which is the code.
  readonly property var codeFields: model.code
  readonly property bool isCode: message_bubble.codeFields !== undefined && message_bubble.codeFields.lineCount !== undefined
  // How the model presents the message (ChatMessageListModel::Presentation, mirrored): one role decides it.
  readonly property int presentationLargeEmoji: 1
  readonly property bool isLargeEmoji: model.presentation === message_bubble.presentationLargeEmoji
  // Telegram's sizes as ratios of the body text, so the person's text size scales them: 1-2 emoji x2.5, 3 x2.1, 4 x1.65,
  // 5 and more x1.4. Up to four stand on the chat with no bubble behind them; five and more keep it.
  readonly property real largeEmojiScale: model.emojiCount <= 2 ? 2.5 : model.emojiCount === 3 ? 2.1 : model.emojiCount === 4 ? 1.65 : 1.4
  readonly property bool dropsBubble: message_bubble.isLargeEmoji && model.emojiCount <= 4
  /** What this message's words are written on. */
  readonly property color wordsGround: message_bubble.dropsBubble ? theme.backgroundColor : message_bubble.isOwn ? theme.bubbleOwnColor : theme.bubbleReceivedColor
  // The one place the two colours too faint for the sent bubble in the dark
  // theme are made readable on it: the rest of the dark interface keeps them.
  readonly property color secondaryWordsColor: themeController.legibleOn( theme.textSecondaryColor, message_bubble.wordsGround )
  readonly property color dangerWordsColor: themeController.legibleOn( theme.dangerColor, message_bubble.wordsGround )
  // BEEP's preview of a message it does not take, kept whole in the
  // sender's private chat: its line and "More...", in place of the text.
  readonly property var defaultChatPreviewFields: model.defaultChatPreview
  readonly property bool isDefaultChatPreview: message_bubble.defaultChatPreviewFields !== undefined && message_bubble.defaultChatPreviewFields.kind !== undefined
  // Pointed out for a moment: where BEEP's "More..." landed (ConversationScreen.qml's flashRow()).
  readonly property bool isFlashed: message_bubble.ListView.view !== null && message_bubble.ListView.view.flashedRow === index
  readonly property bool isAnswerLine: ( model.invitationAnswerLine !== undefined && model.invitationAnswerLine.length > 0 )
                                       || ( model.pluginInvitationAnswerLine !== undefined && model.pluginInvitationAnswerLine.length > 0 )
                                       || message_bubble.isSystemLine

  function invitationStateText( state, is_own )
  {
    if( is_own )
    {
      switch( state )
      {
      case "pending":   return qsTr( "Waiting for an answer" );
      case "accepted":  return qsTr( "Accepted" );
      case "declined":  return qsTr( "Declined" );
      //: A status line of an invitation, a session or a file transfer.
      case "withdrawn": return qsTr( "Withdrawn" );
      //: A status line of an invitation, a session or a file transfer.
      case "expired":   return qsTr( "Expired" );
      default: return "";
      }
    }
    switch( state )
    {
    case "member":        return qsTr( "You are a member of this group" );
    case "joining":       return qsTr( "Accepted: joining as soon as %1 is reachable" ).arg( message_bubble.invitationFields.otherName );
    case "accepted":      return qsTr( "You accepted this invitation" );
    case "declined":      return qsTr( "You declined this invitation" );
    case "noLongerValid": return qsTr( "This invitation is no longer valid" );
    case "expired":       return qsTr( "This invitation has expired" );
    default: return "";
    }
  }

  // The sign before where a group invitation stands: a tick for a yes, a
  // cross for a no, a clock while it waits; none for the rest. In the
  // secondary colour: the sign and the words say it, never a colour alone.
  function invitationStateIcon( state )
  {
    switch( state )
    {
    case "accepted":
    case "member":   return "check";
    case "declined": return "close";
    case "pending":
    case "joining":  return "clock";
    default: return "";
    }
  }

  // Where a plugin session invitation stands, in words: the states
  // ChatMessageListModel::pluginInvitationFields() derives. Empty while the
  // buttons show, or where the fallback text below the title already says
  // it (no plugin here). A mode that rings never comes here: its row is a
  // call badge, with the model's own words.
  function pluginInvitationStateText( state, is_own )
  {
    const fields = message_bubble.pluginInvitationFields
    // A shared screen says what is shared, on both sides: a game's "Started" and "Over" read wrong on it.
    if( fields.capturesScreen === true && state === "started" )
      return qsTr( "Sharing in progress…" )
    if( fields.capturesScreen === true && state === "over" )
      return qsTr( "Sharing ended" )
    if( is_own )
    {
      switch( state )
      {
      case "pending":     return qsTr( "Waiting for an answer" );
      case "accepted":    return qsTr( "Accepted: waiting for the others" );
      case "declined":    return qsTr( "Declined" );
      case "busy":        return qsTr( "%1 is already in a session" ).arg( fields.otherName );
      case "unavailable":
        if( fields.isGame === true )
          //: An invitation to a game the other person could not accept: %1 who was invited, %2 the game ("BeeChess").
          return qsTr( "%1 does not have %2, or has games turned off." ).arg( fields.otherName ).arg( fields.pluginName )
        return qsTr( "%1 does not have %2" ).arg( fields.otherName ).arg( fields.pluginName );
      case "noMicrophone": return qsTr( "%1 has no microphone" ).arg( fields.otherName );
      //: A status line of an invitation, a session or a file transfer.
      case "expired":     return qsTr( "Expired" );
      //: A seat is a player's place in a game or session.
      case "replaced":    return qsTr( "The seat went to someone else" );
      //: A status line of an invitation, a session or a file transfer.
      case "started":     return qsTr( "Started" );
      case "suspended":   return qsTr( "Paused" );
      //: A status line of an invitation, a session or a file transfer. 'Over' is the adjective: finished.
      case "over":        return qsTr( "Over" );
      default: return "";
      }
    }
    switch( state )
    {
    case "pending":     return "";
    case "accepted":    return qsTr( "You accepted: waiting for the start" );
    case "declined":    return qsTr( "You declined" );
    case "busy":        return qsTr( "You were already in a session" );
    case "unavailable": return fields.hasPlugin ? qsTr( "Could not be accepted here" ) : "";
    case "noMicrophone": return qsTr( "No microphone found" );
    case "expired":     return qsTr( "This invitation has expired" );
    //: A status line of an invitation, a session or a file transfer.
    case "started":     return qsTr( "Started" );
    case "suspended":   return qsTr( "Paused" );
    //: A status line of an invitation, a session or a file transfer. 'Over' is the adjective: finished.
    case "over":        return qsTr( "Over" );
    default: return "";
    }
  }

  readonly property var messageUuid: model.messageUuid
  /** Who wrote a row no user did: "stranger", "venue", or "" -- the row's menu and the screenshots read it. */
  readonly property string senderOrigin: model.senderOrigin || ""
  readonly property bool isDeleted: model.isDeleted
  readonly property var reactionList: model.reactions

  // Opens the pill + two-page menu sheet for this bubble, anchored to
  // bubble_rect's own on-screen rect.
  /** The menu's "Save as preset message": the conversation opens the new preset's edit screen with this text. */
  function saveAsPreset()
  {
    if( model.text && message_bubble.ListView.view && message_bubble.ListView.view.savePresetMessage )
      message_bubble.ListView.view.savePresetMessage( model.text )
  }

  /** "Block this business" asked, its confirmation open: what the row's menu does -- for the screenshots. */
  function askBlockBusiness()
  {
    message_bubble.popup( "blockBusiness" ).open()
  }

  /** Opens the bubble's menu; page 1 (optional) opens it on its second page, "More" already pressed. */
  /** Reply is offered: a message someone wrote that is still there to quote -- the menu's, the swipe's and the hover icon's one test. */
  readonly property bool replyOffered: !message_bubble.isAnswerLine && !message_bubble.isMissedAttempt && !message_bubble.isDefaultChatPreview
                                       && !model.isDeleted

  /** Starts a reply to this message where one is offered: the menu's Reply, the swipe to the right and the hover icon. */
  function startReplyHere()
  {
    if( !message_bubble.replyOffered )
      return
    chatMessageListModel.startReply( model.messageUuid )
    // Reply goes on to typing: the field is asked for, whether it was pressed before or not.
    if( message_bubble.ListView.view && message_bubble.ListView.view.focusComposer )
      message_bubble.ListView.view.focusComposer()
  }

  function openActions( page )
  {
    message_bubble.openActionsAt( page, null )
  }

  /** openActions(), pointing at anchor_item instead of the bubble: an album's tile, this message drawn by another row. */
  function openActionsAt( page, anchor_item )
  {
    if( message_bubble.isAnswerLine || message_bubble.isMissedAttempt || message_bubble.isDefaultChatPreview )
      return
    message_bubble.selectedPartAtMenu = text_label.selectedText
    const actions_popup = message_bubble.popup( "actions" )
    const anchor = anchor_item ? anchor_item : bubble_rect
    actions_popup.anchorRect = anchor.mapToItem( actions_popup.parent, 0, 0, anchor.width, anchor.height )
    actions_popup.anchorHugsRight = message_bubble.hugsRight
    actions_popup.ownReaction = model.ownReaction || ""
    actions_popup.isImportant = model.isImportant
    actions_popup.isPinned = model.isPinned
    actions_popup.canCopy = !!model.text
    actions_popup.isDeleted = model.isDeleted
    actions_popup.canEdit = message_bubble.isOwn && !model.isDeleted && chatMessageListModel.canEditMessage( model.messageUuid )
    actions_popup.isPoll = message_bubble.isPoll
    actions_popup.canClosePoll = message_bubble.isPoll && chatMessageListModel.canClosePoll( model.messageUuid )
    actions_popup.publicSenderKind = model.senderOrigin || ""
    // A file, not a voice note: Open as the card does, the folder and the path on a computer.
    const is_file = model.hasAttachment && !model.attachmentIsVoiceMessage && !model.isDeleted
    actions_popup.canOpenFile = is_file && ( message_bubble.isOwn || model.transferState === message_bubble.transferStateCompleted )
    actions_popup.canShowFolder = is_file && message_bubble.isDesktop && !!model.attachmentLastFolder
    actions_popup.canCopyPath = is_file && message_bubble.isDesktop && !!model.attachmentLastPath
    // The system's sheet, on a file whole here (attachmentOpenPath: a sent original or its copy, a finished download).
    actions_popup.canShare = is_file && systemShare.available && !!model.attachmentOpenPath
    actions_popup.forwardWaitsForDownload = model.hasAttachment && !model.isDeleted && !message_bubble.isOwn && model.transferState !== message_bubble.transferStateCompleted
    actions_popup.leaveFieldWithoutKeyboard()
    actions_popup.open()
    if( page )
      actions_popup.page = page
  }

  // The "!" of a message not delivered: who did not get it, Send again (not
  // in the room), Delete.
  function openNotDelivered()
  {
    const not_delivered_dialog = message_bubble.popup( "notDelivered" )
    not_delivered_dialog.names = chatMessageListModel.notDeliveredNames( model.messageUuid )
    not_delivered_dialog.canSendAgain = !( message_bubble.ListView.view && message_bubble.ListView.view.isDefaultChat === true )
    not_delivered_dialog.open()
  }

  // The menu's Delete: "for everyone" is offered only while it is allowed
  // -- an own message within its window, or one nobody has received yet.
  function askDelete()
  {
    if( message_bubble.isOwn && !model.isDeleted && chatMessageListModel.canDeleteMessageForEveryone( model.messageUuid ) )
      message_bubble.popup( "deleteChoice" ).open()
    else
      message_bubble.popup( "deleteMessage" ).open()
  }

  // FileTransferState numeric values -- see src/core/FileTransferState.h.
  // Mirrored here as plain ints (not an exported enum) the same way
  // deliveryGlyph()'s own switch above already treats DeliveryStateRole.
  readonly property int transferStateOffered: 1
  readonly property int transferStateAccepted: 2
  readonly property int transferStateRequesting: 3
  readonly property int transferStateTransferring: 4
  readonly property int transferStatePaused: 5
  readonly property int transferStateCompleted: 6
  readonly property int transferStateRejected: 7
  readonly property int transferStateFailed: 8
  readonly property int transferStateCanceled: 9

  // FileTransferControlPayload::Reason's own values (append-only on the
  // wire and on disk) -- why a recipient rejected our offer, or why this
  // installation rejected one on its own; -1 unknown.
  readonly property int rejectReasonUserDeclined: 0
  readonly property int rejectReasonLocalPolicyBlocked: 1
  readonly property int rejectReasonLocalError: 2
  readonly property int rejectReasonNoLongerAvailable: 6
  readonly property int rejectReasonFileTypeNotAllowed: 7
  readonly property int rejectReasonLegacyPolicy: 8
  readonly property int rejectReasonSourceChanged: 9

  // A received file or voice note whose download failed, asked again with
  // "Try again" (WhatsApp's re-download arrow) -- whatever the sender's
  // presence: the request waits for it, the bubble then says "Waiting for".
  // Never once the sender said it has the file no more, nor from a 5.x
  // sender: the bridge forgets its offer once downloaded, nothing to ask.
  readonly property bool retriesDownload: !message_bubble.isOwn && model.transferState === message_bubble.transferStateFailed
    && model.transferRejectReason !== message_bubble.rejectReasonNoLongerAvailable && !model.senderIsLegacy

  // A click on an attachment, the card or the preview: the file the model
  // decided (the original, a sent file's copy, a finished download); a text,
  // code or screenshot this side made, with no file, in the app from the
  // vault; or -- a sent file, or a received one already finished, whose
  // file is gone -- the dialog saying so. A download still under way opens nothing.
  function openAttachment()
  {
    if( !!model.attachmentOpenPath )
    {
      // What runs or installs is asked about first, one's own message too. Gone since the row was drawn: said as below.
      if( attachmentOpener.openFile( model.attachmentOpenPath, model.senderDisplayName ) === "missing" )
        message_bubble.popup( "attachmentGone" ).open()
    }
    else if( model.attachmentInVault === true && message_bubble.ListView.view )
      message_bubble.ListView.view.openVaultAttachment( model.messageUuid, model.attachmentMimeType || "", model.attachmentFileName || "" )
    else if( isOwn || model.transferState === transferStateCompleted )
      message_bubble.popup( "attachmentGone" ).open()
  }

  /**
   * The row of another member of this album: its delegate, at height 0 beside this one, whose own functions act on
   * its own message (open, menu) -- or null when the list has not made it.
   */
  function albumMemberBubble( message_uuid )
  {
    const view = message_bubble.ListView.view
    if( !view )
      return null
    const row = chatMessageListModel.indexOfMessage( message_uuid )
    return row >= 0 ? view.itemAtIndex( row ) : null
  }

  /** A tile tapped: in selection mode it is selected or not; not accepted yet, it is accepted; else opened. */
  function activateAlbumTile( tile_fields )
  {
    if( chatMessageListModel.selectionActive )
    {
      chatMessageListModel.toggleMessageSelected( tile_fields.messageUuid )
      return
    }
    if( !tile_fields.isOwn && tile_fields.transferState === transferStateOffered )
    {
      fileTransferController.acceptFileTransfer( tile_fields.messageUuid )
      return
    }
    const member = message_bubble.albumMemberBubble( tile_fields.messageUuid )
    if( member )
      member.openAttachment()
  }

  /** A tile held: that photo's own menu, pointing at the tile. */
  function holdAlbumTile( tile_fields, tile )
  {
    const member = message_bubble.albumMemberBubble( tile_fields.messageUuid )
    if( member )
      member.openActionsAt( 0, tile )
  }

  // The folder the attachment's file is (or was) in, in the system's file manager.
  function showAttachmentFolder()
  {
    if( !!model.attachmentLastFolder )
      Qt.openUrlExternally( fileTransferController.fileUrl( model.attachmentLastFolder ) ) // own: the folder this side saved the file in
  }

  // A computer: a file manager to show a folder in, a path worth copying.
  readonly property bool isDesktop: Qt.platform.os !== "android" && Qt.platform.os !== "ios"

  // The sender's side of a rejected offer says why, from the reason the
  // recipient's reject named; "Rejected" when it is unknown (an older
  // row, or members disagreeing). A type the recipient's administrator
  // refuses is worded from our own file's name, with whose computer it
  // was -- named only when one recipient refused it.
  function rejectedLabel( reason )
  {
    if( reason === message_bubble.rejectReasonFileTypeNotAllowed && model.transferRejectedByName.length > 0 )
      return fileTransferController.fileTypeRefusalThere( model.attachmentFileName, model.transferRejectedByName );
    switch( reason )
    {
    case message_bubble.rejectReasonUserDeclined:       return qsTr( "Declined" );
    //: A status line of an invitation, a session or a file transfer.
    case message_bubble.rejectReasonLocalPolicyBlocked: return qsTr( "Not accepting files" );
    case message_bubble.rejectReasonLocalError:         return qsTr( "Could not be received" );
    //: Our file, refused by a recipient's settings that do not say which (file transfers off, or a type it refuses).
    case message_bubble.rejectReasonLegacyPolicy:       return qsTr( "Refused by the recipient's settings" );
    //: A status line of an invitation, a session or a file transfer.
    default:                                             return qsTr( "Rejected" );
    }
  }

  // The receiver's side of a rejected offer: a reject of its own for lack
  // of room (the one local error a receiver rejects for), or for a type the
  // administrator does not allow here, says so where the file was offered;
  // one the person chose is just "Rejected".
  function receivedRejectedLabel( reason )
  {
    if( reason === message_bubble.rejectReasonLocalError )
      return qsTr( "Not enough free disk space" );
    if( reason === message_bubble.rejectReasonFileTypeNotAllowed )
      return fileTransferController.fileTypeRefusalOf( model.attachmentFileName );
    //: A status line of an invitation, a session or a file transfer.
    return qsTr( "Rejected" );
  }

  function terminalStateLabel( state )
  {
    // Our own file edited after it was sent, for any recipient: said as
    // such, never as gone -- the button under it sends it as it is now.
    if( message_bubble.isOwn && model.transferSourceChanged === true && state >= message_bubble.transferStateCompleted )
      //: Under a sent file whose original was edited on this device after it was sent: what was sent is not that file any more.
      return qsTr( "The file was changed after it was sent" );
    switch( state )
    {
    //: A status line of an invitation, a session or a file transfer.
    case message_bubble.transferStateCompleted: return qsTr( "Completed" );
    case message_bubble.transferStateRejected:
      return message_bubble.isOwn ? message_bubble.rejectedLabel( model.transferRejectReason )
                                  : message_bubble.receivedRejectedLabel( model.transferRejectReason );
    case message_bubble.transferStateFailed:
      if( model.transferRejectReason === message_bubble.rejectReasonNoLongerAvailable )
        return qsTr( "File no longer available" );
      if( model.transferSaveFailedFolder )
        //: A received file's row: the download folder (%1, as the system writes it) refused it -- at the end or before it began.
        return qsTr( "The file could not be saved in %1: choose another download folder." ).arg( model.transferSaveFailedFolder );
      //: A status line of an invitation, a session or a file transfer.
      return qsTr( "Failed" );
    //: A status line of an invitation, a session or a file transfer.
    case message_bubble.transferStateCanceled:  return qsTr( "Canceled" );
    default: return "";
    }
  }

  // Swipe-left opens the message info screen, swipe-right starts a
  // reply. A plain MouseArea, not preventStealing -- this Item sits
  // inside message_list_view's own ListView (a Flickable), and letting
  // the Flickable steal the grab the moment a drag turns predominantly
  // vertical is exactly Qt's own built-in answer to "distinguish this
  // gesture from the list's own scroll" (a ListView's contentY is no
  // signal for it: it also shifts as a layout side effect, where
  // Flickable's own moving/dragging is true only during a real gesture).
  // Declared as bubble_rect's first child, before content_column, so it
  // sits underneath every real button/MouseArea already in there
  // (Accept/Reject/image tap-to-open, etc.) in z-order -- those still
  // get first claim on their own bounds, this only ever catches a press
  // that lands on plain, non-interactive bubble background/text.
  MouseArea
  {
    id: swipe_area
    anchors.fill: bubble_rect
    z: -1
    // An answer line is not a message anyone wrote: no reply, react,
    // forward or info on it; nor a missed attempt, BeeBEEP's own record.
    enabled: !message_bubble.isAnswerLine && !message_bubble.isMissedAttempt && !message_bubble.isDefaultChatPreview

    property real pressX: 0
    property real pressY: 0
    readonly property real swipeThreshold: 60

    onPressed: ( mouse ) =>
    {
      swipe_area.pressX = mouse.x;
      swipe_area.pressY = mouse.y;
    }

    onReleased: ( mouse ) =>
    {
      // **A finger's gesture only**: a mouse drags to select, as on every desktop chat -- it opened the info instead.
      if( mouse.source !== Qt.MouseEventNotSynthesized )
        swipe_area.swipeEnded( mouse.x - swipe_area.pressX, mouse.y - swipe_area.pressY );
    }

    /** A swipe of dx, dy ended, here or on the text (text_touch_area): the info to the left, a reply to the right. */
    function swipeEnded( dx, dy )
    {
      if( Math.abs( dx ) < swipe_area.swipeThreshold || Math.abs( dx ) <= Math.abs( dy ) )
        return; // not a deliberate, dominantly-horizontal swipe
      if( dx < 0 && message_bubble.ListView.view && message_bubble.ListView.view.openMessageInfo )
        message_bubble.ListView.view.openMessageInfo( model.messageUuid );
      else if( dx > 0 )
        message_bubble.startReplyHere();
    }

    // Once multi-select mode is active, a plain tap anywhere on the
    // bubble toggles it too, not just the dedicated selection_toggle
    // circle below -- the common mobile-chat convention once selection
    // mode is entered. onClicked (not onReleased above) since this needs
    // to fire only for a genuine tap, never a swipe -- onReleased's own
    // swipeThreshold check already guards against reusing it for this,
    // and onClicked is never fired by QtQuick for a drag that moves the
    // press point at all.
    onClicked: ( mouse ) =>
    {
      if( chatMessageListModel.selectionActive )
        chatMessageListModel.toggleMessageSelected( model.messageUuid );
    }

    // Touch long-press -> the same context menu right-click opens below.
    // A long-press still ends in an onReleased above once the finger lifts,
    // but by then dx/dy are both ~0 (no real drag happened), so the swipe
    // threshold check there already filters it out on its own -- no extra
    // guard needed here.
    onPressAndHold: message_bubble.openActions()
  }

  // The bubble's menu and its six dialogs, by name (the components below),
  // **made on first use, never with the bubble**: a chat makes a bubble for
  // every row in sight, and these -- a dozen buttons each, most never
  // opened -- were half of what a bubble cost to make, which a phone paid
  // for every chat it opened. Parented to the bubble, they go with it.
  // The text selected when the menu opened: the menu takes the focus, and the selection with it.
  property string selectedPartAtMenu: ""

  property var popupsMade: ({})
  readonly property var popupComponents: ({
    actions: actions_popup_component,
    deleteMessage: delete_message_dialog_component,
    closePoll: close_poll_dialog_component,
    attachmentGone: attachment_gone_dialog_component,
    notDelivered: not_delivered_dialog_component,
    deleteChoice: delete_choice_dialog_component,
    cancelTransfer: cancel_transfer_dialog_component,
    blockBusiness: block_business_dialog_component
  })

  function popup( name )
  {
    let made = message_bubble.popupsMade[ name ]
    if( !made )
    {
      made = message_bubble.popupComponents[ name ].createObject( message_bubble )
      message_bubble.popupsMade[ name ] = made
    }
    return made
  }

  // The long-press/right-click actions: MessageActionsPopup's own pill +
  // two-page menu.
  Component
  {
    id: actions_popup_component

    MessageActionsPopup
    {
      id: actions_popup

      onReactionPicked: ( emoji ) => chatMessageListModel.toggleReaction( model.messageUuid, emoji )
      onReactionPickerRequested:
      {
        if( message_bubble.ListView.view && message_bubble.ListView.view.pickReaction )
          message_bubble.ListView.view.pickReaction( model.messageUuid );
      }

      onActionTriggered: ( action ) =>
      {
        switch( action )
        {
        case "reply":
          message_bubble.startReplyHere();
          break;
        case "select":
          chatMessageListModel.enterSelectionMode( model.messageUuid );
          break;
        case "forward":
          if( message_bubble.ListView.view && message_bubble.ListView.view.forwardMessages )
            message_bubble.ListView.view.forwardMessages( [ chatMessageListModel.forwardEntryFor( model.messageUuid ) ] );
          break;
        case "copy":
          if( message_bubble.ListView.view && message_bubble.ListView.view.copyMessages )
            message_bubble.ListView.view.copyMessages( [ message_bubble.selectedPartAtMenu.length > 0 ? message_bubble.selectedPartAtMenu
                                                                                                   : chatMessageListModel.copyTextOf( model.messageUuid ) ] );
          break;
        case "info":
          if( message_bubble.ListView.view && message_bubble.ListView.view.openMessageInfo )
            message_bubble.ListView.view.openMessageInfo( model.messageUuid );
          break;
        case "important":
          chatMessageListModel.toggleMessageImportant( model.messageUuid );
          break;
        case "edit":
          // A code is edited in the code screen, never in the composer.
          if( message_bubble.isCode && message_bubble.ListView.view && message_bubble.ListView.view.editCode )
            message_bubble.ListView.view.editCode( model.messageUuid, model.text, message_bubble.codeFields.language );
          else if( message_bubble.ListView.view && message_bubble.ListView.view.editMessage )
            message_bubble.ListView.view.editMessage( model.messageUuid );
          break;
        case "closePoll":
          message_bubble.popup( "closePoll" ).open();
          break;
        case "delete":
          message_bubble.askDelete();
          break;
        case "pin":
          chatMessageListModel.toggleMessagePinned( model.messageUuid );
          break;
        case "hideSender":
          chatMessageListModel.hideSenderOf( model.messageUuid );
          break;
        case "blockBusiness":
          message_bubble.askBlockBusiness();
          break;
        case "savePreset":
          message_bubble.saveAsPreset();
          break;
        case "openFile":
          message_bubble.openAttachment();
          break;
        case "showFolder":
          message_bubble.showAttachmentFolder();
          break;
        case "copyPath":
          clipboardController.setText( model.attachmentLastPath ); // copies: the message menu's "Copy path"
          break;
        case "share":
          systemShare.share( model.attachmentOpenPath, model.attachmentMimeType || "", bubble_rect );
          break;
        }
      }
    }
  }

  // "Delete" always asks first, through the one ConfirmDialog.
  // anchors.centerIn: Overlay.overlay, not
  // parent -- this Dialog is declared inside a ListView delegate, so its
  // own "parent" is this one row-sized message_bubble Item;
  // Overlay.overlay reaches the enclosing Window's own overlay layer
  // instead, the standard QQC2 idiom for a popup declared deep in a
  // delegate tree that still needs to center on the whole visible
  // window, not the small Item that triggered it.
  Component
  {
    id: delete_message_dialog_component

    ConfirmDialog
    {
      id: delete_message_dialog
      anchors.centerIn: Overlay.overlay
      width: Math.min( ( message_bubble.ListView.view ? message_bubble.ListView.view.width : 280 ) * 0.9, 320 )
      heading: qsTr( "Delete message" )
      actions: ConfirmAction
      {
        text: qsTr( "Delete" )
        accessibleName: qsTr( "Delete the message for me only" )
        destructive: true
        onTriggered: chatMessageListModel.deleteMessage( model.messageUuid )
      }
      modal: true

      Label
      {
        textFormat: Text.PlainText
        // availableWidth, not parent.width -- QQC2's Fusion Dialog.qml
        // computes its own implicitHeight from contentItem's
        // implicitHeight, which a width bound to the reparenting
        // contentItem's own width feeds right back into (Qt's own known
        // "Binding loop detected for property implicitHeight" warning on
        // Dialog); availableWidth is the content-sizing value QQC2 itself
        // provides precisely to avoid that circular dependency.
        width: delete_message_dialog.availableWidth
        wrapMode: Text.WordWrap
        text: qsTr( "Delete this message? It will only be removed for you; the other person's own copy is not affected." )
      }
    }
  }

  // Closing a poll is final: asked first, in its own words.
  Component
  {
    id: close_poll_dialog_component

    ConfirmDialog
    {
      id: close_poll_dialog
      objectName: "closePollDialog"
      anchors.centerIn: Overlay.overlay
      width: Math.min( ( message_bubble.ListView.view ? message_bubble.ListView.view.width : 280 ) * 0.9, 320 )
      heading: qsTr( "Close poll" )
      actions: ConfirmAction
      {
        text: qsTr( "Close poll" )
        accessibleName: qsTr( "Close the poll for everyone" )
        onTriggered: chatMessageListModel.closePoll( model.messageUuid )
      }
      modal: true

      Label
      {
        textFormat: Text.PlainText
        width: close_poll_dialog.availableWidth
        wrapMode: Text.WordWrap
        text: qsTr( "Close the poll? Nobody can vote any more, and everyone sees the final results." )
      }
    }
  }

  // A transfer cancelled cannot be resumed: asked first.
  Component
  {
    id: cancel_transfer_dialog_component

    CancelTransferDialog
    {
      anchors.centerIn: Overlay.overlay
      width: Math.min( ( message_bubble.ListView.view ? message_bubble.ListView.view.width : 280 ) * 0.9, 320 )
      fileName: model.attachmentFileName || ""
      onCancelConfirmed: fileTransferController.cancelFileTransfer( model.messageUuid )
    }
  }

  Component
  {
    id: attachment_gone_dialog_component

    AttachmentGoneDialog
    {
      id: attachment_gone_dialog
      objectName: "attachmentGoneDialog"
      anchors.centerIn: Overlay.overlay
      width: Math.min( ( message_bubble.ListView.view ? message_bubble.ListView.view.width : 280 ) * 0.9, 340 )
      fileName: model.attachmentFileName || ""
      lastPath: model.attachmentLastPath || ""
      lastFolder: model.attachmentLastFolder || ""
      onShowFolderRequested: message_bubble.showAttachmentFolder()
    }
  }

  // "Block this business" asks first, as a contact's Block does: the name first in the title.
  Component
  {
    id: block_business_dialog_component

    ConfirmDialog
    {
      id: block_business_dialog
      anchors.centerIn: Overlay.overlay
      width: Math.min( ( message_bubble.ListView.view ? message_bubble.ListView.view.width : 280 ) * 0.9, 320 )
      //: A dialog's title: a business's name - what is about to be done ("Libreria Rossi - Block").
      heading: qsTr( "%1 - %2" ).arg( model.senderDisplayName ).arg( qsTr( "Block" ) )
      actions: ConfirmAction
      {
        text: qsTr( "Block" )
        accessibleName: qsTr( "Block %1" ).arg( model.senderDisplayName )
        destructive: true
        onTriggered: chatMessageListModel.blockBusinessOf( model.messageUuid )
      }
      modal: true

      PlainLabel
      {
        width: block_business_dialog.availableWidth
        wrapMode: Text.WordWrap
        text: qsTr( "Its announcements won't be shown here any more. You can unblock it in Settings > Privacy > Blocked businesses." )
      }
    }
  }

  Component
  {
    id: not_delivered_dialog_component

    NotDeliveredDialog
    {
      id: not_delivered_dialog
      anchors.centerIn: Overlay.overlay
      width: Math.min( ( message_bubble.ListView.view ? message_bubble.ListView.view.width : 280 ) * 0.9, 340 )
      onSendAgain: chatMessageListModel.sendMessageAgain( model.messageUuid )
      onDeleteRequested: message_bubble.askDelete()
    }
  }

  Component
  {
    id: delete_choice_dialog_component

    DeleteMessageDialog
    {
      id: delete_choice_dialog
      anchors.centerIn: Overlay.overlay
      width: Math.min( ( message_bubble.ListView.view ? message_bubble.ListView.view.width : 280 ) * 0.9, 340 )
      onDeleteForEveryone: chatMessageListModel.deleteMessageForEveryone( model.messageUuid )
      onDeleteForMe: chatMessageListModel.deleteMessage( model.messageUuid )
    }
  }

  // WhatsApp-style day separator ("Today"/"Yesterday"/a full date),
  // rendered above bubble_rect right inside the delegate of the oldest
  // currently-loaded message of each calendar day -- see
  // ChatMessageListModel::IsFirstMessageOfDayRole's own doc comment on why
  // this is a plain per-row flag rather than ListView.section: an
  // empirical probe showed section.delegate's own "before the first item
  // of a new section" placement lands one slot late once
  // verticalLayoutDirection: BottomToTop reverses the layout. Comparing
  // this row to its own next-older neighbor sidesteps that entirely, and
  // rendering it as part of this same delegate means it scrolls and
  // resizes with the bubble it introduces, no separate ListView item type
  // needed.
  Item
  {
    id: day_separator
    anchors.top: parent.top
    anchors.left: parent.left
    anchors.right: parent.right
    visible: model.isFirstMessageOfDay
    height: visible ? day_separator_pill.height + 16 : 0

    Rectangle
    {
      id: day_separator_pill
      anchors.horizontalCenter: parent.horizontalCenter
      anchors.verticalCenter: parent.verticalCenter
      radius: theme.chipRadius - 2
      color: theme.surfaceColor
      border.color: theme.dividerColor
      border.width: 1
      width: day_separator_label.implicitWidth + 24
      height: day_separator_label.implicitHeight + 10

      PlainLabel
      {
        id: day_separator_label
        anchors.centerIn: parent
        text: DateTimeFormat.formatDaySeparator( model.dayKey )
        font.pointSize: theme.fontSizeCaption
        font.weight: Font.DemiBold
        color: theme.textSecondaryColor // not on the bubble
      }
    }
  }

  // An answer to an invitation (accepted, declined, no longer valid): not
  // a message anyone wrote, a line of the conversation's own -- centered,
  // in the caption style of the day separator, no bubble. (A missed
  // attempt is not: it is a call badge, as the ring's card.)
  Item
  {
    id: answer_line
    visible: message_bubble.isAnswerLine
    anchors.top: day_separator.bottom
    anchors.left: parent.left
    anchors.right: parent.right
    height: visible ? answer_line_label.implicitHeight + 12 : 0

    Label
    {
      id: answer_line_label
      anchors.horizontalCenter: parent.horizontalCenter
      anchors.top: parent.top
      anchors.topMargin: 6
      width: Math.min( implicitWidth, parent.width * 0.86 )
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.Wrap
      text: message_bubble.isSystemLine ? model.systemLine
          : ( model.invitationAnswerLine || model.pluginInvitationAnswerLine )
      textFormat: message_bubble.isSystemLine ? Text.StyledText : Text.PlainText
      linkColor: theme.accentColor
      onLinkActivated: function( link ) { attachmentOpener.openLink( link ) }
      font.pointSize: theme.fontSizeCaption
      font.italic: themeController.drawsItalic( text, themeController.fontRevision )
      color: theme.textSecondaryColor // not on the bubble

      HoverHandler
      {
        enabled: message_bubble.isSystemLine
        cursorShape: answer_line_label.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
      }
    }
  }

  Rectangle
  {
    id: bubble_rect
    objectName: "messageBubbleRect"
    visible: !message_bubble.isAnswerLine
    // Per-corner radii (Qt 6.7+): the corner nearest the sender -- bottom
    // right for an own bubble, bottom left for a received one, the other
    // way round right-to-left -- stays sharp so the bubble reads as coming
    // from that side.
    radius: theme.bubbleRadius
    bottomRightRadius: message_bubble.hugsRight ? 4 : theme.bubbleRadius
    bottomLeftRadius: message_bubble.hugsRight ? theme.bubbleRadius : 4
    color: message_bubble.dropsBubble ? "transparent" : message_bubble.isOwn ? theme.bubbleOwnColor : theme.bubbleReceivedColor
    // The search's current match: a honey border, a shape beside the found
    // words' fill (which a file's name or a sender's name never has).
    border.color: model.isCurrentSearchMatch || message_bubble.isFlashed ? theme.honeyColor : model.isCallForHelp === true ? theme.dangerColor : theme.bubbleBorderColor
    border.width: model.isCurrentSearchMatch || message_bubble.isFlashed || model.isCallForHelp === true ? 2 : ( message_bubble.isOwn || message_bubble.dropsBubble ? 0 : 1 )

    // Sized to the text, but never narrower than the timestamp+ticks footer
    // needs -- a short message ("ok") would otherwise produce a bubble too
    // narrow to fit "20:15" and the ticks on one line without clipping.
    // 40px of extra breathing room beyond the footer's own natural width,
    // on top of the same 22px horizontal padding the text gets. A reply's
    // quote counts too (glyph, text and the block's own 8px of margins), so
    // a short reply to a longer quote widens up to the cap instead of
    // wrapping the quote in a bubble sized for "ok". A voice note counts
    // its player row too: it has no text to size by, so without it the
    // bubble fell back to the footer's width and the fillWidth slider
    // collapsed to its bare handle.
    readonly property real replyQuoteNaturalWidth: reply_quote_block.visible
      ? reply_quote_text.implicitWidth + ( reply_quote_icon.visible ? reply_quote_icon.width + 4 : 0 ) + 8
      : 0
    readonly property real voiceNaturalWidth: voice_message_block_loader.item ? voice_message_block_loader.item.naturalWidth : 0
    // The rarer kinds' blocks are made only for their kind (the Loaders
    // below): each gives its natural width, none when not made.
    readonly property real invitationNaturalWidth: invitation_block_loader.item ? invitation_block_loader.item.bubbleNaturalWidth : 0
    readonly property real pluginInvitationNaturalWidth: plugin_invitation_block_loader.item ? plugin_invitation_block_loader.item.bubbleNaturalWidth : 0
    readonly property real deletedNaturalWidth: deleted_placeholder.visible ? deleted_placeholder.implicitWidth : 0
    readonly property real callBadgeNaturalWidth: call_badge_block_loader.item ? Math.max( call_badge_block_loader.item.implicitWidth, 200 ) : 0
    readonly property real pollNaturalWidth: poll_card_loader.item ? Math.max( poll_card_loader.item.naturalWidth, 280 ) : 0
    readonly property real codeNaturalWidth: code_block_loader.item ? code_block_loader.item.naturalWidth : 0
    // The lines naming someone -- the sender in a group, "sent to BEEP",
    // "Forwarded from" -- widen the bubble too: an "ok" from someone with a
    // long name must not cut the name to the width of "ok". Still capped
    // by maxBubbleWidth, past which the name is elided.
    readonly property real namesNaturalWidth: Math.max( sender_label.visible ? sender_label.implicitWidth : 0,
                                                        sent_to_everyone_label.visible ? sent_to_everyone_label.implicitWidth : 0,
                                                        forwarded_label.visible ? forwarded_label.implicitWidth : 0 )
    readonly property real defaultChatPreviewNaturalWidth: default_chat_preview_block_loader.item ? default_chat_preview_block_loader.item.bubbleNaturalWidth : 0
    // **Deliberately the cap holds the whole bubble**, its 22 px of padding inside it: the content is laid out in
    // maxBubbleWidth - 22, so a received bubble leaves the jump chips their strip on the right, as WhatsApp's.
    width: Math.min( Math.max( Math.max( text_label.implicitWidth, attachment_block_loader.item ? attachment_block_loader.item.naturalWidth : 0, album_block_loader.item ? album_block_loader.item.naturalWidth : 0, replyQuoteNaturalWidth, voiceNaturalWidth, invitationNaturalWidth, pluginInvitationNaturalWidth, deletedNaturalWidth, callBadgeNaturalWidth, pollNaturalWidth, defaultChatPreviewNaturalWidth, codeNaturalWidth, namesNaturalWidth ) + 22, footer_row.implicitWidth + 22 + 40 ), message_bubble.maxBubbleWidth )
    height: content_column.implicitHeight + 14

    anchors.top: day_separator.bottom
    anchors.left: message_bubble.isOwn ? undefined : parent.left
    anchors.right: message_bubble.isOwn ? parent.right : undefined
    // A received bubble shifts right while selection mode is active,
    // to match selection_toggle now always sitting on the left (see
    // its own comment). An own bubble is already right-anchored, so
    // it can't "shift right" the same way -- instead its own
    // rightMargin shrinks to hug the row's right edge, which is what
    // actually matters here: a long own message (close to
    // maxBubbleWidth's 78% cap) otherwise leaves too little clearance
    // between its own left edge and the toggle's fixed left position,
    // the two visually touching.
    anchors.leftMargin: ( !message_bubble.isOwn && chatMessageListModel.selectionActive ) ? 46 : 8
    anchors.rightMargin: ( message_bubble.isOwn && chatMessageListModel.selectionActive ) ? 4 : 8
    Behavior on anchors.leftMargin { NumberAnimation { duration: 150 } }
    Behavior on anchors.rightMargin { NumberAnimation { duration: 150 } }

    // Right-click (desktop) -- a sibling PointerHandler rather than folding
    // this into swipe_area itself: TapHandler uses a passive grab until its
    // own gesture (a right-button tap) is actually recognized, so it never
    // interferes with swipe_area's own left-button press/drag/release
    // handling above, unlike adding Qt.RightButton to that single
    // MouseArea's acceptedButtons would (a MouseArea's grab is exclusive,
    // not passive). Declared here, inside bubble_rect itself, rather than as
    // a sibling of swipe_area up in message_bubble's own scope, so its
    // implicit hit area is the bubble's own bounds, not the full delegate
    // row (message_bubble spans the whole ListView width, well past the
    // bubble's own right/left edge on the empty side). Never a touchscreen's:
    // Qt checks acceptedButtons only on a single-point event, so a finger's
    // tap would open the actions too (a touch has swipe_area's long press).
    TapHandler
    {
      acceptedButtons: Qt.RightButton
      acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
      onTapped: message_bubble.openActions()
    }

    // Large emoji with no bubble behind them: the time and the ticks on a
    // small pill of the bubble's colour, as Telegram, so they stay readable
    // on the chat's background. Behind the footer's own marks, sized to them.
    Rectangle
    {
      objectName: "largeEmojiFooterPill"
      visible: message_bubble.dropsBubble
      x: content_column.x + footer_row.x + footer_row.width - footer_row.implicitWidth - 6
      y: content_column.y + footer_row.y - 2
      width: footer_row.implicitWidth + 12
      height: footer_row.height + 4
      radius: height / 2
      color: message_bubble.isOwn ? theme.bubbleOwnColor : theme.bubbleReceivedColor
      border.width: message_bubble.isOwn ? 0 : 1
      border.color: theme.bubbleBorderColor
    }

    Column
    {
      id: content_column
      anchors.fill: parent
      anchors.leftMargin: 12
      anchors.rightMargin: 10
      anchors.topMargin: 8
      anchors.bottomMargin: 6
      spacing: 2

      // The "Forwarded from <name>" attribution, original-sender name
      // shown (not a bare "Forwarded" tag) -- ahead of sender_label
      // below, since it answers "who originally said this" before "who
      // sent me this bubble" (only relevant in a group chat, e.g.
      // forwarding your own earlier private message into a group you're
      // both in).
      // Sent to BEEP, kept here whole: whose it is and that it was for
      // everyone -- a reply here reaches the sender alone.
      PlainText
      {
        id: sent_to_everyone_label
        objectName: "sentToEveryoneLabel"
        visible: model.sentToEveryone === true
        width: parent.width
        //: A message its sender wrote to BEEP, kept in the private chat: %1 the sender, %2 BEEP's name.
        text: qsTr( "%1 - sent to %2" ).arg( model.senderDisplayName ).arg( appController.defaultChatTitle )
        font.italic: themeController.drawsItalic( text, themeController.fontRevision )
        font.pointSize: theme.fontSizeCaption
        color: message_bubble.secondaryWordsColor
        elide: Text.ElideRight
      }

      PlainText
      {
        id: forwarded_label
        objectName: "messageForwardedLabel"
        visible: model.isForwarded
        width: parent.width
        //: The arrow points along the reading direction: a right-to-left language uses ↩ instead.
        text: qsTr( "↪ Forwarded from %1" ).arg( model.forwardedFromDisplayName )
        font.italic: themeController.drawsItalic( text, themeController.fontRevision )
        font.pointSize: theme.fontSizeCaption
        color: message_bubble.secondaryWordsColor
        elide: Text.ElideRight
      }

      // A call for help, a stranger's or a contact's: said first, in words,
      // above whoever wrote it; the bubble is outlined too (never colour
      // alone).
      PlainText
      {
        id: call_for_help_label
        objectName: "messageCallForHelpLabel"
        visible: model.isCallForHelp === true
        width: parent.width
        text: qsTr( "Call for help" )
        color: message_bubble.dangerWordsColor
        font.bold: true
        font.pointSize: theme.fontSizeCaption
        elide: Text.ElideRight
      }

      PlainText
      {
        id: sender_label
        objectName: "messageSenderLabel"
        // Only in a multi-person chat (Default or a CustomGroup -- see
        // ConversationScreen.qml's own isGroupChat comment), and never for
        // the local user's own messages: in a private 1-to-1 chat, or
        // looking at your own bubble, whose message this is is already
        // obvious without a repeated name label.
        visible: !message_bubble.isOwn && message_bubble.ListView.view && message_bubble.ListView.view.isGroupChat
        width: parent.width
        // The "(automatic reply)" suffix marks a message a peer's own client
        // generated on its own -- e.g. rejecting a stray message sent after
        // this user was removed from the group -- never something that peer
        // actually typed. See Core::rejectStrayGroupMessage().
        text: model.isAutoResponse ? qsTr( "%1 (automatic reply)" ).arg( model.senderDisplayName ) : model.senderDisplayName
        color: model.senderColorHex && model.senderColorHex.length > 0 ? model.senderColorHex : message_bubble.secondaryWordsColor
        font.bold: true
        font.pointSize: theme.fontSizeCaption
        elide: Text.ElideRight
      }

      // Who wrote a row no user did, under its name: a stranger over
      // Bluetooth says "Not a contact", a venue carries "Business"; the key's
      // short fingerprint when the name alone could mislead (a user here
      // goes by it, or there is none); a venue whose date could not be
      // checked says so. Words, never colour alone.
      Flow
      {
        id: public_sender_marks
        objectName: "messagePublicSenderMarks"
        visible: sender_label.visible && model.senderOrigin !== undefined && model.senderOrigin.length > 0
        width: parent.width
        spacing: 6

        SenderTag
        {
          visible: model.senderOrigin === "venue"
          text: qsTr( "Business", "a tag beside a venue's name in BEEP: an announcement over Bluetooth from a shop, a bar, an office" )
        }

        PlainText
        {
          visible: model.senderOrigin === "stranger"
          text: qsTr( "Not a contact" )
          color: message_bubble.secondaryWordsColor
          font.pointSize: theme.fontSizeCaption
        }

        SenderTag
        {
          visible: model.senderFingerprint !== undefined && model.senderFingerprint.length > 0
          text: model.senderFingerprint !== undefined ? model.senderFingerprint : ""
          isCode: true
          isNeutral: true
          neutralColor: message_bubble.secondaryWordsColor
        }

        PlainText
        {
          visible: model.isSenderTimeUnchecked === true
          text: qsTr( "Date not checked", "a venue's announcement whose validity this device could not check: its clock looks wrong" )
          color: message_bubble.secondaryWordsColor
          font.pointSize: theme.fontSizeCaption
        }
      }

      // The denormalized reply-to snapshot, rendered as a small quoted
      // block above this bubble's own content --
      // replyToSenderName/replyToTextExcerpt read straight off
      // ChatMessageListModel's own roles (baked in at send time, never
      // a live lookup, see the model's own class comment). Tapping it
      // jumps to the original message via message_list_view's own
      // jumpToMessage(), which loads it first when it is older than the
      // rows loaded.
      Rectangle
      {
        id: reply_quote_block
        objectName: "replyQuoteBlock"
        visible: model.isReply
        width: parent.width
        height: reply_quote_column.implicitHeight + 8
        radius: theme.chipRadius - 2
        // A faint wash of the text color -- reads as "quoted" on both the
        // tinted own bubble and the neutral received one, in either theme.
        color: Qt.alpha( theme.textPrimaryColor, 0.06 )

        Column
        {
          id: reply_quote_column
          anchors.fill: parent
          anchors.margins: 4
          spacing: 1

          PlainText
          {
            width: parent.width
            // Same "only in a multi-person chat" gate sender_label above
            // uses -- in a private 1-to-1 chat there is no real ambiguity
            // worth a name line here either.
            visible: message_bubble.ListView.view && message_bubble.ListView.view.isGroupChat && !model.replyToUnavailable
            text: model.replyToSenderName
            color: model.replyToSenderColor && model.replyToSenderColor.length > 0 ? model.replyToSenderColor : theme.accentColor
            font.bold: true
            font.pixelSize: 10
            elide: Text.ElideRight
          }

          // A quoted voice note or file has no text: a mic/file glyph and
          // "Voice message (4s)"/the file name instead
          // (ChatMessageListModel::ReplyToAttachmentIconRole).
          Row
          {
            width: parent.width
            spacing: 4

            Icon
            {
              id: reply_quote_icon
              visible: model.replyToDeleted || !!model.replyToAttachmentIcon
              anchors.verticalCenter: parent.verticalCenter
              name: model.replyToDeleted ? "deleted" : ( model.replyToAttachmentIcon || "file" )
              size: 14
              color: message_bubble.secondaryWordsColor
            }

            PlainText
            {
              id: reply_quote_text
              width: parent.width - ( reply_quote_icon.visible ? reply_quote_icon.width + parent.spacing : 0 )
              // A quotation that could not be built here (the quoted uuid
              // alone: a BEEP this installation never received) says so,
              // never an empty block.
              text: model.replyToUnavailable ? qsTr( "Message not available" ) : model.replyToTextExcerpt
              font.pointSize: theme.fontSizeCaption
              font.italic: themeController.drawsItalic( text, themeController.fontRevision )
              color: message_bubble.secondaryWordsColor
              wrapMode: Text.Wrap
              maximumLineCount: 2
              elide: Text.ElideRight
            }
          }
        }

        MouseArea
        {
          anchors.fill: parent
          enabled: !model.replyToUnavailable // nothing here to jump to
          onClicked:
          {
            if( message_bubble.ListView.view && message_bubble.ListView.view.jumpToMessage )
              message_bubble.ListView.view.jumpToMessage( model.replyToMessageUuid );
          }
        }
      }

      // A group invitation: who invites whom to which group, how many
      // are in it, the warning when the inviter is not one of our
      // Contacts, then Accept / Decline while it is ours to answer, or
      // where it stands. The inviter's short text follows in
      // text_label, as any message's.
      Loader
      {
        id: invitation_block_loader
        active: message_bubble.isInvitation
        visible: active
        width: parent.width
        sourceComponent: Component
        {
          Column
          {
            id: invitation_block
            readonly property real bubbleNaturalWidth: Math.max( invitation_title.implicitWidth + 48, invitation_buttons.implicitWidth, 240 )
            width: parent.width
            spacing: 6

            Row
            {
              width: parent.width
              spacing: 10

              Rectangle
              {
                id: invitation_badge
                width: 36
                height: 36
                radius: 18
                color: message_bubble.isInvitation && message_bubble.invitationFields.groupColor ? message_bubble.invitationFields.groupColor : theme.accentColor

                PlainLabel
                {
                  anchors.centerIn: parent
                  text: message_bubble.isInvitation ? message_bubble.invitationFields.groupName.charAt( 0 ).toUpperCase() : ""
                  color: theme.textOnAccentColor
                  font.bold: true
                }
              }

              Column
              {
                width: parent.width - invitation_badge.width - parent.spacing
                spacing: 2

                PlainText
                {
                  id: invitation_title
                  width: parent.width
                  wrapMode: Text.Wrap
                  color: theme.textPrimaryColor
                  font.bold: true
                  text: !message_bubble.isInvitation ? ""
                        : message_bubble.invitationFields.isOwn
                          ? qsTr( "You invited %1 to %2" ).arg( message_bubble.invitationFields.otherName ).arg( message_bubble.invitationFields.groupName )
                          : qsTr( "%1 invites you to %2" ).arg( message_bubble.invitationFields.otherName ).arg( message_bubble.invitationFields.groupName )
                }

                PlainText
                {
                  width: parent.width
                  color: message_bubble.secondaryWordsColor
                  font.pointSize: theme.fontSizeCaption
                  text: message_bubble.isInvitation ? qsTr( "%n member(s)", "", message_bubble.invitationFields.memberCount ) : ""
                  elide: Text.ElideRight
                }
              }
            }

            PlainText
            {
              visible: message_bubble.isInvitation && !message_bubble.invitationFields.isOwn && !message_bubble.invitationFields.inviterIsContact
                       && message_bubble.invitationFields.state === "pending"
              width: parent.width
              wrapMode: Text.Wrap
              color: theme.warningTextColor
              font.pointSize: theme.fontSizeCaption
              text: message_bubble.isInvitation
                    ? qsTr( "%1 is not one of your contacts: if you accept, the group's members will learn who you are." ).arg( message_bubble.invitationFields.otherName )
                    : ""
            }

            Row
            {
              id: invitation_buttons
              visible: message_bubble.isInvitation && !message_bubble.invitationFields.isOwn && message_bubble.invitationFields.state === "pending"
              spacing: 8

              ActionButton
              {
                objectName: "groupInvitationAcceptButton"
                kind: "filled"
                iconName: "check"
                text: qsTr( "Accept" )
                onClicked: chatMessageListModel.answerInvitation( model.messageUuid, true )
              }

              ActionButton
              {
                objectName: "groupInvitationDeclineButton"
                iconName: "close"
                text: qsTr( "Decline" )
                onClicked: chatMessageListModel.answerInvitation( model.messageUuid, false )
              }
            }

            // Where it stands, at the card's right edge with its sign before
            // it, as a status reads under a message.
            RowLayout
            {
              objectName: "invitationStateRow"
              visible: invitation_state_label.text.length > 0 && !invitation_buttons.visible
              width: parent.width
              spacing: 4

              Item { Layout.fillWidth: true }

              Icon
              {
                objectName: "invitationStateIcon"
                Layout.alignment: Qt.AlignTop
                visible: name.length > 0
                name: message_bubble.isInvitation ? message_bubble.invitationStateIcon( message_bubble.invitationFields.state ) : ""
                size: 14
                color: message_bubble.secondaryWordsColor
              }

              PlainText
              {
                id: invitation_state_label
                objectName: "invitationStateLabel"
                Layout.fillWidth: true
                // Rounded up: a fractional implicit width came out a pixel short and wrapped.
                Layout.maximumWidth: Math.ceil( implicitWidth )
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignRight
                color: message_bubble.secondaryWordsColor
                font.italic: themeController.drawsItalic( text, themeController.fontRevision )
                font.pointSize: theme.fontSizeCaption
                text: message_bubble.isInvitation ? message_bubble.invitationStateText( message_bubble.invitationFields.state, message_bubble.invitationFields.isOwn ) : ""
              }
            }
          }
        }
      }

      // An invitation to a plugin session: who invites whom to which
      // plugin and mode, how many play, then Accept / Decline while it
      // is ours to answer and the plugin is here, the readable
      // fallback with the store link when it is not, "Start now" for
      // the inviter once the table can start with whoever accepted, or
      // where it stands.
      // A call badge: a ring's card and a missed attempt alike. The mode's
      // icon with the way the call went (in, out), what it was, where it
      // stands, and -- when there is one -- what a tap does: call back a
      // missed one, return to one in progress. Every word is the model's
      // (ChatMessageListModel's badge fields); compact, as a phone's call
      // log reads.
      Loader
      {
        id: call_badge_block_loader
        active: message_bubble.isMissedAttempt || ( message_bubble.isPluginInvitation && message_bubble.pluginInvitationFields.rings === true )
        visible: active
        width: parent.width
        sourceComponent: Component
        {
          Item
          {
            id: call_badge_block
            readonly property var fields: message_bubble.isMissedAttempt ? message_bubble.missedAttemptFields
                                          : ( message_bubble.isPluginInvitation && message_bubble.pluginInvitationFields.rings === true ? message_bubble.pluginInvitationFields : null )
            readonly property string tapAction: fields && fields.tapAction ? fields.tapAction : ""
            readonly property color toneColor: !fields ? message_bubble.secondaryWordsColor
                                               : fields.badgeTone === "taken" ? theme.accentColor
                                               : fields.badgeTone === "missed" ? message_bubble.dangerWordsColor : message_bubble.secondaryWordsColor
            readonly property string hint: fields && fields.actionText ? fields.actionText
                                         : tapAction === "callBack" ? ( formFactor.isPhone ? qsTr( "Tap to call back" ) : qsTr( "Click to call back" ) )
                                         : tapAction === "return" ? ( formFactor.isPhone ? qsTr( "Tap to return" ) : qsTr( "Click to return" ) ) : ""
            readonly property string subtitle: !fields ? "" : ( hint.length > 0 ? qsTr( "%1 · %2", "where a call stands, then what a tap does" ).arg( fields.badgeSubtitle ).arg( hint ) : fields.badgeSubtitle )

            function activate()
            {
              // "Add to contacts and call back" calls as Call back does: the call itself adds them first.
              if( call_badge_block.tapAction === "callBack" || call_badge_block.tapAction === "addAndCallBack" )
                ringController.call( call_badge_block.fields.pluginId, call_badge_block.fields.modeId, call_badge_block.fields.otherId )
              else if( call_badge_block.tapAction === "addContact" )
                userListModel.setContact( call_badge_block.fields.otherId, true )
              else if( call_badge_block.tapAction === "verify" && message_bubble.ListView.view && message_bubble.ListView.view.openPersonDetails )
                message_bubble.ListView.view.openPersonDetails( call_badge_block.fields.otherId )
              else if( call_badge_block.tapAction === "return" )
                pluginController.requestOpenSession( call_badge_block.fields.sessionId )
            }

            width: parent.width
            implicitWidth: call_badge_icon.width + 10 + Math.max( call_badge_title.implicitWidth, call_badge_subtitle.implicitWidth )
            height: visible ? Math.max( call_badge_icon.height, call_badge_text.implicitHeight ) : 0
            activeFocusOnTab: tapAction.length > 0
            Accessible.role: tapAction.length > 0 ? Accessible.Button : Accessible.StaticText
            // The way it went is the arrow and the side to the eye: said in words to the ear.
            Accessible.name: fields ? qsTr( "%1, %2, %3", "a call badge read aloud: what it was, incoming or outgoing, where it stands" )
                                        .arg( fields.badgeTitle ).arg( fields.isOwn ? qsTr( "outgoing" ) : qsTr( "incoming" ) ).arg( subtitle ) : ""
            Accessible.onPressAction: call_badge_block.activate()
            Keys.onReturnPressed: call_badge_block.activate()
            Keys.onEnterPressed: call_badge_block.activate()
            Keys.onSpacePressed: call_badge_block.activate()

            Rectangle
            {
              id: call_badge_icon
              width: 40
              height: 40
              radius: 20
              // Anchored, never left at x 0: right to left, the text beside it follows the anchors, and so must the circle.
              anchors.left: parent.left
              anchors.verticalCenter: parent.verticalCenter
              color: Qt.alpha( call_badge_block.toneColor, 0.14 )

              Icon
              {
                anchors.centerIn: parent
                anchors.horizontalCenterOffset: -2
                anchors.verticalCenterOffset: 2
                name: call_badge_block.fields && call_badge_block.fields.iconName ? call_badge_block.fields.iconName : "ball"
                size: 18
                color: call_badge_block.toneColor
              }

              // Which way it went: toward this side (received) or away (made).
              Icon
              {
                x: parent.width / 2 + 2
                y: parent.height / 2 - 12
                name: call_badge_block.fields && call_badge_block.fields.isOwn ? "arrow-up-right" : "arrow-down-left"
                size: 11
                color: call_badge_block.toneColor
              }
            }

            Column
            {
              id: call_badge_text
              anchors.left: call_badge_icon.right
              anchors.leftMargin: 10
              anchors.right: parent.right
              anchors.verticalCenter: parent.verticalCenter
              spacing: 1

              PlainText
              {
                id: call_badge_title
                width: parent.width
                // Two lines before it is cut: "%1 wanted to share their screen with you" in a long language, or larger text.
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                color: theme.textPrimaryColor
                font.bold: true
                text: call_badge_block.fields ? call_badge_block.fields.badgeTitle : ""
              }

              PlainText
              {
                id: call_badge_subtitle
                width: parent.width
                wrapMode: Text.Wrap
                color: call_badge_block.tapAction.length > 0 ? theme.accentColor : message_bubble.secondaryWordsColor
                font.pointSize: theme.fontSizeCaption
                text: call_badge_block.subtitle
              }
            }

            MouseArea
            {
              anchors.fill: parent
              enabled: call_badge_block.tapAction.length > 0
              cursorShape: Qt.PointingHandCursor
              onClicked: call_badge_block.activate()
            }

            // The keyboard's focus, visible.
            Rectangle
            {
              anchors.fill: parent
              anchors.margins: -4
              radius: 8
              color: "transparent"
              border.width: 2
              border.color: theme.accentColor
              visible: call_badge_block.activeFocus
            }
          }
        }
      }

      Loader
      {
        id: plugin_invitation_block_loader
        active: message_bubble.isPluginInvitation && message_bubble.pluginInvitationFields.rings !== true
        visible: active
        width: parent.width
        sourceComponent: Component
        {
          Column
          {
            id: plugin_invitation_block
            /** The card's third column, its one action (Start now, Open, Resume) and the space before it; 0 while it has none. */
            readonly property real actionWidth: ( plugin_invitation_start_now.visible ? plugin_invitation_start_now.implicitWidth + 10 : 0 )
                                                + ( plugin_invitation_open.visible ? plugin_invitation_open.implicitWidth + 10 : 0 )
            readonly property real bubbleNaturalWidth: Math.max( plugin_invitation_title.implicitWidth + 48 + actionWidth, plugin_invitation_buttons.implicitWidth, 260 )
            width: parent.width
            spacing: 6

            // Two rows in three columns: the icon over both rows; the title, then where it stands; the one action at the
            // trailing edge over both rows (Start now, Open, Resume) -- the card no taller than its two lines.
            Row
            {
              width: parent.width
              spacing: 10

              Rectangle
              {
                id: plugin_invitation_badge
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                height: 36
                radius: 18

                // The offer to continue shows the mini app's own icon, as the Apps tab draws it; anything else the badge's glyph.
                readonly property string appIconUrl: message_bubble.isPluginInvitation && message_bubble.pluginInvitationFields.continues === true
                                                     ? ( message_bubble.pluginInvitationFields.appIconUrl || "" ) : ""
                color: appIconUrl.length > 0 ? "transparent" : theme.accentColor

                Image
                {
                  objectName: "pluginInvitationAppIcon"
                  anchors.fill: parent
                  visible: plugin_invitation_badge.appIconUrl.length > 0
                  source: plugin_invitation_badge.appIconUrl
                  sourceSize: Qt.size( 36 * Screen.devicePixelRatio, 36 * Screen.devicePixelRatio )
                  fillMode: Image.PreserveAspectFit
                  smooth: true
                  Accessible.ignored: true
                }

                Icon
                {
                  visible: plugin_invitation_badge.appIconUrl.length === 0
                  anchors.centerIn: parent
                  // A ring shows its mode's own icon (a handset), a game the ball.
                  name: message_bubble.isPluginInvitation && ( message_bubble.pluginInvitationFields.rings || message_bubble.pluginInvitationFields.capturesScreen === true ) && message_bubble.pluginInvitationFields.iconName ? message_bubble.pluginInvitationFields.iconName : "ball"
                  size: 20
                  color: theme.textOnAccentColor
                }
              }

              Column
              {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - plugin_invitation_badge.width - parent.spacing - plugin_invitation_block.actionWidth
                spacing: 2

                PlainText
                {
                  id: plugin_invitation_title
                  objectName: "pluginInvitationTitle"
                  width: parent.width
                  wrapMode: Text.Wrap
                  color: theme.textPrimaryColor
                  font.bold: true
                  // A ring reads as one ("Voice call from Laura"), never as an invitation to a table.
                  text: !message_bubble.isPluginInvitation ? ""
                        : message_bubble.pluginInvitationFields.rings
                          ? ( message_bubble.pluginInvitationFields.isOwn
                              ? qsTr( "%1 to %2", "a ring this side sent: the mode, then whom" ).arg( message_bubble.pluginInvitationFields.modeName ).arg( message_bubble.pluginInvitationFields.otherName )
                              : qsTr( "%1 from %2", "a ring this side received: the mode, then who" ).arg( message_bubble.pluginInvitationFields.modeName ).arg( message_bubble.pluginInvitationFields.otherName ) )
                        : message_bubble.pluginInvitationFields.capturesScreen === true
                          ? ( message_bubble.pluginInvitationFields.isOwn
                              ? qsTr( "You offered to share your screen with %1" ).arg( message_bubble.pluginInvitationFields.otherName )
                              : qsTr( "%1 wants to share the screen with you" ).arg( message_bubble.pluginInvitationFields.otherName ) )
                        : message_bubble.pluginInvitationFields.continues === true && !message_bubble.pluginInvitationFields.isOwn
                          ? ( ( message_bubble.pluginInvitationFields.appName || "" ).length > 0
                              //: The title of a host's offer to continue a session this side lost (its app closed): %1 is the host, %2 the app ("Giulia - Briscola").
                              ? qsTr( "%1 - %2" ).arg( message_bubble.pluginInvitationFields.otherName ).arg( message_bubble.pluginInvitationFields.appName )
                              //: The title of a host's offer to continue a session this side lost, its app not here: %1 is the host, name first.
                              : qsTr( "%1 - Session" ).arg( message_bubble.pluginInvitationFields.otherName ) )
                        : message_bubble.pluginInvitationFields.isOwn
                          ? qsTr( "You invited %1 to %2 (%3)" ).arg( message_bubble.pluginInvitationFields.otherName ).arg( message_bubble.pluginInvitationFields.pluginName ).arg( message_bubble.pluginInvitationFields.modeName )
                          : qsTr( "%1 invites you to %2 (%3)" ).arg( message_bubble.pluginInvitationFields.otherName ).arg( message_bubble.pluginInvitationFields.pluginName ).arg( message_bubble.pluginInvitationFields.modeName )
                }

                // Where it stands ("Started", "Paused", ...); while nothing is to say yet (the answer's buttons), the seats --
                // a table's: a shared screen has none to count.
                PlainText
                {
                  objectName: "pluginInvitationStateLine"
                  readonly property string stateText: message_bubble.isPluginInvitation && !plugin_invitation_buttons.visible
                    ? message_bubble.pluginInvitationStateText( message_bubble.pluginInvitationFields.state, message_bubble.pluginInvitationFields.isOwn ) : ""
                  // The offer to continue asks its question while it waits for the answer, in place of the seats.
                  readonly property string seatsText: !message_bubble.isPluginInvitation || message_bubble.pluginInvitationFields.capturesScreen === true ? ""
                    : message_bubble.pluginInvitationFields.continues === true && !message_bubble.pluginInvitationFields.isOwn
                      ? qsTr( "Do you want to continue the session in progress?" )
                      //: A participant fills a seat: a player's place in a game or session.
                      : qsTr( "%n participant(s)", "", message_bubble.pluginInvitationFields.seats )
                  visible: text.length > 0
                  width: parent.width
                  wrapMode: Text.Wrap
                  color: message_bubble.secondaryWordsColor
                  font.italic: stateText.length > 0 && themeController.drawsItalic( text, themeController.fontRevision )
                  font.pointSize: theme.fontSizeCaption
                  text: stateText.length > 0 ? stateText : seatsText
                }
              }

              // The inviter's explicit start with whoever accepted.
              ActionButton
              {
                id: plugin_invitation_start_now
                objectName: "pluginInvitationStartNowButton"
                visible: message_bubble.isPluginInvitation && message_bubble.pluginInvitationFields.isOwn && message_bubble.pluginInvitationFields.canStartNow === true
                anchors.verticalCenter: parent.verticalCenter
                kind: "filled"
                iconName: "play"
                text: qsTr( "Start now" )
                onClicked: pluginController.startWithAccepted( message_bubble.pluginInvitationFields.sessionId )
              }

              // The way back to a session this side takes part in, its window closed or the game put aside: Open while it
              // runs, Resume while it is paused (its screen opens by itself once it runs again).
              ActionButton
              {
                id: plugin_invitation_open
                objectName: "pluginInvitationOpenButton"
                readonly property bool resumes: message_bubble.pluginInvitationFields.state === "suspended"
                visible: message_bubble.isPluginInvitation && message_bubble.pluginInvitationFields.canOpen === true
                anchors.verticalCenter: parent.verticalCenter
                kind: resumes ? "filled" : "outlined"
                iconName: resumes ? "play" : "arrow-up-right" // Open as the attachment's Open
                text: resumes
                  ? qsTr( "Resume" )
                  //: A button: the verb.
                  : qsTr( "Open" )
                Accessible.name: resumes
                  //: The invitation card's button, named after what it resumes: %1 is the game or tool ("Resume BeeChess").
                  ? qsTr( "Resume %1" ).arg( message_bubble.pluginInvitationFields.pluginName )
                  //: The invitation card's button, named after what it opens: %1 is the game or tool ("Open BeeChess").
                  : qsTr( "Open %1" ).arg( message_bubble.pluginInvitationFields.pluginName )
                onClicked:
                {
                  if( resumes )
                    pluginController.resumeSession( message_bubble.pluginInvitationFields.sessionId )
                  else
                    pluginController.requestOpenSession( message_bubble.pluginInvitationFields.sessionId )
                }
              }
            }

            // No plugin here: the readable fallback and its store link -- plain text and a real button, nothing a peer
            // wrote is ever markup; the address opens only after the person's yes (AttachmentOpener::openStoreLink()).
            Flow
            {
              id: plugin_invitation_fallback
              visible: message_bubble.isPluginInvitation && !message_bubble.pluginInvitationFields.isOwn && !message_bubble.pluginInvitationFields.hasPlugin
              width: parent.width
              spacing: 6

              PlainText
              {
                objectName: "pluginInvitationMissingText"
                width: Math.min( implicitWidth, plugin_invitation_fallback.width )
                wrapMode: Text.Wrap
                color: message_bubble.secondaryWordsColor
                font.pointSize: theme.fontSizeCaption
                text: !plugin_invitation_fallback.visible ? ""
                      //: On an invitation to a game received with the games off. 'Apps' is the tab of that name.
                      : message_bubble.pluginInvitationFields.gamesOff === "person" ? qsTr( "Games are turned off. You can turn them on in Apps." )
                      //: The same where the person cannot turn them on.
                      : message_bubble.pluginInvitationFields.gamesOff === "administrator" ? qsTr( "Games are turned off. Only your administrator can turn them on." )
                      : qsTr( "You do not have %1." ).arg( message_bubble.pluginInvitationFields.pluginName )
              }

              ActionButton
              {
                objectName: "pluginInvitationGetItButton"
                visible: plugin_invitation_fallback.visible && message_bubble.pluginInvitationFields.storeUrl.length > 0
                         && message_bubble.pluginInvitationFields.gamesOff.length === 0 // nothing to get before the games are on
                kind: "text"
                //: The button that installs the missing plugin.
                text: qsTr( "Get it" )
                onClicked: attachmentOpener.openStoreLink( message_bubble.pluginInvitationFields.storeUrl, model.senderDisplayName,
                                                           message_bubble.pluginInvitationFields.pluginName )
              }
            }

            // Right-aligned under the title: the answer sits at the card's trailing edge, not under the badge.
            Row
            {
              id: plugin_invitation_buttons
              // A ring is answered on the strip on top, never twice: its card has no buttons.
              visible: message_bubble.isPluginInvitation && !message_bubble.pluginInvitationFields.isOwn && message_bubble.pluginInvitationFields.hasPlugin
                       && message_bubble.pluginInvitationFields.rings !== true
                       && message_bubble.pluginInvitationFields.state === "pending"
              anchors.right: parent.right
              spacing: 8

              ActionButton
              {
                objectName: "pluginInvitationAcceptButton"
                kind: "filled"
                iconName: message_bubble.pluginInvitationFields.capturesScreen === true ? "eye" : "check"
                //: Accepting an invitation to watch someone's shared screen.
                text: message_bubble.pluginInvitationFields.capturesScreen === true ? qsTr( "View" )
                      //: Accepting a host's offer to continue the session this side lost.
                      : message_bubble.pluginInvitationFields.continues === true ? qsTr( "Continue" )
                      : qsTr( "Accept" )
                // Our answer on its way to Core: one tap, one answer.
                enabled: message_bubble.pluginInvitationFields.answering !== true
                onClicked: chatMessageListModel.answerPluginInvitation( model.messageUuid, true )
              }

              ActionButton
              {
                objectName: "pluginInvitationDeclineButton"
                iconName: "close"
                //: Declining a host's offer to continue the session this side lost: it ends for everybody.
                //: A button: the verb.
                text: message_bubble.pluginInvitationFields.continues === true ? qsTr( "End" ) : qsTr( "Decline" )
                enabled: message_bubble.pluginInvitationFields.answering !== true
                onClicked: chatMessageListModel.answerPluginInvitation( model.messageUuid, false )
              }
            }
          }
        }
      }

      // A peer's text is plain text, always: never read as markup. A text
      // that needs styling comes as rich text built from it, escaped
      // (ChatMessageListModel's richText): each "@Name" of a group message
      // bold in the accent, a mention of me also on its soft tint, the
      // words a search found on searchMatchColor.
      Loader
      {
        id: code_block_loader
        active: message_bubble.isCode && !model.isDeleted
        visible: active
        width: parent.width
        sourceComponent: Component
        {
          CodeBlock
          {
            id: code_block
            objectName: "codeBlock"
            width: parent.width
            fields: message_bubble.isCode ? message_bubble.codeFields : ({})
            onCopyRequested:
            {
              clipboardController.setText( model.text ) // copies: a code block's Copy, confirmed on its own button
              code_block.confirmCopied()
            }
            onOpenRequested:
            {
              if( message_bubble.ListView.view && message_bubble.ListView.view.openCodeViewer )
                message_bubble.ListView.view.openCodeViewer( model.text, message_bubble.codeFields.language, model.senderDisplayName )
            }
          }
        }
      }

      Loader
      {
        id: poll_card_loader
        active: message_bubble.isPoll && !model.isDeleted
        visible: active
        width: parent.width
        sourceComponent: Component
        {
          PollCard
          {
            id: poll_card
            objectName: "pollCard"
            width: parent.width
            fields: message_bubble.isPoll ? message_bubble.pollFields : ({})
            question: model.text
            onOwnBubble: message_bubble.isOwn
            secondaryWordsColor: message_bubble.secondaryWordsColor
            onAnswerToggled: ( index ) => chatMessageListModel.togglePollAnswer( model.messageUuid, index )
            onVotesRequested:
            {
              if( message_bubble.ListView.view && message_bubble.ListView.view.openPollVotes )
                message_bubble.ListView.view.openPollVotes( model.messageUuid, model.text );
            }
          }
        }
      }

      // BEEP's preview: the line the room can show, and the way to the whole.
      Loader
      {
        id: default_chat_preview_block_loader
        active: message_bubble.isDefaultChatPreview
        visible: active
        width: parent.width
        sourceComponent: Component
        {
          Column
          {
            id: default_chat_preview_block
            objectName: "defaultChatPreviewBlock"
            readonly property real bubbleNaturalWidth: Math.max( default_chat_preview_line.implicitWidth + ( default_chat_preview_icon.visible ? default_chat_preview_icon.width + 6 : 0 ), default_chat_preview_more.implicitWidth, 220 )
            width: parent.width
            spacing: 6

            Row
            {
              width: parent.width
              spacing: 6

              // A file: the file's icon, then its name and size as its own bubble shows them -- no word to translate.
              Icon
              {
                id: default_chat_preview_icon
                objectName: "defaultChatPreviewFileIcon"
                visible: message_bubble.isDefaultChatPreview && message_bubble.defaultChatPreviewFields.kind === "file"
                         && message_bubble.defaultChatPreviewFields.fileName.length > 0
                y: 1
                name: "file"
                size: 16
                color: message_bubble.secondaryWordsColor
              }

              Text
              {
                id: default_chat_preview_line
                objectName: "defaultChatPreviewLine"
                width: parent.width - ( default_chat_preview_icon.visible ? default_chat_preview_icon.width + parent.spacing : 0 )
                text: !message_bubble.isDefaultChatPreview ? ""
                      : default_chat_preview_icon.visible ? message_bubble.defaultChatPreviewFields.fileName + " (" + FileSizeText.ofBytes( message_bubble.defaultChatPreviewFields.fileSize ) + ")"
                      : message_bubble.defaultChatPreviewFields.line
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: theme.textPrimaryColor
              }
            }

            ActionButton
            {
              id: default_chat_preview_more
              objectName: "defaultChatPreviewMoreButton"
              anchors.right: parent.right
              iconName: "arrow-up-right" // Open as the attachment's Open: it leads to the whole message
              text: qsTr( "More..." )
              Accessible.description: qsTr( "Opens the whole message in the private chat with its sender" )
              onClicked:
              {
                if( message_bubble.ListView.view && message_bubble.ListView.view.openWholeMessage )
                  message_bubble.ListView.view.openWholeMessage( message_bubble.defaultChatPreviewFields )
              }
            }
          }
        }
      }

      // The text a mouse selects in part, as WhatsApp and Telegram Desktop:
      // a word, a password, a ticket number, copied with Ctrl+C or the
      // menu's Copy. Read-only, never reached by Tab (the bubble is). A
      // finger keeps the swipe and the long press: a touch selects nothing.
      // In multi-select mode a click on the text picks the message.
      TextEdit
      {
        id: text_label
        objectName: "messageTextLabel"
        readonly property bool isStyled: model.richText.length > 0
        readonly property string shownText: text_label.isStyled ? model.richText : model.text
        visible: !model.isDeleted && !model.hasAttachment && !message_bubble.isMissedAttempt && !message_bubble.isPoll && !message_bubble.isDefaultChatPreview && !message_bubble.isCode && !( ( message_bubble.isInvitation || message_bubble.isPluginInvitation ) && model.text.length === 0 )
        width: parent.width
        text: text_label.shownText
        textFormat: text_label.isStyled ? TextEdit.RichText : TextEdit.PlainText
        // **Deliberately the text set again at each change of format**: a
        // text edit turned from rich to plain keeps its document's HTML as
        // the new plain text (the qrichtext header first), and the text's
        // own binding, evaluated before, does not run again. A plain
        // message stays plain text: never HTML to escape.
        onTextFormatChanged: if( text_label.text !== text_label.shownText ) text_label.text = Qt.binding( function() { return text_label.shownText } )
        wrapMode: TextEdit.Wrap
        color: theme.textPrimaryColor
        readOnly: true
        selectByMouse: true
        enabled: !chatMessageListModel.selectionActive
        activeFocusOnTab: false
        selectionColor: theme.accentColor
        Accessible.role: Accessible.StaticText
        Accessible.name: model.text
        // A web address in the text is a link (the model's rich text): a
        // click opens it in the system's browser, a drag still selects.
        onLinkActivated: function( link ) { attachmentOpener.openLink( link ) }
        // Only a large emoji changes the size: every other text keeps the font it always had.
        Binding on font.pointSize
        {
          when: message_bubble.isLargeEmoji
          value: theme.fontSizeBody * message_bubble.largeEmojiScale
        }

        // A finger on the text: the bubble's swipe and long press, as anywhere
        // on it -- the text would take the touch and do nothing with it. A
        // mouse's press is passed on to the text, which selects.
        MouseArea
        {
          id: text_touch_area
          anchors.fill: parent
          enabled: swipe_area.enabled
          property real pressX: 0
          property real pressY: 0
          onPressed: ( mouse ) =>
          {
            if( mouse.source === Qt.MouseEventNotSynthesized )
            {
              mouse.accepted = false;
              return;
            }
            text_touch_area.pressX = mouse.x;
            text_touch_area.pressY = mouse.y;
          }
          onReleased: ( mouse ) => swipe_area.swipeEnded( mouse.x - text_touch_area.pressX, mouse.y - text_touch_area.pressY )
          // A finger's tap on a link opens it: a tap, never a swipe nor a long press.
          onClicked: ( mouse ) =>
          {
            const link = text_label.linkAt( mouse.x, mouse.y );
            if( link.length > 0 )
              attachmentOpener.openLink( link );
          }
          onPressAndHold: message_bubble.openActions()
        }

        // A pointing hand over a link, the text cursor elsewhere: the mouse shows what a click does.
        HoverHandler
        {
          cursorShape: text_label.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.IBeamCursor
        }
      }

      // Deleted for everyone by its sender: the row keeps its place and its
      // time, and says so -- the words carry the meaning, the "no" sign and
      // the grey italic only repeat it.
      Row
      {
        id: deleted_placeholder
        visible: model.isDeleted
        spacing: 6
        Accessible.role: Accessible.StaticText
        Accessible.name: deleted_placeholder_text.text

        Icon
        {
          anchors.verticalCenter: parent.verticalCenter
          name: "deleted"
          size: 14
          color: message_bubble.secondaryWordsColor
          Accessible.ignored: true
        }

        PlainText
        {
          id: deleted_placeholder_text
          width: Math.min( implicitWidth, message_bubble.maxBubbleWidth - 20 )
          text: message_bubble.isOwn ? qsTr( "You deleted this message" ) : qsTr( "This message was deleted" )
          font.italic: themeController.drawsItalic( text, themeController.fontRevision )
          color: message_bubble.secondaryWordsColor
          wrapMode: Text.Wrap
          Accessible.ignored: true
        }
      }

      // Attachment block -- replaces text_label when this message carries a
      // file (see ChatMessageListModel's own AttachmentFileNameRole/
      // TransferStateRole doc comments). isGroupOwnSend gates out
      // pause/resume/cancel for a group-chat message we sent: Core's own
      // pauseFileTransfer()/etc. can't disambiguate which recipient a
      // shared bubble's button would target once there is more than one
      // (see Core::resolveSendTransferKey()'s own doc comment) -- per-
      // recipient control lives in FileTransfersScreen.qml instead, this
      // bubble just shows aggregate, read-only progress in that case.
      // An album's first message: every tile, in place of its own preview.
      Loader
      {
        id: album_block_loader
        active: message_bubble.isAlbumHead
        visible: active
        sourceComponent: Component
        {
          AlbumGrid
          {
            items: model.albumItems
            albumSize: model.albumSize
            // albumSize in the binding: the count is read again when the album grows or shrinks.
            countText: model.albumSize > 0 ? chatMessageListModel.albumCountText( model.albumId ) : ""
            senderAndTime: ( message_bubble.isOwn ? "" : ( model.senderDisplayName + ", " ) ) + DateTimeFormat.timeOfDay( model.albumTimestamp )
            maxWidth: message_bubble.maxBubbleWidth - 24
            onTileActivated: function( index ) { message_bubble.activateAlbumTile( items[ index ] ) }
            onTileHeld: function( index, tile ) { message_bubble.holdAlbumTile( items[ index ], tile ) }
            onShowAllRequested: message_bubble.ListView.view.openAlbum( model.albumId )
          }
        }
      }

      // An album says once, under its grid, that a member was reduced to fit
      // Bluetooth -- as it has one time and one tick; a photo's own line's words.
      Text
      {
        objectName: "albumReducedForBluetoothText"
        textFormat: Text.PlainText
        visible: message_bubble.isAlbumHead && !!model.albumReducedForBluetooth
        width: album_block_loader.width
        //: Refers to a photo or image.
        text: qsTr( "Reduced for Bluetooth" )
        wrapMode: Text.Wrap
        font.pointSize: theme.fontSizeCaption
        color: message_bubble.secondaryWordsColor
      }

      Loader
      {
        id: attachment_block_loader
        active: model.hasAttachment && !model.attachmentIsVoiceMessage && !message_bubble.isAlbumHead
        visible: active
        width: parent.width
        sourceComponent: Component
        {
          Column
          {
            id: attachment_block
            width: parent.width
            spacing: 4
            // **From the visible children's own implicit widths**: they are sized
            // to this Column's width, so Column's own implicitWidth (read-only, a
            // positioner's) went circular and collapsed to the widest other line --
            // a finished transfer's "Completed" -- eliding the card's name and size
            // to "...". bubble_rect's width reads this instead.
            readonly property real naturalWidth:
            {
              var widest = 0
              for( var i = 0; i < children.length; ++i )
              {
                if( children[ i ].visible )
                  widest = Math.max( widest, children[ i ].implicitWidth )
              }
              return widest
            }

            readonly property bool isGroupOwnSend: message_bubble.isOwn
              && message_bubble.ListView.view && message_bubble.ListView.view.isGroupChat
            readonly property real transferFraction: model.transferTotalBytes > 0
              ? model.transferBytesTransferred / model.transferTotalBytes : 0

            // The file card; a tap opens the file with the OS's own handler,
            // or says it is gone (openAttachment()), as the previews below do;
            // held, the message's menu, as anywhere else on the bubble -- the
            // card's own MouseArea takes the press, so it says so itself.
            FileCard
            {
              width: parent.width
              fileName: model.attachmentFileName
              meta: FileSizeText.ofBytes( model.attachmentFileSize )
              onClicked: message_bubble.openAttachment()
              onPressAndHold: message_bubble.openActions()
            }

            RowLayout
            {
              visible: model.transferState === message_bubble.transferStateOffered && !message_bubble.isOwn
              spacing: 8

              ActionButton
              {
                objectName: "fileOfferAcceptButton"
                kind: "filled"
                iconName: "check"
                text: qsTr( "Accept" )
                onClicked: fileTransferController.acceptFileTransfer( model.messageUuid )
              }
              ActionButton
              {
                objectName: "fileOfferRejectButton"
                iconName: "close"
                text: qsTr( "Reject" )
                onClicked: fileTransferController.rejectFileTransfer( model.messageUuid )
              }
            }

            // Our own offer, the peer not decided yet: it can be withdrawn
            // (Core::cancelFileTransfer()). Not on a group's shared
            // bubble -- FileTransfersScreen.qml cancels per recipient there,
            // as for a transfer under way. The button under the words, not
            // beside them: side by side they overflowed a 375 pt phone's
            // bubble in Italian.
            ColumnLayout
            {
              visible: model.transferState === message_bubble.transferStateOffered && message_bubble.isOwn
              width: parent.width
              spacing: 6

              Text
              {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: qsTr( "Waiting for recipient..." )
                wrapMode: Text.Wrap
                font.italic: themeController.drawsItalic( text, themeController.fontRevision )
                font.pointSize: theme.fontSizeCaption
                color: message_bubble.secondaryWordsColor
              }
              ActionButton
              {
                objectName: "fileOfferCancelButton"
                visible: !attachment_block.isGroupOwnSend
                iconName: "close"
                text: qsTr( "Cancel" )
                onClicked: message_bubble.popup( "cancelTransfer" ).open()
              }
            }

            Text
            {
              textFormat: Text.PlainText
              visible: model.transferState === message_bubble.transferStateAccepted
              width: parent.width
              text: qsTr( "Preparing..." )
              wrapMode: Text.Wrap
              font.italic: themeController.drawsItalic( text, themeController.fontRevision )
              font.pointSize: theme.fontSizeCaption
              color: message_bubble.secondaryWordsColor
            }

            ColumnLayout
            {
              visible: model.transferState === message_bubble.transferStateRequesting
                || model.transferState === message_bubble.transferStateTransferring
              Layout.fillWidth: true
              width: parent.width
              spacing: 4

              ProgressBar
              {
                Layout.fillWidth: true
                from: 0
                to: 1
                value: attachment_block.transferFraction
              }

              RowLayout
              {
                visible: !attachment_block.isGroupOwnSend
                spacing: 8

                ActionButton
                {
                  objectName: "fileTransferPauseButton"
                  iconName: "pause"
                  text: qsTr( "Pause" )
                  onClicked: fileTransferController.pauseFileTransfer( model.messageUuid )
                }
                ActionButton
                {
                  objectName: "fileTransferCancelButton"
                  iconName: "close"
                  text: qsTr( "Cancel" )
                  onClicked: message_bubble.popup( "cancelTransfer" ).open()
                }
              }
            }

            // The buttons under the word, as for our own offer above.
            ColumnLayout
            {
              visible: model.transferState === message_bubble.transferStatePaused
              width: parent.width
              spacing: 6

              Text
              {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                objectName: "fileTransferPausedText"
                //: %1 is the person at the other end who paused this transfer.
                text: model.transferHeldByName.length > 0 ? qsTr( "Paused by %1" ).arg( model.transferHeldByName ) : qsTr( "Paused" )
                wrapMode: Text.Wrap
                font.pointSize: theme.fontSizeCaption
                color: message_bubble.secondaryWordsColor
              }
              RowLayout
              {
                visible: !attachment_block.isGroupOwnSend
                spacing: 8

                ActionButton
                {
                  objectName: "fileTransferResumeButton"
                  visible: model.transferHeldByName.length === 0 // it is theirs to resume: a button here would do nothing
                  iconName: "play"
                  text: qsTr( "Resume" )
                  onClicked: fileTransferController.resumeFileTransfer( model.messageUuid )
                }
                ActionButton
                {
                  objectName: "pausedTransferCancelButton"
                  iconName: "close"
                  text: qsTr( "Cancel" )
                  onClicked: message_bubble.popup( "cancelTransfer" ).open()
                }
              }
            }

            // Image/video preview. A picture shows its kept thumbnail
            // (attachmentThumbnailUrl, image://attachment): in every state the
            // thumbnail exists in -- the sender's from the offer on, the
            // receiver's once the download is complete -- and whatever became
            // of the file since. Resized (never cropped) to fit within
            // maxPreviewSide on its own long side, aspect ratio preserved --
            // a fixed-height cropped box would chop portrait photos instead
            // of showing the whole thing; the thumbnail is never larger than
            // that. A video gets a plain dark placeholder with a play glyph
            // rather than an embedded player (no full video-playback component
            // in a bubble, deliberately), while its file is there. Tapping
            // either opens the file with the OS's own default handler, or
            // says it is gone.
            Image
            {
              id: image_preview
              objectName: "attachmentImagePreview"
              visible: !!model.attachmentThumbnailUrl
              fillMode: Image.PreserveAspectFit
              source: model.attachmentThumbnailUrl || ""
              Accessible.role: Accessible.Graphic
              Accessible.name: qsTr( "Picture: %1" ).arg( model.attachmentFileName || "" )

              readonly property real maxPreviewSide: 300
              // Also never wider than the bubble itself has room for
              // (message_bubble.maxBubbleWidth, minus the same 24px horizontal
              // chrome its own width calculation above already accounts for) --
              // a wide landscape photo would otherwise overflow a narrow bubble
              // even after the 300px cap.
              readonly property real availableWidth: Math.min( maxPreviewSide, message_bubble.maxBubbleWidth - 24 )
              readonly property real previewScale: implicitWidth > 0 && implicitHeight > 0
                ? Math.min( 1, maxPreviewSide / Math.max( implicitWidth, implicitHeight ), availableWidth / implicitWidth )
                : 1
              width: implicitWidth * previewScale
              height: implicitHeight * previewScale

              MouseArea
              {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: message_bubble.openAttachment()
                onPressAndHold: message_bubble.openActions()
              }
            }

            // A photo its sender reduced to fit Bluetooth, on both sides: the
            // offer says so, so the receiver knows it is not the original.
            Text
            {
              objectName: "attachmentReducedForBluetoothText"
              textFormat: Text.PlainText
              visible: !!model.attachmentReducedForBluetooth
              width: parent.width
              //: Refers to a photo or image.
              text: qsTr( "Reduced for Bluetooth" )
              wrapMode: Text.Wrap
              font.pointSize: theme.fontSizeCaption
              color: message_bubble.secondaryWordsColor
            }

            Rectangle
            {
              id: video_preview
              visible: !!model.attachmentOpenPath && model.attachmentMimeType && model.attachmentMimeType.indexOf( "video/" ) === 0
              width: parent.width
              height: 160
              radius: theme.chipRadius - 2
              // Media chrome, not theme: a video placeholder is black with a
              // white play glyph in both themes, like any player.
              color: "#000000"

              Icon
              {
                anchors.centerIn: parent
                name: "play"
                size: 40
                color: "#FFFFFF"
              }

              MouseArea
              {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: message_bubble.openAttachment()
                onPressAndHold: message_bubble.openActions()
              }
            }

            // The state on the left -- for the sender "Completed" says the
            // recipient has the file -- and, once Completed, on a computer, what
            // can be done with it on the right, as two small outlined
            // ActionButtons: Open (or "Not available" when the file is gone)
            // and Show folder while its folder is there. On one line when the
            // bubble has room, else the actions go below, still on the right.
            // A phone has no folder to show, and the card and the picture open
            // at a tap.
            Item
            {
              id: transfer_state_row
              objectName: "attachmentStateRow"
              visible: model.transferState >= message_bubble.transferStateCompleted
              width: parent.width
              readonly property bool showsFileActions: message_bubble.isDesktop && model.transferState === message_bubble.transferStateCompleted
              readonly property real gap: 12
              readonly property bool onOneLine: !showsFileActions || state_label.implicitWidth + gap + file_actions.lineWidth <= width
              implicitWidth: state_label.implicitWidth + ( showsFileActions ? gap + file_actions.lineWidth : 0 )
              implicitHeight: onOneLine
                ? Math.max( state_label.implicitHeight, showsFileActions ? file_actions.implicitHeight : 0 )
                : state_label.implicitHeight + 2 + file_actions.implicitHeight

              PlainText
              {
                id: state_label
                y: transfer_state_row.onOneLine ? ( transfer_state_row.height - height ) / 2 : 0
                width: Math.min( implicitWidth, transfer_state_row.width ) // a reason of a sentence wraps inside the bubble
                wrapMode: Text.Wrap
                text: message_bubble.terminalStateLabel( model.transferState )
                font.pointSize: theme.fontSizeCaption
                color: model.transferState === message_bubble.transferStateCompleted ? theme.successTextColor : message_bubble.dangerWordsColor
              }

              // Side by side, or one over the other where the bubble is too narrow for both (a long translation on
              // the narrowest window): never past the bubble's edge.
              Grid
              {
                id: file_actions
                /** Both buttons on one line, from the shown ones' own widths: the bubble's width reads it, never the Grid's own. */
                readonly property real lineWidth:
                {
                  let width = 0
                  let shown = 0
                  for( const child of [ open_button, not_available_text, show_folder_button ] )
                  {
                    if( child.visible )
                    {
                      width += child.implicitWidth
                      ++shown
                    }
                  }
                  return width + Math.max( 0, shown - 1 ) * columnSpacing
                }
                visible: transfer_state_row.showsFileActions
                anchors.right: parent.right
                y: transfer_state_row.onOneLine ? ( transfer_state_row.height - height ) / 2 : state_label.implicitHeight + 2
                columns: file_actions.lineWidth <= transfer_state_row.width ? 3 : 1
                columnSpacing: 4
                rowSpacing: 4
                horizontalItemAlignment: Grid.AlignRight
                verticalItemAlignment: Grid.AlignVCenter

                // Neither takes the focus on a press: the composer keeps it.
                ActionButton
                {
                  id: open_button
                  objectName: "attachmentOpenButton"
                  visible: !!model.attachmentOpenPath || model.attachmentInVault === true
                  focusPolicy: Qt.TabFocus
                  iconName: "arrow-up-right"
                  //: A button: the verb.
                  text: qsTr( "Open" )
                  onClicked: message_bubble.openAttachment()
                }

                Text
                {
                  id: not_available_text
                  objectName: "attachmentNotAvailableText"
                  textFormat: Text.PlainText
                  visible: !model.attachmentOpenPath && model.attachmentInVault !== true
                  rightPadding: 6
                  text: qsTr( "Not available" ) // fits: two short words in place of the Open button
                  font.pointSize: theme.fontSizeCaption
                  color: message_bubble.secondaryWordsColor
                }

                ActionButton
                {
                  id: show_folder_button
                  objectName: "attachmentShowFolderButton"
                  visible: !!model.attachmentLastFolder
                  focusPolicy: Qt.TabFocus
                  iconName: "folder"
                  text: qsTr( "Show folder" )
                  onClicked: message_bubble.showAttachmentFolder()
                }
              }
            }

            ActionButton
            {
              objectName: "fileTransferRetryButton"
              visible: message_bubble.retriesDownload
              iconName: "arrow-down"
              text: qsTr( "Try again" )
              onClicked: fileTransferController.retryFileTransfer( model.messageUuid )
            }

            // Our own file, edited after it was sent: what was offered is
            // gone, and the file as it is now goes as a new message to the
            // same chat -- one message, one content (WhatsApp and Telegram
            // freeze an attachment at the send). Never sent without asking.
            ActionButton
            {
              objectName: "sendChangedFileButton"
              visible: message_bubble.isOwn && model.transferSourceChanged === true && !!model.attachmentOpenPath
              iconName: "send"
              //: Under a sent file whose original was edited after it was sent: sends the file as it is now, as a new message.
              text: qsTr( "Send the changed file" )
              onClicked:
              {
                if( message_bubble.ListView.view && message_bubble.ListView.view.sendChangedFile )
                  message_bubble.ListView.view.sendChangedFile( model.attachmentOpenPath )
              }
            }
          }
        }
      }

      // Voice note bubble. Because of the receive-side auto-accept
      // (acceptsVoiceMessages()), a received voice attachment skips
      // straight from Offered to Requesting/Transferring -- never the
      // Offered-with-buttons case attachment_block shows for every other
      // kind. Two rows, three columns, the same order for own and
      // received notes:
      //   [ play ]  [ waveform with the playhead dot ]  [ avatar + mic ]
      //   [      ]  [ counter / status   footer_row   ]  [ or speed pill ]
      // The waveform is the sender's own (ChatMessageAttachment::waveform),
      // so it shows from the first byte, dimmed until the note is playable.
      // Made only for a voice note, as the rarer kinds' blocks are: the
      // bubble reads its width and its footer's slot through the Loader.
      // **Deliberately roomier than a text bubble**, WhatsApp's way: its own
      // padding puts the avatar 14 from the bubble's top, bottom and right
      // edge and the play button 14 from the left, 12 between the columns
      // and 4 between the waveform and the counter under it: the bubble's
      // own margins are a line of text's, too tight around a 44 avatar.
      Loader
      {
        id: voice_message_block_loader
        active: model.hasAttachment && model.attachmentIsVoiceMessage
        visible: active
        width: parent.width
        sourceComponent: Component
        {
          Column
          {
            id: voice_message_block
            objectName: "voiceMessageBlock"
            width: parent.width
            topPadding: 6
            bottomPadding: 8
            leftPadding: 2
            rightPadding: 4

            // What the bubble reads through the Loader: its width, and where its footer goes.
            readonly property real naturalWidth: voice_player_row.implicitWidth + leftPadding + rightPadding
            readonly property Item footerSlot: voice_footer_slot

            readonly property bool isLoadedHere: voicePlaybackController.currentMessageUuid === model.messageUuid
            // No file check here, unlike the video preview above: a
            // Completed voice attachment's own localPath is
            // deliberately empty once vaulted (there is no real file left on
            // disk), Completed itself is already the right, sufficient signal
            // that playback bytes are fetchable from beecache.db. The
            // sender's own note is vaulted the moment it is sent
            // (Core::sentVoiceMessageVaultRequested()), so it plays whatever
            // the transfer state -- listening back right after sending, e.g.
            // to delete it, while the recipient is still offline.
            readonly property bool isPlayable: message_bubble.isOwn || model.transferState === message_bubble.transferStateCompleted
            readonly property bool isTransferring: model.transferState === message_bubble.transferStateRequesting
              || model.transferState === message_bubble.transferStateTransferring
            // A received note whose bytes are moving: how far, 0 to 99 -- the play button's place says it, since over
            // Bluetooth the ring alone stays almost empty for a long time and nothing seems to happen. Completed: Play.
            readonly property bool showsDownloadPercent: !message_bubble.isOwn && model.transferState === message_bubble.transferStateTransferring
            readonly property int downloadPercent: model.transferTotalBytes > 0
              ? Math.max( 0, Math.min( 99, Math.floor( 100 * model.transferBytesTransferred / model.transferTotalBytes ) ) ) : 0
            readonly property real effectiveDurationMs: isLoadedHere && voicePlaybackController.durationMs > 0 ? voicePlaybackController.durationMs : model.attachmentDurationMs
            // A received note nobody here has played yet -- the honey mic badge.
            readonly property bool isUnplayed: !message_bubble.isOwn && !model.isVoicePlayed

            // What attachment_block's own labels say for the same states:
            // waiting for an offline recipient (own note), paused, or a
            // terminal failure on either side -- shown in the counter's place.
            readonly property bool isWaiting: message_bubble.isOwn && model.transferState === message_bubble.transferStateOffered
            readonly property bool isPaused: model.transferState === message_bubble.transferStatePaused
            readonly property bool isFailure: model.transferState > message_bubble.transferStateCompleted
            // A received note not here yet and not moving: offered and not
            // taken, or taken and waiting for its sender to be reachable --
            // said with the sender's name, never a dead Play alone (WhatsApp's
            // arrow). **Deliberately no size**: beside the name it no longer
            // fits a phone's bubble in Italian, and a note is measured by its
            // length, which the waveform shows.
            // Requesting too: asked again after a failure, nothing has come yet.
            readonly property bool isAwaitingSender: !message_bubble.isOwn
              && ( model.transferState === message_bubble.transferStateOffered || model.transferState === message_bubble.transferStateAccepted
                   || model.transferState === message_bubble.transferStateRequesting )
            // What the play button does while a received note is not here:
            // take the offer now, resume a paused download, or ask again for
            // a failed one. A taken one waiting for its sender has nothing to
            // ask: the request goes by itself once the sender is reachable.
            readonly property bool fetchesNow: !message_bubble.isOwn
              && ( model.transferState === message_bubble.transferStateOffered
                   || ( model.transferState === message_bubble.transferStatePaused && model.transferHeldByName.length === 0 )
                   || message_bubble.retriesDownload )

            function fetchNow()
            {
              if( model.transferState === message_bubble.transferStateOffered )
                fileTransferController.acceptFileTransfer( model.messageUuid );
              else if( message_bubble.retriesDownload )
                fileTransferController.retryFileTransfer( model.messageUuid );
              else
                fileTransferController.resumeFileTransfer( model.messageUuid );
            }

            function startPlayback( position_ms )
            {
              chatMessageListModel.markVoicePlayed( model.messageUuid );
              if( position_ms === undefined )
                voicePlaybackController.togglePlayback( model.messageUuid, model.attachmentContentHash );
              else
                voicePlaybackController.playFrom( model.messageUuid, model.attachmentContentHash, position_ms );
            }

            RowLayout
            {
              id: voice_player_row
              width: parent.width - parent.leftPadding - parent.rightPadding
              spacing: 12

              // Column 1: play/pause, circled by the download progress while a
              // received note's bytes are still moving.
              Item
              {
                objectName: "voicePlaySlot"
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
                Layout.alignment: Qt.AlignVCenter

                Canvas
                {
                  id: voice_download_ring
                  anchors.fill: parent
                  visible: voice_message_block.isTransferring
                  readonly property real progress: model.transferTotalBytes > 0 ? model.transferBytesTransferred / model.transferTotalBytes : 0
                  onProgressChanged: requestPaint()
                  onVisibleChanged: requestPaint()
                  onPaint:
                  {
                    const ctx = getContext( "2d" );
                    ctx.reset();
                    ctx.lineWidth = 3;
                    ctx.lineCap = "round";
                    ctx.strokeStyle = theme.voiceWaveformUnplayedColor;
                    ctx.beginPath();
                    ctx.arc( width / 2, height / 2, width / 2 - 2, 0, 2 * Math.PI );
                    ctx.stroke();
                    ctx.strokeStyle = theme.voiceWaveformPlayedColor;
                    ctx.beginPath();
                    ctx.arc( width / 2, height / 2, width / 2 - 2, -Math.PI / 2, -Math.PI / 2 + 2 * Math.PI * progress );
                    ctx.stroke();
                  }
                }

                // The number in the locale's digits; where the sign goes is the translation's ("%37" in Turkish). A screen reader reads "37%".
                PlainLabel
                {
                  objectName: "voiceDownloadPercent"
                  anchors.centerIn: parent
                  visible: voice_message_block.showsDownloadPercent
                  //: a percentage; put the sign where your language writes it
                  text: qsTr( "%1%" ).arg( Qt.locale().toString( voice_message_block.downloadPercent ) ) // fits: two digits and a sign inside the 40 px ring
                  color: theme.voiceWaveformPlayedColor
                  font.pointSize: theme.fontSizeCaption
                  font.weight: Font.DemiBold
                  Accessible.role: Accessible.StaticText
                  Accessible.name: text
                }

                RoundIconButton
                {
                  objectName: "voicePlayButton"
                  visible: !voice_message_block.showsDownloadPercent
                  readonly property bool isPlayingHere: voice_message_block.isLoadedHere && voicePlaybackController.isPlaying
                  anchors.centerIn: parent
                  enabled: voice_message_block.isPlayable || voice_message_block.fetchesNow
                  name: voice_message_block.fetchesNow ? "arrow-down" : isPlayingHere ? "pause" : "play"
                  text: voice_message_block.fetchesNow ? ( voice_message_block.isPaused ? qsTr( "Resume" )
                                                           : message_bubble.retriesDownload ? qsTr( "Try again" ) : qsTr( "Download now" ) )
                    : isPlayingHere ? qsTr( "Pause" ) : qsTr( "Play" )
                  onClicked: voice_message_block.fetchesNow ? voice_message_block.fetchNow() : voice_message_block.startPlayback()
                }
              }

              // Column 2: the waveform, and under it the counter on the left
              // and this bubble's own footer_row on the right -- reparented
              // into voice_footer_slot below, so a voice note has no extra
              // footer line of its own.
              ColumnLayout
              {
                Layout.fillWidth: true
                // What bubble_rect's own voiceNaturalWidth reads through the
                // row's implicitWidth: one width from the first byte to
                // playable, wider only while a status line ("Waiting for
                // recipient...") needs the room beside the footer. A narrow
                // window caps the bubble at maxBubbleWidth and fillWidth then
                // shrinks the waveform below this.
                Layout.preferredWidth: Math.max( 180, voice_status_text.isStatus ? Math.ceil( voice_status_text.implicitWidth + footer_row.implicitWidth ) + 6 : 0 )
                Layout.alignment: Qt.AlignVCenter
                spacing: 4

                VoiceWaveform
                {
                  objectName: "voiceWaveform"
                  Layout.fillWidth: true
                  Layout.preferredHeight: 26
                  bars: model.attachmentWaveform
                  progress: voice_message_block.isLoadedHere && voice_message_block.effectiveDurationMs > 0
                    ? voicePlaybackController.positionMs / voice_message_block.effectiveDurationMs : 0
                  opacity: voice_message_block.isPlayable ? 1 : 0.5
                  // In multi-select mode a tap belongs to swipe_area's own
                  // select toggle, never to seeking.
                  interactive: voice_message_block.isPlayable && !chatMessageListModel.selectionActive
                  onSeekRequested: ( fraction ) => voice_message_block.startPlayback( Math.round( fraction * voice_message_block.effectiveDurationMs ) )
                  onContextMenuRequested: message_bubble.openActions()
                }

                Item
                {
                  id: voice_footer_slot
                  Layout.fillWidth: true
                  // The taller of the two: a counter taller than the footer's
                  // line would otherwise spill up onto the waveform.
                  Layout.preferredHeight: Math.max( footer_row.implicitHeight, voice_status_text.implicitHeight )

                  PlainText
                  {
                    id: voice_status_text
                    objectName: "voiceStatusText"
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max( 0, parent.width - footer_row.implicitWidth - 6 )
                    elide: Text.ElideRight
                    readonly property bool isStatus: voice_message_block.isWaiting || voice_message_block.isAwaitingSender
                      || voice_message_block.isPaused || voice_message_block.isFailure
                    text: voice_message_block.isWaiting ? qsTr( "Waiting for recipient..." )
                      : voice_message_block.isAwaitingSender ? qsTr( "Waiting for %1" ).arg( model.senderDisplayName )
                      : voice_message_block.isPaused ? ( model.transferHeldByName.length > 0 ? qsTr( "Paused by %1" ).arg( model.transferHeldByName ) : qsTr( "Paused" ) )
                      : voice_message_block.isFailure ? message_bubble.terminalStateLabel( model.transferState )
                      // Playing (or paused mid-way): the clock that runs, "0:01"; at rest the note's length, "4s".
                      : voice_message_block.isLoadedHere ? appController.clockDuration( voicePlaybackController.positionMs )
                      : appController.compactDuration( model.attachmentDurationMs )
                    font.italic: ( voice_message_block.isWaiting || voice_message_block.isAwaitingSender ) && themeController.drawsItalic( text, themeController.fontRevision )
                    // The footer's size: one line of small print beside the time.
                    font.pointSize: theme.fontSizeSmall
                    color: voice_message_block.isFailure ? message_bubble.dangerWordsColor : message_bubble.secondaryWordsColor
                  }
                }
              }

              // Column 3: the sender's avatar with a mic badge at 4 o'clock --
              // swapped for the playback-speed pill while this note is loaded.
              Item
              {
                objectName: "voiceAvatarSlot"
                Layout.preferredWidth: 44
                Layout.preferredHeight: 44
                Layout.alignment: Qt.AlignVCenter

                AvatarImage
                {
                  anchors.fill: parent
                  visible: !voice_message_block.isLoadedHere
                  userId: model.senderId
                  avatarVersion: model.senderAvatarVersion
                  displayName: model.senderDisplayName
                  colorHex: model.senderColorHex
                }

                Rectangle
                {
                  visible: !voice_message_block.isLoadedHere
                  width: 20
                  height: 20
                  radius: width / 2
                  anchors.right: parent.right
                  anchors.bottom: parent.bottom
                  anchors.rightMargin: -3
                  anchors.bottomMargin: -3
                  color: voice_message_block.isUnplayed ? theme.voiceBadgeUnplayedColor : theme.voiceBadgePlayedColor
                  border.width: 2
                  border.color: bubble_rect.color

                  Icon
                  {
                    anchors.centerIn: parent
                    name: "mic"
                    size: 12
                    color: voice_message_block.isUnplayed ? theme.voiceBadgeUnplayedIconColor : theme.voiceBadgePlayedIconColor
                  }
                }

                Rectangle
                {
                  visible: voice_message_block.isLoadedHere
                  anchors.centerIn: parent
                  width: 42
                  height: 24
                  radius: height / 2
                  color: theme.accentColor

                  PlainText
                  {
                    objectName: "voiceRateLabel"
                    anchors.centerIn: parent
                    // The pill's width is fixed (it sits on the avatar): the
                    // caption size at most, smaller when "1.5×" would not fit.
                    width: parent.width - 8
                    horizontalAlignment: Text.AlignHCenter
                    fontSizeMode: Text.HorizontalFit
                    minimumPointSize: 7
                    text: voicePlaybackController.playbackRate === 1.5 ? "1.5×" : voicePlaybackController.playbackRate === 2 ? "2×" : "1×"
                    font.pointSize: theme.fontSizeCaption
                    font.weight: Font.DemiBold
                    color: theme.textOnAccentColor
                  }

                  MouseArea
                  {
                    anchors.fill: parent
                    // Wider than the pill itself: a small target on a phone.
                    anchors.margins: -6
                    onClicked: voicePlaybackController.cyclePlaybackRate()
                  }
                }
              }
            }
          }
        }
      }

      // Time and marks bottom-right, WhatsApp-style: the ticks (own
      // messages) after the time, the star/pin before it.
      RowLayout
      {
        id: footer_row
        objectName: "messageFooterRow"
        // A voice note shows its footer inside the player's second row
        // (voice_footer_slot) instead of on a line of its own.
        parent: voice_message_block_loader.item ? voice_message_block_loader.item.footerSlot : content_column
        width: parent.width
        anchors.verticalCenter: voice_message_block_loader.item ? parent.verticalCenter : undefined
        spacing: 4

        /** The room's own message: how many have it, live as the receipts arrive. */
        readonly property bool showsDelivered: message_bubble.isOwn && message_bubble.ListView.view
                                               && message_bubble.ListView.view.isDefaultChat === true

        // At the leading edge, the time staying at the trailing one as on
        // every bubble: glued to the time, the sentence read as part of it.
        PlainText
        {
          objectName: "deliveredCountText"
          visible: footer_row.showsDelivered
          Layout.alignment: Qt.AlignVCenter
          //: The footer of your own BEEP, at the bubble's leading edge: %n people have it.
          text: qsTr( "Delivered to %n", "", model.deliveredCount )
          font.pointSize: theme.fontSizeSmall
          color: message_bubble.secondaryWordsColor
          elide: Text.ElideRight
        }

        Item { Layout.fillWidth: true }

        // The glyphs beside the time grow with it at a large text size, as
        // its words do; their desktop sizes are the floor, so a computer's
        // footer stays as it was.
        FontMetrics
        {
          id: footer_metrics
          font.pointSize: theme.fontSizeSmall
        }
        readonly property int smallGlyphSize: Math.max( 12, Math.round( footer_metrics.height * 0.7 ) )

        // The personal star, in honey (importantColor).
        Icon
        {
          objectName: "messageImportantIcon"
          visible: model.isImportant
          name: "star"
          size: footer_row.smallGlyphSize
          color: theme.importantColor
        }

        // The pin marker.
        Icon
        {
          objectName: "messagePinnedIcon"
          visible: model.isPinned
          name: "pin"
          size: footer_row.smallGlyphSize
          color: message_bubble.secondaryWordsColor
        }

        // Its sender changed it: the word, never an icon alone.
        Text
        {
          textFormat: Text.PlainText
          visible: model.isEdited
          //: Beside a message's time when its sender changed its text.
          text: qsTr( "edited" ) // fits: one word in small print beside the time
          font.pointSize: theme.fontSizeSmall
          font.italic: themeController.drawsItalic( text, themeController.fontRevision )
          color: message_bubble.secondaryWordsColor
        }

        MessageTimeTicks
        {
          wordsColor: message_bubble.secondaryWordsColor
          dangerWordsColor: message_bubble.dangerWordsColor
          // A missed attempt shows when they tried (by the caller's clock), never when the row came.
          timestamp: message_bubble.isMissedAttempt ? message_bubble.missedAttemptFields.shownAt
                                                    : message_bubble.isAlbumHead ? model.albumTimestamp : model.timestamp
          isOwn: message_bubble.isOwn
          deliveryState: message_bubble.shownDeliveryState
          onNotDeliveredRequested: message_bubble.openNotDelivered()
        }

        // Only ever true for a received message DatabaseMain hasn't
        // actually written to beebeep.db yet (low disk space) -- see
        // ChatMessage::isTemporary()'s own doc comment. After the time
        // and never beside a tick or a "!": isTemporary is only ever true
        // on a message that isn't isOwnMessage.
        Text
        {
          textFormat: Text.PlainText
          visible: model.isTemporary
          text: qsTr( "not saved" ) // fits: two words in small print beside the time
          font.pointSize: theme.fontSizeSmall
          font.italic: themeController.drawsItalic( text, themeController.fontRevision )
          color: theme.warningTextColor
        }
      }
    }
  }

  // Reaction chips: one per distinct emoji
  // (ChatMessageListModel::ReactionsRole aggregates them in C++),
  // overlapping the bubble's bottom edge on the sender's side like
  // WhatsApp's. A count only when more than one person picked that
  // emoji; the local user's own chip gets the accent border. Tapping a
  // chip toggles the local user's own reaction with that emoji -- the
  // same Core-side toggle rule the pill uses.
  Row
  {
    id: reaction_chips
    visible: !message_bubble.isAnswerLine && message_bubble.reactionList !== undefined && message_bubble.reactionList.length > 0
    spacing: 4
    anchors.top: bubble_rect.bottom
    anchors.topMargin: -message_bubble.reactionChipOverlap
    anchors.left: message_bubble.isOwn ? undefined : bubble_rect.left
    anchors.leftMargin: 10
    anchors.right: message_bubble.isOwn ? bubble_rect.right : undefined
    anchors.rightMargin: 10
    z: 1

    Repeater
    {
      model: reaction_chips.visible ? message_bubble.reactionList : []

      delegate: Rectangle
      {
        required property var modelData

        width: chip_row.implicitWidth + 12
        height: 24
        radius: 12
        color: theme.surfaceColor
        border.color: modelData.isOwn ? theme.accentColor : theme.dividerColor
        border.width: modelData.isOwn ? 2 : 1

        Row
        {
          id: chip_row
          anchors.centerIn: parent
          spacing: 3

          PlainText
          {
            text: modelData.emoji
            font.pixelSize: 14
            anchors.verticalCenter: parent.verticalCenter
          }

          PlainText
          {
            visible: modelData.count > 1
            text: modelData.count
            font.pointSize: theme.fontSizeCaption
            font.weight: Font.DemiBold
            color: theme.textSecondaryColor // not on the bubble
            anchors.verticalCenter: parent.verticalCenter
          }
        }

        MouseArea
        {
          anchors.fill: parent
          onClicked: chatMessageListModel.toggleReaction( message_bubble.messageUuid, modelData.emoji )
        }
      }
    }
  }

  // The mouse over the row, never a finger: what shows the Reply icon below.
  HoverHandler
  {
    id: bubble_hover
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
  }

  // Reply beside the bubble while the mouse is over its row, on the side
  // toward the middle of the chat, as WhatsApp Desktop's: a grey arrow in a
  // small round chip of the bubble's colour. **A mouse convenience,
  // deliberately no Tab stop**: the keyboard and a screen reader reach the
  // menu's Reply, the same action; a finger swipes. Its name is the menu's
  // own word, in the menu's translation.
  Rectangle
  {
    id: hover_reply_chip
    objectName: "hoverReplyChip"
    width: 32
    height: 32
    radius: 16
    color: message_bubble.isOwn ? theme.bubbleOwnColor : theme.bubbleReceivedColor
    border.color: theme.bubbleBorderColor
    border.width: 1
    visible: bubble_hover.hovered && message_bubble.replyOffered && !chatMessageListModel.selectionActive && !message_bubble.isAlbumHiddenRow
    anchors.verticalCenter: bubble_rect.verticalCenter
    anchors.left: message_bubble.isOwn ? undefined : bubble_rect.right
    anchors.leftMargin: 6
    anchors.right: message_bubble.isOwn ? bubble_rect.left : undefined
    anchors.rightMargin: 6
  }

  IconButton
  {
    id: hover_reply
    objectName: "hoverReplyButton"
    name: "reply"
    subtle: true
    tabStop: false
    text: qsTranslate( "MessageActionsPopup", "Reply" )
    visible: hover_reply_chip.visible
    anchors.centerIn: hover_reply_chip
    onClicked: message_bubble.startReplyHere()
  }

  // The per-bubble selection toggle. **Always on the left, regardless of
  // isOwn** -- not in whichever gutter is empty for a given bubble (left
  // for an own message, right for a received one), which would make a
  // thumb tapping down a mixed conversation jump sides depending on who
  // sent each message. A fixed left position means every bubble's toggle
  // is reachable without moving across the screen; bubble_rect's own
  // leftMargin above shifts right to make room for a received message (an
  // own message already leaves that gutter clear, see maxBubbleWidth's
  // own 75%-of-width cap). Vertically centered on bubble_rect itself, not
  // message_bubble (whose own height includes the 8px gap to the next
  // row).
  Rectangle
  {
    id: selection_toggle
    visible: chatMessageListModel.selectionActive && !message_bubble.isAnswerLine && !message_bubble.isMissedAttempt && !message_bubble.isDefaultChatPreview
    width: 22
    height: 22
    radius: 11
    anchors.verticalCenter: bubble_rect.verticalCenter
    anchors.left: parent.left
    anchors.leftMargin: 8
    color: model.isSelected ? theme.accentColor : theme.surfaceColor
    border.color: theme.accentColor
    border.width: 2

    Icon
    {
      anchors.centerIn: parent
      visible: model.isSelected
      name: "check"
      size: 14
      color: theme.textOnAccentColor
    }

    MouseArea
    {
      anchors.fill: parent
      onClicked: chatMessageListModel.toggleMessageSelected( model.messageUuid )
    }
  }
}
