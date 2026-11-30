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

#ifndef MM_LANGUAGELISTMODEL_H
#define MM_LANGUAGELISTMODEL_H

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

class QSettings;
class TranslationLoader;

/**
 * @class LanguageListModel
 * @brief The shipped languages from `languages.json`, the language chosen for the next start, and the translations folder -- for LanguageScreen.qml, SettingsAppearanceScreen.qml and CreditsScreen.qml.
 *
 * Constructed once in src/app/Main.cpp after CoreBootstrap installed the
 * translation, published as the "languageListModel" context property. Reads
 * and writes `[Language]` through LanguageStore, like ThemeController with
 * `[Appearance]`: nothing here goes through Core.
 *
 * **Deliberately no live switch**: selectedLocale and translationsFolder
 * are persisted for the next start and restartRequired says so; the
 * running language (currentLocale) never changes in a process -- C++ `tr()`
 * strings in models and notifications cannot retranslate, and a
 * half-translated screen is worse than a restart note.
 *
 * **One list, three copies kept in sync by a test**: `languages.json`, the
 * root CMakeLists.txt's BEEBEEP_TRANSLATION_CODES and the `.qm` files it
 * embeds.
 */
class LanguageListModel : public QAbstractListModel
{
  Q_OBJECT
  Q_PROPERTY( QString currentLocale READ currentLocale CONSTANT )
  Q_PROPERTY( QString currentNativeName READ currentNativeName CONSTANT )
  Q_PROPERTY( QString selectedLocale READ selectedLocale WRITE setSelectedLocale NOTIFY selectedLocaleChanged )
  Q_PROPERTY( QString translationsFolder READ translationsFolder NOTIFY translationsFolderChanged )
  Q_PROPERTY( QUrl translationsFolderUrl READ translationsFolderUrl NOTIFY translationsFolderChanged )
  Q_PROPERTY( bool translationsFolderIsDefault READ translationsFolderIsDefault NOTIFY translationsFolderChanged )
  Q_PROPERTY( QString translationSource READ translationSource CONSTANT )
  Q_PROPERTY( bool restartRequired READ restartRequired NOTIFY restartRequiredChanged )
public:
  /** @brief One role per `languages.json` field, plus whether the row is the running language. */
  enum Role
  {
    LocaleRole = Qt::UserRole + 1,
    EnglishNameRole,
    NativeNameRole,
    StatusRole,
    CreditsRole,
    IsCurrentRole
  };
  Q_ENUM( Role )

  /**
   * @brief Loads the language list and remembers what this process is running with.
   *
   * A missing or malformed list is logged and leaves the model empty.
   * @param settings This installation's own settings store, for `[Language]`; must outlive this model.
   * @param translation_loader The loader CoreBootstrap already used: its language, source and folder are read once, here.
   * @param languages_file_path A local or ":/" path to a file in `languages.json`'s format.
   * @param parent Optional QObject parent.
   */
  LanguageListModel( QSettings& settings, const TranslationLoader& translation_loader,
                     const QString& languages_file_path = QStringLiteral( ":/translations/languages.json" ), QObject* parent = nullptr );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  /** @brief The language this process runs in (a `languages.json` locale); "en", the source language, when no translation is installed. */
  [[nodiscard]] QString currentLocale() const;
  /** @brief currentLocale()'s own name for itself, or the locale itself when the list does not have it. */
  [[nodiscard]] QString currentNativeName() const;

  /** @brief The `[Language] Locale` setting: the language of the next start, empty meaning follow the system. */
  [[nodiscard]] QString selectedLocale() const;
  /** @brief Persists locale (empty = follow the system) for the next start. */
  void setSelectedLocale( const QString& locale );

  /** @brief The folder the next start looks in first (LanguageStore::effectiveTranslationsFolder()). */
  [[nodiscard]] QString translationsFolder() const;
  /** @brief translationsFolder() as a local file URL, for FolderDialog.currentFolder. */
  [[nodiscard]] QUrl translationsFolderUrl() const;
  /** @brief Whether translationsFolder() is the default `<data folder>/translations`. */
  [[nodiscard]] bool translationsFolderIsDefault() const;
  /** @brief Persists folder_url (a local file URL, as FolderDialog gives it) as the translations folder of the next start. */
  Q_INVOKABLE void setTranslationsFolder( const QUrl& folder_url );
  /** @brief Goes back to the default translations folder at the next start. */
  Q_INVOKABLE void resetTranslationsFolder();
  /**
   * @brief Creates translationsFolder() if missing and opens it in the OS file manager.
   * @return False when the folder could not be created or opened.
   */
  Q_INVOKABLE bool openTranslationsFolder();

  /** @brief The `.qm` this process loaded (a folder file or a `:/translations` resource), empty when none. */
  [[nodiscard]] QString translationSource() const;

  /** @brief True once the language or the folder chosen differs from what this process started with. */
  [[nodiscard]] bool restartRequired() const;

signals:
  void selectedLocaleChanged();
  void translationsFolderChanged();
  void restartRequiredChanged();

private:
  /**
   * @struct Language
   * @brief One `languages.json` row.
   */
  struct Language
  {
    QString locale;
    QString englishName;
    QString nativeName;
    QString status;
    QStringList credits;
  };

  /** @brief Reads languages_file_path into m_languages, logging and skipping what it cannot use. */
  void load( const QString& languages_file_path );
  /** @brief Persists folder_path (empty = default) and emits what changed. */
  void saveTranslationsFolder( const QString& folder_path );
  /** @brief Emits restartRequiredChanged() when restartRequired() differs from was_required. */
  void emitRestartRequiredIfChanged( bool was_required );

  QSettings& m_settings;
  QList<Language> m_languages;
  QString m_currentLocale;
  QString m_translationSource;
  QString m_startupSelectedLocale;
  QString m_startupTranslationsFolder;

};

#endif // MM_LANGUAGELISTMODEL_H
