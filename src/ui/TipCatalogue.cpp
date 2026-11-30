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


#include "TipCatalogue.h"


namespace
{
// The tips, in the order they are shown: the same words as the public page of tips, which a test holds to them.
const QList<Tip> c_tips{
  Tip{ "tip-chat-read-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-read-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Find out whether your message was read" ),
      //: Tip tip-chat-read-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Long-press the message and choose **Info**. **Message info** lists every recipient with **Sent**, **Delivered** or **Read**, and the time. **Not delivered** means BeeBEEP gave up: the recipient was not reachable for 30 days on which you used BeeBEEP (half a minute in BEEP)." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-read-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Find out whether your message was read" ),
      //: Tip tip-chat-read-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Right-click the message and choose **Info**. **Message info** lists every recipient with **Sent**, **Delivered** or **Read**, and the time. **Not delivered** means BeeBEEP gave up: the recipient was not reachable for 30 days on which you used BeeBEEP (half a minute in BEEP)." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-reply-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-reply-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Answer one message in particular" ),
      //: Tip tip-chat-reply-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Long-press the message and choose **Reply**. Your answer shows the message it refers to." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-reply-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Answer one message in particular" ),
      //: Tip tip-chat-reply-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Right-click the message and choose **Reply**. Your answer shows the message it refers to." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-edit-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-edit-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Correct or take back a message you sent" ),
      //: Tip tip-chat-edit-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Long-press your message and choose **Edit** to correct it, or **More**, **Delete** and **Delete for everyone** to take it back: every copy then shows that the message was deleted. You have 15 minutes to edit and a day to delete for everyone, unless your administrator chose otherwise." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-edit-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Correct or take back a message you sent" ),
      //: Tip tip-chat-edit-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Right-click your message and choose **Edit** to correct it, or **More**, **Delete** and **Delete for everyone** to take it back: every copy then shows that the message was deleted. You have 15 minutes to edit and a day to delete for everyone, unless your administrator chose otherwise." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-delete-me-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-delete-me-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Delete a message just for you" ),
      //: Tip tip-chat-delete-me-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Long-press any message, choose **More**, then **Delete** (on one of your own, **Delete for me**). It goes from your chat only: nobody is told, and everyone else keeps their copy." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-delete-me-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Delete a message just for you" ),
      //: Tip tip-chat-delete-me-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Right-click any message, choose **More**, then **Delete** (on one of your own, **Delete for me**). It goes from your chat only: nobody is told, and everyone else keeps their copy." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-changed-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-changed-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "See when a message was changed" ),
      //: Tip tip-chat-changed-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Long-press the message and choose **Info**: it shows when the message was written and, if its sender changed it, when it was edited or deleted. The message itself always keeps its place and the time it was written." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-changed-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "See when a message was changed" ),
      //: Tip tip-chat-changed-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Right-click the message and choose **Info**: it shows when the message was written and, if its sender changed it, when it was edited or deleted. The message itself always keeps its place and the time it was written." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-forward-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-forward-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Send the same message to several chats" ),
      //: Tip tip-chat-forward-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Long-press the message, choose **Forward**, tick every chat to send it to and tap **Send**." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-forward-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Send the same message to several chats" ),
      //: Tip tip-chat-forward-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Right-click the message, choose **Forward**, tick every chat to send it to and click **Send**." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-important-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-important-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Keep a message from getting lost" ),
      //: Tip tip-chat-important-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Long-press the message and choose **Important**. To keep it at the top of the chat, choose **More**, then **Pin**." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-important-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Keep a message from getting lost" ),
      //: Tip tip-chat-important-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Right-click the message and choose **Important**. To keep it at the top of the chat, choose **More**, then **Pin**." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-preset-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-preset-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Send a ready-made text with a tap" ),
      //: Tip tip-chat-preset-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Tap the **+** beside the message field and choose **Preset messages**: a tap on one sends it, the pencil beside it puts it in the field to change it first. To keep a message of the chat as one, long-press it, choose **More**, then **Save as preset message**." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-preset-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Send a ready-made text in one click" ),
      //: Tip tip-chat-preset-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Click the **+** beside the message field and choose **Preset messages**: a click on one sends it, the pencil beside it puts it in the field to change it first. To keep a message of the chat as one, right-click it, choose **More**, then **Save as preset message**." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chats-poll-1", "Chat", {
    TipText{ TipText::Platform::All,
      //: Tip tip-chats-poll-1, its title everywhere.
      QT_TRANSLATE_NOOP( "Tips", "Settle a small question with a poll" ),
      //: Tip tip-chats-poll-1, its text everywhere. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "To settle a small question in a chat -- a time, a day -- choose **Poll** from the **+** beside the message field. Everyone picks an answer and sees the count at once; **View votes** shows who chose what." ),
      TipText::Key::None },
  } },
  Tip{ "tip-search-3", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-search-3, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Find a message in a chat" ),
      //: Tip tip-search-3, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Open the chat, tap **Chat options**, then **Search**. Type at least three letters: BeeBEEP searches the whole chat, however far back, and the arrows go from one message found to the next." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-search-3, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Find a message in a chat" ),
      //: Tip tip-search-3, its text on a computer. Words between ** are shown in bold: keep the ** around their translation. %1 is the system's Find key, e.g. Ctrl+F.
      QT_TRANSLATE_NOOP( "Tips", "Open the chat and click the magnifier at the top, or press %1. Type at least three letters: BeeBEEP searches the whole chat, however far back, and the arrows go from one message found to the next." ),
      TipText::Key::Find },
  } },
  Tip{ "tip-search-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-search-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Find a chat" ),
      //: Tip tip-search-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Pull the list of **Chats** down past its top. The search that opens finds the names of the chats: to find a message, search inside the chat." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-search-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Find a chat" ),
      //: Tip tip-search-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation. %1 is the system's Find key, e.g. Ctrl+F.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Click the magnifier at the top of **Chats**, just start typing, or press %1. The magnifier is there only when the list is longer than the screen, and it searches the names of the chats: to find a message, search inside the chat." ),
      TipText::Key::Find },
  } },
  Tip{ "tip-chat-newline-1", "Chat", {
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-newline-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Start a new line" ),
      //: Tip tip-chat-newline-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Key names as printed on a keyboard of that language.
      QT_TRANSLATE_NOOP( "Tips", "Return sends the message and Shift+Return starts a new line." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-mention-1", "Chat", {
    TipText{ TipText::Platform::All,
      //: Tip tip-chat-mention-1, its title everywhere.
      QT_TRANSLATE_NOOP( "Tips", "Mention someone in a group with @" ),
      //: Tip tip-chat-mention-1, its text everywhere. Words between ** are shown in bold: keep the ** around their translation.
      QT_TRANSLATE_NOOP( "Tips", "In a group, type @ and pick a name from the list: that person is notified even if they muted the group. @all mentions everyone in the group at once, and a reply to someone's message notifies them too." ),
      TipText::Key::None },
  } },
  Tip{ "tip-chat-mute-1", "Chat", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-chat-mute-1, its title on a phone or tablet.
      //: Keep the tone, not the metaphor.
      QT_TRANSLATE_NOOP( "Tips", "Silence a chat that talks too much" ),
      //: Tip tip-chat-mute-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Open **Chat options**, the button at the right of the header, and tap the entry with the bell: the chat's messages still count as unread and the chat still moves up the list, but no notification pops up -- except, in a group, for a message that mentions you or replies to you. **Settings** > **Notifications** turns notifications off for every chat, those too." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-chat-mute-1, its title on a computer.
      //: Keep the tone, not the metaphor.
      QT_TRANSLATE_NOOP( "Tips", "Silence a chat that talks too much" ),
      //: Tip tip-chat-mute-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Click the bell at the top of the chat to mute it: its messages still count as unread and the chat still moves up the list, but no notification pops up -- except, in a group, for a message that mentions you or replies to you. **Settings** > **Notifications** turns notifications off for every chat, those too." ),
      TipText::Key::None },
  } },
  Tip{ "tip-users-details-1", "Users", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-users-details-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "See a user's details" ),
      //: Tip tip-users-details-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Tapping a user opens your chat with them. To see their details instead, tap the **i** beside the name, or long-press the user and choose **View details**." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-users-details-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "See a user's details" ),
      //: Tip tip-users-details-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Clicking a user opens your chat with them. To see their details instead, click the **i** beside the name, or right-click the user and choose **View details**." ),
      TipText::Key::None },
  } },
  Tip{ "tip-circles-1", "Users", {
    TipText{ TipText::Platform::All,
      //: Tip tip-circles-1, its title everywhere.
      QT_TRANSLATE_NOOP( "Tips", "See only the people you work with" ),
      //: Tip tip-circles-1, its text everywhere. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "In **Settings** > **Privacy**, choose **Add a circle** and pick the circle the people you work with are in. You then see only the people who share a circle with you, and they see you. With no circle you see only the people who have none." ),
      TipText::Key::None },
  } },
  Tip{ "tip-search-2", "Users", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-search-2, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Find a user" ),
      //: Tip tip-search-2, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Pull the list of **Users** down past its top and type part of a name. The filters under the title keep only your contacts, the people online, your favorites or those you blocked." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-search-2, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Find a user" ),
      //: Tip tip-search-2, its text on a computer. Words between ** are shown in bold: keep the ** around their translation. %1 is the system's Find key, e.g. Ctrl+F.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Click the magnifier at the top of **Users**, just start typing, or press %1. The magnifier is there only when the list is longer than the screen, and the filters under the title keep only your contacts, the people online, your favorites or those you blocked." ),
      TipText::Key::Find },
  } },
  Tip{ "tip-password-1", "Network", {
    TipText{ TipText::Platform::All,
      //: Tip tip-password-1, its title everywhere.
      QT_TRANSLATE_NOOP( "Tips", "A strong network password" ),
      //: Tip tip-password-1, its text everywhere. Words between ** are shown in bold: keep the ** around their translation.
      QT_TRANSLATE_NOOP( "Tips", "Six ordinary words with spaces between them make a strong network password, and they are easy to type on every device. A word with a year at the end is guessed in hours." ),
      TipText::Key::None },
  } },
  Tip{ "tip-tabs-root-1", "Tabs", {
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-tabs-root-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Go back to the start of a tab" ),
      //: Tip tip-tabs-root-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      QT_TRANSLATE_NOOP( "Tips", "Each tab remembers where you left it, so you find the same screen when you come back. Tap the tab you are already on to go back to its list." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-tabs-root-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Go back to the start of a tab" ),
      //: Tip tip-tabs-root-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      QT_TRANSLATE_NOOP( "Tips", "Each tab remembers where you left it, so you find the same screen when you come back. Click the tab you are already on to go back to its list." ),
      TipText::Key::None },
  } },
  Tip{ "tip-window-hide-1", "Computer", {
    TipText{ TipText::Platform::MacOs,
      //: Tip tip-window-hide-1, its title on a Mac.
      //: Keep the tone, not the metaphor.
      QT_TRANSLATE_NOOP( "Tips", "Hide BeeBEEP in a moment" ),
      //: Tip tip-window-hide-1, its text on a Mac. Words between ** are shown in bold: keep the ** around their translation. %1 is the key that hides BeeBEEP, e.g. Ctrl+M.
      QT_TRANSLATE_NOOP( "Tips", "Press %1: BeeBEEP hides at once, and its icon in the Dock brings it back." ),
      TipText::Key::Hide },
    TipText{ TipText::Platform::WindowsLinux,
      //: Tip tip-window-hide-1, its title on Windows and Linux.
      //: Keep the tone, not the metaphor.
      QT_TRANSLATE_NOOP( "Tips", "Hide BeeBEEP in a moment" ),
      //: Tip tip-window-hide-1, its text on Windows and Linux. Words between ** are shown in bold: keep the ** around their translation. %1 is the key that hides BeeBEEP, e.g. Ctrl+M.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Turn on BeeBEEP's own shortcuts in **Settings** > **General** > **Keyboard shortcuts**, then press %1. BeeBEEP hides at once, and its icon in the system tray brings it back. You can choose another key on the same screen." ),
      TipText::Key::Hide },
  } },
  Tip{ "tip-screen-share-1", "Computer", {
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-screen-share-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Show your screen to someone" ),
      //: Tip tip-screen-share-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "In your private chat with a contact, open **Chat options**, choose **Screen sharing** and then **Share**: they see your whole screen, notifications included, until you press **Stop sharing** on the bar at the top of BeeBEEP." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-screen-share-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Show your screen to someone" ),
      //: Tip tip-screen-share-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "When a contact shares their screen with you, tap **View** on the card in the chat to watch it." ),
      TipText::Key::None },
  } },
  Tip{ "tip-file-drop-1", "Computer", {
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-file-drop-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Send a file by dropping it" ),
      //: Tip tip-file-drop-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      QT_TRANSLATE_NOOP( "Tips", "Drop a file onto the open chat to send it to everyone in that chat, or onto a chat in the list to send it without opening the chat." ),
      TipText::Key::None },
  } },
  Tip{ "tip-code-1", "Computer", {
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-code-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Send source code as it is" ),
      //: Tip tip-code-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "To pass someone a function, a configuration or a log, click **+** beside the message field and choose **Send code**: paste it, name its language if you like, and **Send**. It arrives as you wrote it, in a fixed-width font, with **Copy** to take all of it and **Open** to read it whole. A long code can go as a file instead." ),
      TipText::Key::None },
  } },
  Tip{ "tip-console-settings-1", "Computer", {
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-console-settings-1, its title on a computer.
      //: Keep the tone, not the metaphor.
      QT_TRANSLATE_NOOP( "Tips", "Let a program of yours drive BeeBEEP" ),
      //: Tip tip-console-settings-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "In **Settings** > **Automation**, choose what a program may do and switch the console on, then give your program the address and the password shown there. Both are new each time, and the console is off again when BeeBEEP starts; while a program is connected, a strip at the top of the window says so." ),
      TipText::Key::None },
  } },
  Tip{ "tip-plugins-invite-1", "Tools and Mini Apps", {
    TipText{ TipText::Platform::Desktop,
      //: Tip tip-plugins-invite-1, its title on a computer.
      QT_TRANSLATE_NOOP( "Tips", "Use a Mini App or a tool with someone" ),
      //: Tip tip-plugins-invite-1, its text on a computer. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Open your chat with them and click the ball at the top: **Mini Apps** and **Tools** list what you both have. The invitation arrives as a card in their chat, and the Mini App opens by itself once everybody has accepted. The ball is there only when you have something to offer." ),
      TipText::Key::None },
    TipText{ TipText::Platform::Mobile,
      //: Tip tip-plugins-invite-1, its title on a phone or tablet.
      QT_TRANSLATE_NOOP( "Tips", "Use a Mini App or a tool with someone" ),
      //: Tip tip-plugins-invite-1, its text on a phone or tablet. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "Open your chat with them and tap **Chat options**: **Mini Apps** and **Tools** list what you both have. The invitation arrives as a card in their chat, and the Mini App opens by itself once everybody has accepted." ),
      TipText::Key::None },
  } },
  Tip{ "tip-plugins-resume-1", "Tools and Mini Apps", {
    TipText{ TipText::Platform::All,
      //: Tip tip-plugins-resume-1, its title everywhere.
      QT_TRANSLATE_NOOP( "Tips", "Go back to a Mini App you left" ),
      //: Tip tip-plugins-resume-1, its text everywhere. Words between ** are shown in bold: keep the ** around their translation.
      //: Each **bold** word is a button, tab or setting: use exactly its translation.
      QT_TRANSLATE_NOOP( "Tips", "The **Apps** tab lists every Mini App you have open, under **In progress**. Choose **Resume** on a paused one to pick it up again." ),
      TipText::Key::None },
  } },
};
} // anonymous namespace

