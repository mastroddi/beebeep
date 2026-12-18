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

#ifndef MM_THEMECONTROLLER_H
#define MM_THEMECONTROLLER_H

#include <QColor>
#include <QDir>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

class QQmlApplicationEngine;
class QSettings;
class QUrl;
class SystemColorSchemeInterface;
class QWindow;

/**
 * @class ThemeController
 * @brief Loads the theme file, publishes it as QML's "theme" context property and drives its light/dark flag.
 *
 * A thin QObject taking a QQmlApplicationEngine& it does not own
 * (constructed once in src/app/Main.cpp, the sole composition root).
 * **Deliberately not shaped like a Controller wrapping Core&**, the same
 * explicit exception image providers already are: this class's whole job
 * is engine/QML integration plus one persisted preference, not domain
 * logic.
 *
 * **Two copies of the same theme file, disk first, compiled-in second**:
 * `assets/themes/beebeep-custom-theme.qml` is mirrored next to the built
 * executable by CMakeLists.txt so a graphic developer can edit it and
 * relaunch without touching C++; the very same file is also compiled into
 * the binary as `qrc:/themes/beebeep-custom-theme.qml`, which is what a
 * packaged Android/iOS build (no editable folder next to the binary) and a
 * desktop run whose disk copy is missing or broken end up using. A broken
 * disk copy is a warning; a missing one is only a debug line, since that
 * is the normal mobile case.
 *
 * **Light/dark is one boolean on the theme object, not two theme files**:
 * the theme's every color is written as `dark ? x : y` (see the file's own
 * header), so flipping its `dark` property re-evaluates every binding in
 * the app live, with no reload and no per-token signal plumbing. This
 * class owns the decision of what `dark` is: the persisted ThemeMode
 * preference (System / Light / Dark, `Appearance/Theme` in beebeep6.ini)
 * and, for System, the OS's own color scheme read through a
 * SystemColorSchemeInterface (StyleHintsColorScheme in the real app),
 * followed live through its colorSchemeChanged(). The mode is also told
 * to the platform (requestColorScheme(): Light or Dark pinned, Unknown for
 * System), since a platform style may draw from Qt's scheme instead of
 * the palette.
 *
 * **Two more inputs the theme reads, never edits: `platform` and
 * `windowClass`**, set on the theme object as `dark` is. `platform` is
 * this build's word ("android", "ios", "macos", "windows", "linux") so a
 * size may follow its platform's guideline; `windowClass` is the main
 * window's width class (WindowClass, Material 3's breakpoints) so a
 * tablet's sizes come from its width, never from its OS: an iPad and an
 * Android tablet of one width lay out alike, and a desktop window a
 * person narrows behaves as one. **Deliberately followed here, from the
 * window watched, not bound in Main.qml**: the rule then has a test that
 * resizes a real window.
 */
class ThemeController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QString themeMode READ themeModeName WRITE setThemeModeName NOTIFY themeModeChanged )
  Q_PROPERTY( bool dark READ isDark NOTIFY darkChanged )
  /** @brief How large BeeBEEP writes beside the system's own text size, by name: "Small", "Default", "Large", "Larger", "Largest". */
  Q_PROPERTY( QString textSize READ textSizeName WRITE setTextSizeName NOTIFY textSizeChanged )
  /** @brief The system's own fixed-pitch font family, for a value a person copies by eye (ValueField.qml). */
  Q_PROPERTY( QString fixedFontFamily READ fixedFontFamily CONSTANT )
  /** @brief Grows by one at each change of the application's font: what a drawsItalic() binding passes, so it is asked again. */
  Q_PROPERTY( int fontRevision READ fontRevision NOTIFY fontRevisionChanged )

