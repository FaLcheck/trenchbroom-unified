/*
 Copyright (C) 2010 Kristian Duske

 This file is part of TrenchBroom.

 TrenchBroom is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 TrenchBroom is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with TrenchBroom. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <QFutureWatcher>
#include <QImage>
#include <QMainWindow>

#include "ui/RecentDocumentListBox.h"

#include <filesystem>
#include <list>
#include <optional>

class QPushButton;
class QShowEvent;
class QTimer;
class QToolButton;

namespace tb::ui
{
class AppController;
class AppInfoPanel;

class WelcomeWindow : public QMainWindow
{
  Q_OBJECT
private:
  /**
   * A rendered preview, keyed by the document's last save time as well as its
   * path, so an edited map is re-rendered instead of served from cache.
   */
  struct PreviewCacheEntry
  {
    std::filesystem::path path;
    std::filesystem::file_time_type lastSave{};
    QImage image;
  };

  AppController& m_appController;

  AppInfoPanel* m_appInfoPanel = nullptr;
  RecentDocumentListBox* m_recentDocumentListBox = nullptr;
  QPushButton* m_openOtherDocumentButton = nullptr;

  QTimer* m_previewDebounceTimer = nullptr;
  QFutureWatcher<QImage>* m_previewWatcher = nullptr;
  std::optional<RecentDocumentListBox::DocumentStats> m_previewStats;
  std::list<PreviewCacheEntry> m_previewCache;

public:
  explicit WelcomeWindow(AppController& appController);

protected:
  void showEvent(QShowEvent* event) override;

private:
  void createGui();
  QWidget* createAppPanel();
  QWidget* createRecentDocumentsPanel();

  void updateMapPreview();
  void renderSelectedMapPreview();
  void mapPreviewReady();
  void applyMapPreview(const QImage& image);

  QToolButton* createSortButton(
    const QString& text, RecentDocumentListBox::SortMode sortMode, QWidget* parent);
private slots:
  void createNewDocument();
  void openOtherDocument();
  void openDocument(const std::filesystem::path& path);
};

} // namespace tb::ui
