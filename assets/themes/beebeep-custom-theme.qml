//////////////////////////////////////////////////////////////////////
//
// BeeBEEP -- custom theme template
//
// This file is BeeBEEP's whole visual style, in one place: every color,
// size and radius the app draws with, in BOTH the light and the dark
// theme. Change a value below, save the file, rebuild BeeBEEP ("ninja
// beebeep" from the build folder), relaunch it -- that's it. Nobody
// needs to touch C++ or any other .qml file for a color/size change to
// show up: on desktop the app reads this exact file from disk next to
// its own executable every time it starts (a copy of it is also compiled
// into the program as the fallback, and as the only copy on Android/iOS).
//
// Light and dark: every color is written as
//
//     property color surfaceColor: dark ? "#171D23" : "#FFFFFF"
//                                          ^dark      ^light
//
// The "dark" flag itself is never edited here -- the app flips it at
// runtime from the Settings screen's Appearance choice (System / Light /
// Dark), and every color re-evaluates on the spot. To restyle the dark
// theme, edit the first value; to restyle the light theme, the second.
//
// Rules for editing safely:
//   - Keep every line's shape ("property <type> <name>: <value>") --
//     only the values after the colon are yours to change.
//   - Colors are either a name Qt understands ("white", "gray", ...) or
//     a hex string "#RRGGBB" (or "#AARRGGBB" with an alpha/transparency
//     channel first, e.g. "#8814213A").
//   - Radii and sizes (the Shape and Sizes sections) are in pixels. Font
//     sizes (the Typography section) are in POINTS relative to the
//     system's own default text size -- see that section's own comment.
//   - Don't add or remove a property, and don't rename one -- the app
//     looks each one up by its exact name below. Removing one just makes
//     that one element fall back to whatever QtQuick would otherwise
//     use, not a crash, but adding a brand-new one does nothing at all
//     until a developer wires that name into the app's own .qml files.
//   - Don't delete the "import QtQuick" line, the outer "QtObject { }"
//     wrapper, or the "dark" property -- everything you touch stays
//     inside it.
//   - "platform", "windowClass" and "reducedMotion", next to "dark", are
//     set by the app too: a size may read them (48 on Android, 44
//     elsewhere; a larger margin on a tablet's width), never assign them.
//
// Each property below is commented with the exact screen/component it
// controls, not just a generic description -- if you're not sure what
// something looks like, that comment tells you where to find it.
//
//////////////////////////////////////////////////////////////////////

import QtQuick