public:
  /**
   * @brief The user's theme preference. Persisted by name (themeModeToString()), so explicit values and append-only ordering matter.
   */
  enum class ThemeMode : quint8
  {
    System = 0,      /**< Follow the OS's own light/dark setting (the default). */
    Light = 1,
    Dark = 2,
    NumThemeModes    /**< Sentinel one past the last real mode -- range check only, never stored. */
  };
  Q_ENUM( ThemeMode )

  /**
   * @brief How large BeeBEEP writes, a step over the system's own text size. Persisted by name (textSizeToString()), so explicit values and append-only ordering matter.
   */
  enum class TextSize : quint8
  {
    Small = 0,       /**< 0.9 times the system's size. */
    Default = 1,     /**< The system's size. */
    Large = 2,       /**< 1.15 times. */
    Larger = 3,      /**< 1.3 times. */
    Largest = 4,     /**< 1.5 times. */
    NumTextSizes     /**< Sentinel one past the last real step -- range check only, never stored. */
  };
  Q_ENUM( TextSize )

  /**
   * @brief A window's size class by its width in device-independent pixels: Material 3's breakpoints, for every platform.
   *
   * Runtime only, never stored nor on the wire; the values are what the
   * theme file compares windowClass with, so they stay as written.
   * Material's extra-large class (from 1600) is Large here: no size
   * differs above 1200.
   */
  enum class WindowClass : quint8
  {
    Compact = 0,     /**< Under 600: a phone, upright or turned. */
    Medium = 1,      /**< 600 to 839: a small tablet upright, a foldable opened. */
    Expanded = 2,    /**< 840 to 1199: a tablet turned, a narrow desktop window. */
    Large = 3        /**< From 1200: a large tablet turned, a desktop window. */
  };
  Q_ENUM( WindowClass )

  /**
   * @brief Reads the persisted ThemeMode, tells it to the platform and starts following the OS scheme; nothing is loaded until publishTo().
   *
   * **Deliberately two steps, construct then publishTo( engine )**: this
   * controller is a QML context property, so like every other controller
   * in Main.cpp it must be declared *before* the QQmlApplicationEngine
   * (C++ destroys in reverse order -- declared after it, it would be
   * destroyed first, and the scene graph tearing down afterwards would
   * still re-evaluate `themeController.themeMode` bindings against a
   * dead object: "TypeError: Cannot read property 'themeMode' of null"
   * on quit, caught on a real run). But loading the theme needs the
   * engine, which is only constructed later -- hence the split.
   * @param themes_dir Where a disk copy of the theme is looked for before the compiled-in one.
   * @param settings This installation's own settings store, for the persisted ThemeMode preference; must outlive this controller.
   * @param system_color_scheme The OS's own light/dark setting, followed while themeMode() is System; must outlive this controller.
   * @param parent Owner; null for a parentless object.
   */
  explicit ThemeController( const QDir& themes_dir, QSettings& settings, SystemColorSchemeInterface& system_color_scheme, QObject* parent = nullptr );

  /** The system's text size, in points; 0 or less when it cannot be told. */
  using SystemPointSizeFunction = std::function<qreal()>;

  /**
   * @brief Where the system's text size is read: by default the platform's own font, QFontDatabase::systemFont( GeneralFont ).
   *
   * **Deliberately a source this controller never writes**: the
   * application's font is the theme's body size (followSystemFont()), so
   * reading the system's size back from it would add a theme's delta to
   * itself at every change. Android hands its own (AndroidFontScale:
   * Qt's is frozen there); a test hands a fixed one. Set before publishTo().
   */
  void setSystemPointSizeSource( SystemPointSizeFunction source );

  /**
   * @brief The administrator's step (`beebeep.rc`, `[Appearance] TextSize`), by name: the one in effect while the person has not chosen.
   *
   * **A default, never a lock**: the person's own choice, once made, wins
   * at every start. nullopt, or a name textSizeFromString() does not know,
   * leaves Default. Set before publishTo().
   */
  void setTextSizeDefault( const std::optional<QString>& name );

  /**
   * @brief Reads the system's text size again and makes the theme's body size the application's font.
   *
   * The one writer of the application's font: its point size is the theme's
   * fontSizeBody, so every text that sets no size of its own -- a message,
   * a list row's title, a plain Text or TextEdit, a control through the
   * Quick style (followApplicationFontInQuickStyle()) -- takes the theme's
   * body. Called on the application's ThemeChange, and by Android when its
   * font scale may have changed.
   *
   * **The person's step (textSize()) is counted here alone**, between the
   * system's size and the theme's: every size of the theme and the
   * application's font come from the product, whoever told the system's.
   */
  void followSystemFont();

  /**
   * @brief The disk copy loads only when it and every folder from root down to it are this user's and nobody else can write them (PrivateFolder::isOnlyOurs()); empty, the default, checks nothing.
   *
   * **Deliberately set where the themes folder is in the data folder**
   * (macOS): a theme is QML, run with every controller in reach, so a file
   * someone else of the computer could have written is never loaded. Beside
   * the executable the installation's own folder needs no check. Call before
   * publishTo().
   */
  void setOnlyOursRoot( const QString& root );

  /**
   * @brief Loads the theme (disk copy in themes_dir first, compiled-in copy as fallback), publishes it as engine's "theme" context property and applies the current ThemeMode.
   *
   * Call once, right after the engine exists and before it loads any
   * QML. engine must outlive this controller's use of it.
   */
  void publishTo( QQmlApplicationEngine& engine );

  /** @brief The loaded theme QtObject (owned by the engine, see the constructor), or nullptr if neither copy could be loaded. */
  [[nodiscard]] QObject* themeObject() const noexcept;

  /** @brief True when the disk copy in themes_dir is the one in effect, false when the compiled-in fallback is. */
  [[nodiscard]] bool isThemeLoadedFromDisk() const noexcept;

  [[nodiscard]] ThemeMode themeMode() const noexcept;
  void setThemeMode( ThemeMode mode );

  /** @brief themeMode() as the name QML binds to ("System"/"Light"/"Dark"). */
  [[nodiscard]] QString themeModeName() const;
  /** @brief Parses name with themeModeFromString(); an unknown name is ignored (logged), never coerced to a default. */
  void setThemeModeName( const QString& name );

  /** @brief The step in effect: the person's, else the administrator's (setTextSizeDefault()), else Default. */
  [[nodiscard]] TextSize textSize() const noexcept;
  /** @brief The person's choice, persisted and applied at once; persisted even when it is what is in effect, since it then no longer follows the administrator's. */
  void setTextSize( TextSize size );

  /** @brief textSize() as the name QML binds to. */
  [[nodiscard]] QString textSizeName() const;
  /** @brief Parses name with textSizeFromString(); an unknown name is ignored (logged), never coerced to a default. */
  void setTextSizeName( const QString& name );

  /** @brief Whether the dark palette is currently in effect (the theme object's own "dark" property mirrors this). */
  [[nodiscard]] bool isDark() const noexcept;

  /** @brief The platform word the theme reads as `platform`: buildPlatform() unless a test forced another. */
  [[nodiscard]] QString platform() const;

  /**
   * @brief Forces the theme's `platform`, for a test that checks another platform's sizes on this computer.
   * @param platform One of platformWords(); anything else is ignored (logged).
   */
  void setPlatform( const QString& platform );

  /** @brief Follows the window's width into the theme's `windowClass`: the main window, from Main.qml. */
  Q_INVOKABLE void watchWindow( QWindow* p_window );

  /** @brief ColorContrast::legibleOn() for the QML: color unchanged when readable on background, otherwise moved in lightness alone until it is. */
  Q_INVOKABLE QColor legibleOn( const QColor& color, const QColor& background ) const;

  /**
   * @brief True when text, laid out in the application font made italic, has no glyph missing -- Qt's own fallback included: whether a QML text may be italic.
   *
   * **Deliberately asked of the face, never assumed**: Qt picks a face per
   * family, so an italic face that lacks a script its upright face has --
   * DejaVu Sans Oblique, no Arabic, beside DejaVu Sans with it -- is taken
   * all the same and draws boxes, with no fallback. Such a text stays
   * upright, as Arabic typography has no italic and WhatsApp and Telegram
   * do not slant it; Chinese and Japanese, whose italic is only synthesized,
   * likewise. Every QML italic is `font.italic: themeController.drawsItalic(
   * text, themeController.fontRevision )`, never a literal true.
   * @param text What the item shows.
   * @param font_revision fontRevision, unused here: read by the binding so a font change asks again.
   */
  Q_INVOKABLE [[nodiscard]] bool drawsItalic( const QString& text, int font_revision = 0 ) const;

  /** @brief See the property. */
  [[nodiscard]] int fontRevision() const noexcept;

  /** @brief The class of the watched window's width; Compact while no window is watched. */
  [[nodiscard]] WindowClass windowClass() const noexcept;

  /** @brief This build's platform word: "android", "ios", "macos", "windows", or "linux" for any other. */
  [[nodiscard]] static QString buildPlatform();

  /** @brief Every word platform() may be: what a theme file may compare its `platform` with. */
  [[nodiscard]] static QStringList platformWords();

  /** @brief The rule itself: the class of a window width in device-independent pixels. */
  [[nodiscard]] static WindowClass windowClassFor( qreal width ) noexcept;

  /**
   * @brief The real family of the platform's own fixed font (QFontDatabase::systemFont( FixedFont ), resolved by QFontInfo).
   *
   * **Deliberately from C++, not a family name in QML**: "monospace" is a
   * fontconfig alias, a fixed font on Linux only -- on Windows and macOS no
   * family has that name and Qt falls back to the proportional default, and
   * QML's font type has no style hint to ask for "any fixed font". **Not a
   * theme token**: a token is a public promise; this is the system's
   * answer, read here once.
   */
  [[nodiscard]] static QString fixedFontFamily();

  [[nodiscard]] static QString themeModeToString( ThemeMode mode );

  /**
   * @brief Parses a name produced by themeModeToString().
   * @param text A name themeModeToString() gives.
   * @param ok Set to false (and System returned) for an unknown name, true otherwise.
   */
  [[nodiscard]] static ThemeMode themeModeFromString( const QString& text, bool* ok = nullptr );

  [[nodiscard]] static QString textSizeToString( TextSize size );

  /**
   * @brief Parses a name produced by textSizeToString().
   * @param text A name textSizeToString() gives.
   * @param ok Set to false (and Default returned) for an unknown name, true otherwise.
   */
  [[nodiscard]] static TextSize textSizeFromString( const QString& text, bool* ok = nullptr );

  /** @brief How many times the system's size a step is: 0.9, 1, 1.15, 1.3, 1.5. */
  [[nodiscard]] static qreal textSizeFactor( TextSize size ) noexcept;

  /**
   * @brief The size BeeBEEP writes at: the system's times the step's factor, to the half point, held to largest_points.
   *
   * **The bound is the step's, never the system's**: a system already over
   * it -- an iPhone at its accessibility sizes -- keeps its own size, which
   * no step enlarges; the person asked the whole device for it.
   */
  [[nodiscard]] static qreal steppedPointSize( qreal system_points, TextSize size, qreal largest_points ) noexcept;