const QList<Tip>& TipCatalogue::all()
{
  return c_tips;
}

TipText::Platform TipCatalogue::thisPlatform() noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return TipText::Platform::Mobile;
#elif defined( Q_OS_MACOS )
  return TipText::Platform::MacOs;
#else
  return TipText::Platform::WindowsLinux;
#endif
}

const TipText* TipCatalogue::textFor( const Tip& tip, TipText::Platform platform ) noexcept
{
  // The finest text that reaches this platform: its own, else its kind of device's, else everyone's.
  const bool mobile = platform == TipText::Platform::Mobile;
  const TipText* p_best = nullptr;
  int best_rank = 0;
  for( const TipText& text : tip.texts )
  {
    int rank = 0;
    if( text.platform == platform )
      rank = 3;
    else if( text.platform == ( mobile ? TipText::Platform::Mobile : TipText::Platform::Desktop ) )
      rank = 2;
    else if( text.platform == TipText::Platform::All )
      rank = 1;
    if( rank > best_rank )
    {
      best_rank = rank;
      p_best = &text;
    }
  }
  return p_best;
}

QStringList TipCatalogue::idsFor( TipText::Platform platform )
{
  QStringList ids;
  for( const Tip& tip : c_tips )
  {
    if( textFor( tip, platform ) != nullptr )
      ids.append( QLatin1String( tip.id ) );
  }
  return ids;
}

const Tip* TipCatalogue::find( const QString& tip_id ) noexcept
{
  for( const Tip& tip : c_tips )
  {
    if( tip_id == QLatin1String( tip.id ) )
      return &tip;
  }
  return nullptr;
}