QtObject
{
  /** Which of the two palettes is in effect. Set by the app at runtime, never edited here. */
  property bool dark: false

  /** The platform BeeBEEP runs on: "android", "ios", "macos", "windows" or "linux". Set by the app, never edited here; a size below may follow it, e.g. platform === "android" ? 48 : 44. */
  property string platform: ""

  /** The main window's size class by its width: 0 compact (under 600), 1 medium (600-839), 2 expanded (840-1199), 3 large (from 1200). Set by the app as the window is resized, never edited here; a tablet's size reads it, never the platform. */
  property int windowClass: 0

  /** True when the system asks for reduced motion (an accessibility setting): every animation reads it, a cross-fade at most or none. Set by the app, never edited here. */
  property bool reducedMotion: false

  //////////////////////////////////////////////////////////////////
  // Surface -- the app's own background layers
  //////////////////////////////////////////////////////////////////

  /** Main window background -- set once on Main.qml's own Window, shows through behind every screen since none of them paint their own background on top of it; also the ground behind Settings' cards and the search field's own fill. */
  property color backgroundColor: dark ? "#0F1418" : "#F4F6F8"

  /** A list or card sitting on top of backgroundColor -- the chat/contact list rows, Settings cards, popups. */
  property color surfaceColor: dark ? "#171D23" : "#FFFFFF"

  /** The app's chrome -- every screen header, the bottom tab bar and the wide-window side rail (Shell.qml), the message composer bar. */
  property color headerColor: dark ? "#1C242B" : "#FFFFFF"

  /** ConversationScreen.qml's message list background -- slightly tinted so a received (surface-colored) bubble stands out on it. */
  property color chatBackgroundColor: dark ? "#0F1418" : "#EDF1F4"

  /** Thin separator lines -- between list rows, under header bars. */
  property color dividerColor: dark ? "#2A343D" : "#E3E7EB"

  /** What stands above everything else -- a dialog, a message's menu: in the dark theme lighter than any bubble or card, so it reads as raised above them. */
  property color dialogColor: dark ? "#2B353E" : "#FFFFFF"

  /** The edge of dialogColor's dialogs and menus. */
  property color dialogBorderColor: dark ? "#3A4651" : "#E3E7EB"

  /** The veil a modal dialog lays over the rest of the window: the white card must stand out of a near-white page (a third, Material's scrim); in the dark theme stronger, or it would not show on a near-black ground. */
  property color modalDimColor: dark ? "#80000000" : "#52000000"

  //////////////////////////////////////////////////////////////////
  // Text
  //////////////////////////////////////////////////////////////////

  /** Ordinary readable text -- names, message bodies, titles, header icons. */
  property color textPrimaryColor: dark ? "#E8EDF1" : "#14202B"

  /** Secondary/muted text -- timestamps, captions, delivery status, list previews, placeholder text. */
  property color textSecondaryColor: dark ? "#98A6B3" : "#5C6B78"

  /** Text that reads as inactive/unavailable -- a disabled control's label, an unselected radio's ring. */
  property color textDisabledColor: dark ? "#5F6E7B" : "#9AA6B1"

  //////////////////////////////////////////////////////////////////
  // Brand -- one accent (the bee blue), one signature (honey)
  //////////////////////////////////////////////////////////////////

  /** BeeBEEP's own brand blue -- the "+" button, links, the selected tab, the unread-jump chip's arrow, read ticks. Lighter in the dark theme on purpose: the light-theme value disappears on a dark ground. */
  property color accentColor: dark ? "#4FC3F7" : "#026DAD"

  /** The accent while pressed/hovered. */
  property color accentStrongColor: dark ? "#81D4FA" : "#01579B"

  /** A soft accent-tinted fill -- the selected tab's pill, a selected filter pill, the icon tile in a Settings row, the file card inside a message bubble, info banners. */
  property color accentSoftColor: dark ? "#123B52" : "#E3F2FB"

  /** Text and icons drawn on top of accentColor (the send button's arrow). Named "textOn...", never "on...": a QML property whose name starts with "on" + a capital letter is parsed as a signal handler, and a literal value there fails the whole file ("Cannot assign a value to a signal"). */
  property color textOnAccentColor: dark ? "#0F1418" : "#FFFFFF"

  /** The bee's honey -- BeeBEEP's signature color. Used sparingly and only where listed: the "end-to-end encrypted" chip in a chat, the activity dot on the file-transfers icon, the "important" star, an unplayed voice note's mic badge, the border of the search's current match. Never for text, never for a primary button. */
  property color honeyColor: dark ? "#FFC93C" : "#F5B301"

  /** A soft honey fill -- the "end-to-end encrypted" chip, the pinned-message bar. */
  property color honeySoftColor: dark ? "#3A2E0F" : "#FFF4D6"

  /** Text and icons drawn on top of honeySoftColor. */
  property color textOnHoneyColor: dark ? "#FFE9A8" : "#3A2A00"

  //////////////////////////////////////////////////////////////////
  // Networks -- the network question's hexagons, one colour per page
  //////////////////////////////////////////////////////////////////

  /** The first network asked: the page's hexagon, its soft fill and the icon in it derived from this; its hexagon in the counter, filled once answered. Honey. */
  property color networkFirstColor: dark ? "#FFC93C" : "#F5B301"

  /** The second network asked, the same way -- the bee blue. */
  property color networkSecondColor: dark ? "#4FC3F7" : "#0277BD"

  /** The third network asked, the same way -- a violet; the fourth takes the first colour again. */
  property color networkThirdColor: dark ? "#B39DDB" : "#7E57C2"

  //////////////////////////////////////////////////////////////////
  // Message bubble -- ConversationScreen.qml's message list, MessageBubble.qml
  //////////////////////////////////////////////////////////////////

  /** Fill color of a bubble for a message you sent yourself -- the tinted one, like every mainstream messenger. No border. */
  property color bubbleOwnColor: dark ? "#1D4B66" : "#D7ECFA"

  /** Fill color of a bubble for a message someone else sent you -- neutral surface on the tinted chat background. */
  property color bubbleReceivedColor: dark ? "#232C34" : "#FFFFFF"

  /** Thin border color around a received bubble (own bubbles have none). */
  property color bubbleBorderColor: dark ? "#2A343D" : "#E3E7EB"

  /** The fill behind a word the search inside a chat found, in a bubble's text -- readable under textPrimaryColor in both themes, and apart from both bubbles' fills. */
  property color searchMatchColor: dark ? "#7A5C00" : "#FFD54F"

  //////////////////////////////////////////////////////////////////
  // Voice note bubble -- MessageBubble.qml's player, VoiceWaveform.qml
  //////////////////////////////////////////////////////////////////

  /** The waveform bars already played, and the playhead dot on them -- the accent. */
  property color voiceWaveformPlayedColor: dark ? "#4FC3F7" : "#026DAE"

  /** The waveform bars not played yet -- a muted blue-grey readable on both bubble colors. */
  property color voiceWaveformUnplayedColor: dark ? "#5E7282" : "#9DB2C2"

  /** The mic badge on the sender's avatar while a received voice note is still unplayed -- honey, "new". */
  property color voiceBadgeUnplayedColor: dark ? "#FFC93C" : "#F5B301"

  /** The mic glyph on voiceBadgeUnplayedColor. */
  property color voiceBadgeUnplayedIconColor: dark ? "#3A2A00" : "#3A2A00"

  /** The mic badge once a received voice note has been played, and always on your own notes -- neutral. */
  property color voiceBadgePlayedColor: dark ? "#2A343D" : "#E3E7EB"

  /** The mic glyph on voiceBadgePlayedColor. */
  property color voiceBadgePlayedIconColor: dark ? "#9AA7B2" : "#5F6B76"

  //////////////////////////////////////////////////////////////////
  // Status colors -- file transfer state, message flags
  //////////////////////////////////////////////////////////////////

  /** A completed/successful state -- MessageBubble.qml's "transfer completed" label. */
  property color successColor: dark ? "#4CC276" : "#2E9E5B"

  /** successColor where it is words: at least 4.5:1 on the page and on a card, which the fill's light value is not. */
  property color successTextColor: dark ? "#5FC985" : "#237745"

  /** A warning/in-progress state -- MessageBubble.qml's pending-transfer labels. */
  property color warningColor: dark ? "#F2A93B" : "#E08A00"

  /** warningColor where it is words: at least 4.5:1 on the page and on a card, which the fill's light value is not. */
  property color warningTextColor: dark ? "#F2A93B" : "#965C00"

  /** A glyph drawn on warningColor -- the contact mark of someone Away: dark in both themes, where white would not read on the light fill. */
  property color textOnWarningColor: dark ? "#0F1418" : "#14202B"

  /** A failed/error state -- MessageBubble.qml's "transfer failed" label, Shell.qml's offline banner. */
  property color dangerColor: dark ? "#EF6B6B" : "#BE3939"

  /** The star "marked as important" glyph in a bubble's own footer -- honey. */
  property color importantColor: dark ? "#FFC93C" : "#F5B301"

  //////////////////////////////////////////////////////////////////
  // Badges and presence
  //////////////////////////////////////////////////////////////////

  /** The unread-count pill on a chat row (ChatListDelegate.qml), on the Chats tab (Shell.qml) and on the unread-jump chip (ConversationScreen.qml). The full brand blue in BOTH themes -- not the lighter dark-theme accent -- so the number inside can stay white: a near-black number on light blue was unreadable. */
  property color unreadBadgeColor: "#0277BD"

  /** The number drawn inside unreadBadgeColor -- always white, see above. */
  property color textOnUnreadBadgeColor: "#FFFFFF"

  /** The small dot next to a contact's name when they're online (ContactDelegate.qml, ContactDetailScreen.qml), and the ground of the Users tab's count (Shell.qml). */
  property color onlineStatusColor: dark ? "#4CC276" : "#2E9E5B"

  /** onlineStatusColor where it is words: at least 4.5:1 on the page and on a card, which the dot's light value is not. */
  property color onlineTextColor: dark ? "#4CC276" : "#237745"

  /** The number drawn inside onlineStatusColor on the Users tab. Near-black in BOTH themes: white on either green stays under the 4.5:1 a small number needs. */
  property color textOnOnlineBadgeColor: "#06140B"

  /** The small dot next to a contact's name when they're offline (ContactDelegate.qml); also an unchecked Switch's track. */
  property color offlineStatusColor: dark ? "#4A5866" : "#C3CCD4"

  /** The dot of a contact still online whose links stopped answering, beside the "Not responding" line (ContactDelegate.qml). Grey, never a warning colour: nothing the user must act on. */
  property color notRespondingStatusColor: dark ? "#7C8A97" : "#8E99A4"

  //////////////////////////////////////////////////////////////////
  // Input -- the message composer and search fields
  //////////////////////////////////////////////////////////////////

  /** Fill of the message composer pill and of a text field. */
  property color inputFieldColor: dark ? "#232C34" : "#FFFFFF"

  /** Border of the same. */
  property color inputBorderColor: dark ? "#2A343D" : "#D5DCE2"

  //////////////////////////////////////////////////////////////////
  // Tab bar and side rail (Shell.qml)
  //////////////////////////////////////////////////////////////////

  /** Icon and label of the selected tab -- the accent. */
  property color tabActiveColor: dark ? "#4FC3F7" : "#0277BD"

  /** Icon and label of every other tab. */
  property color tabInactiveColor: dark ? "#8A98A5" : "#6B7A87"

  //////////////////////////////////////////////////////////////////
  // Avatar/color swatch -- GroupDetailScreen.qml, ColorSelectorScreen.qml's
  // own picker grid
  //////////////////////////////////////////////////////////////////

  /** Thin border around an avatar circle or a color swatch. */
  property color colorSwatchBorderColor: dark ? "#30FFFFFF" : "#40000000"

  //////////////////////////////////////////////////////////////////
  // Banners -- ConversationScreen.qml's own full-width action/status bars
  //////////////////////////////////////////////////////////////////

  /** Background of an info/action banner -- "Mark all as read", the "N message(s) copied" confirmation, the multi-select bottom bar, the reply banner, ChatsScreen.qml's file-transfers banner. */
  property color infoBannerColor: dark ? "#123B52" : "#E3F2FB"

  /** Border of the same info/action banners. */
  property color infoBannerBorderColor: dark ? "#1B4A63" : "#CFE4F5"

  /** Background of the pinned-message bar -- honey. */
  property color pinnedBannerColor: dark ? "#3A2E0F" : "#FFF4D6"

  /** Border of the pinned-message bar. */
  property color pinnedBannerBorderColor: dark ? "#4A3C14" : "#F0E0B0"

  /** Background of the security-key warning bar at the top of a private chat -- shown when a contact's end-to-end security key changed. */
  property color warningBannerColor: dark ? "#3A2A0F" : "#FFF3E0"

  /** Border of the same security-key warning bar. */
  property color warningBannerBorderColor: dark ? "#6B4E1A" : "#FFCC80"

  /** Background of a critical notice -- worse than a warning, it stays until its cause ends ("Your profile is open on another device"). */
  property color criticalBannerColor: dark ? "#4A1C1C" : "#FDECEC"

  /** A critical notice's icon and its buttons' words and outlines: 5.4:1 on its ground, 4.8:1 on a pressed button's tint, in both themes -- dangerColor is not, pressed. */
  property color criticalTextColor: dark ? "#F28080" : "#B03434"

  /** Border of a critical notice: 3:1 at least against the page, in both themes. */
  property color criticalBannerBorderColor: dark ? "#B84444" : "#D9534F"

  //////////////////////////////////////////////////////////////////
  // Splash (SplashScreen.qml) -- one design for both themes, deliberately:
  // it is the brand's moment, not another screen to theme.
  //////////////////////////////////////////////////////////////////

  /** Top of the splash's navy gradient. */
  property color splashTopColor: "#0B2A3F"

  /** Bottom of the splash's navy gradient. */
  property color splashBottomColor: "#071A28"

  /** The wordmark and any primary text on the splash, including the author's name under "Developed by". */
  property color splashTextColor: "#FFFFFF"

  /** The tagline, the encryption note, the word "Version" and the "Developed by" line on the splash; faded, the outline of a loading cell not filled yet. */
  property color splashMutedTextColor: "#9FB6C6"

  /** The splash's own honey: "BEEP" in the name, the border of the bee's cell, the lit cells of the honeycomb, the loading cells and the version number. */
  property color splashHoneyColor: "#FFC93C"

  /** The thin walls of the honeycomb drawn over the splash's ground. */
  property color splashCombColor: "#1C4A66"

  /** The inside of the large cell the bee sits in. */
  property color splashCellColor: "#0F3852"

  //////////////////////////////////////////////////////////////////
  // Typography -- font sizes, in POINTS, relative to the system's own
  // default text size, not fixed pixel values. This is deliberate: a
  // fixed pixel size would stay the same size forever regardless of the
  // device or the user's own OS-level text-size preference (e.g. iOS's
  // "Larger Text" accessibility setting, Android's own font scale). Qt's
  // font.pointSize (not font.pixelSize) is the one that actually follows
  // that preference on platforms that support it -- everything below is
  // baseFontPointSize plus or minus a small delta, so the whole app
  // scales together if the system default changes, instead of some text
  // scaling and some staying fixed.
  //////////////////////////////////////////////////////////////////

  /** The system's own default text size, in points. Every font size below is relative to this -- don't reference it directly from a .qml file, use one of the named sizes below instead (or plain Text/Label with no font override at all, which already inherits this for free). */
  readonly property real baseFontPointSize: systemFontPointSize

  /** The system's text size, in points. Set by the app, never edited here: again whenever the system's size changes while BeeBEEP runs (Qt.application.font is read only once). */
  property real systemFontPointSize: Qt.application.font.pointSize

  /** Small print -- captions, delivery/status labels, tab labels. Used via font.pointSize, never font.pixelSize. */
  property real fontSizeCaption: baseFontPointSize - 1

  /** The smallest print -- a message's time and the words beside it, a voice note's duration: 4 points under the system's size, as Apple's footnote is under its body, never under 11 points nor over fontSizeCaption. */
  property real fontSizeSmall: Math.min( fontSizeCaption, Math.max( 11, baseFontPointSize - 4 ) )

  /** Ordinary body text -- message text, list row titles. Equal to the system default; most Text/Label items get this for free without needing to reference it at all. */
  property real fontSizeBody: baseFontPointSize

  /** A tab screen's own big bold title -- "Chats", "Users", "Settings", "You". */
  property real fontSizeTitle: baseFontPointSize + 9

  //////////////////////////////////////////////////////////////////
  // Shape -- corner radii and outlines, in pixels
  //////////////////////////////////////////////////////////////////

  /** Corner radius of a message bubble (the corner nearest the sender is drawn sharper by MessageBubble.qml itself). */
  property real bubbleRadius: 16

  /** Corner radius of a card -- a Settings section's card, the message input box. */
  property real cardRadius: 14

  /** Corner radius of a chip -- a filter pill, the date chip in a chat, the "end-to-end encrypted" chip, the multi-select circle. */
  property real chipRadius: 10

  /** Corner radius of the small tinted square behind a Settings row's icon. */
  property real iconTileRadius: 9

  /** Corner radius of every button with a word -- outlined, filled or danger, small or wide. */
  property real buttonRadius: 8

  /** Width of a button's outline; the keyboard's focus draws it twice as wide. */
  property real buttonBorderWidth: 1

  //////////////////////////////////////////////////////////////////
  // Sizes -- in pixels
  //////////////////////////////////////////////////////////////////

  /** Minimum width/height of anything tappable -- header icon buttons, the send button: Material's 48 on Android, Apple's 44 elsewhere (the desktops keep 44 too, above their own guidelines). */
  property int touchTargetSize: platform === "android" ? 48 : 44

  /** The least distance between a popup that follows a control -- an icon button's word -- and the window's edge. */
  property int popupEdgeMargin: 12

  /** Avatar diameter on a chat/contact list row. */
  property int avatarListSize: 48

  /** Avatar diameter in a conversation's header. */
  property int avatarHeaderSize: 40

  /** Avatar diameter on the "You" screen. */
  property int avatarProfileSize: 104

  /** Header/toolbar icon glyph size. */
  property int iconSize: 24

  /** Tab bar / side rail icon glyph size: Material's 24 on Android. */
  property int tabIconSize: platform === "android" ? 24 : 26

  /** The bottom tab bar's least height above the system's own bar: Material's 64 on Android, the bar's own height of its icons and words elsewhere. A larger text makes it taller, never cut. */
  property int tabBarHeight: platform === "android" ? 64 : 55

  /** A screen's side margin, from the window's edge to its rows' text: Material's 16 on a phone, 24 from a medium window (a tablet, a computer) up. */
  property int pageMargin: windowClass >= 1 ? 24 : 16
}