signals:
  void themeModeChanged();
  void textSizeChanged();
  void darkChanged();
  void fontRevisionChanged();

private:
  void loadTheme();
  [[nodiscard]] QObject* createThemeObject( QQmlApplicationEngine& engine, const QUrl& url, QString* error );
  void requestPlatformColorScheme();
  [[nodiscard]] bool computeDark() const;
  void applyDark();
  /** @brief The theme's fontSizeBody into the application's font, then the Quick style's: what every text with no size of its own draws at. */
  Q_SLOT void applyBodyFont();
  void applyPlatform();
  void applyWindowClass();
  /** @brief The system's motion preference into the theme's reducedMotion: every animation's one place to ask. */
  void applyReducedMotion();

protected:
  /** @brief Hears the application's ThemeChange (Qt has read the system's fonts again: iOS's Larger Text changed) and ApplicationFontChange (Android's font scale applied): the theme follows. */
  bool eventFilter( QObject* watched, QEvent* event ) override;

private:

  QDir m_themesDir;
  QString m_onlyOursRoot; /**< setOnlyOursRoot(). */
  QSettings& m_settings;
  SystemColorSchemeInterface& m_systemColorScheme;
  QQmlApplicationEngine* mp_engine = nullptr;
  QObject* mp_theme = nullptr;
  bool m_loadedFromDisk = false;
  ThemeMode m_themeMode = ThemeMode::System;
  bool m_dark = false;
  std::optional<TextSize> m_ownTextSize; /**< The person's choice; nullopt until they make one. */
  TextSize m_defaultTextSize = TextSize::Default; /**< setTextSizeDefault(). */
  QString m_platform;
  QPointer<QWindow> mp_window;
  WindowClass m_windowClass = WindowClass::Compact;
  int m_fontRevision = 0;
  SystemPointSizeFunction m_systemPointSize; /**< setSystemPointSizeSource(). */
  bool m_writingFont = false; /**< True while applyBodyFont() sets the application's font: its own ApplicationFontChange reads nothing again. */
  qreal m_carriedPointSize = 0; /**< The application's text size the open windows have: applyBodyFont() carries the next one to them. */
};

#endif // MM_THEMECONTROLLER_H
