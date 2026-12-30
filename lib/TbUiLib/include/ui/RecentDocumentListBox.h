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

#include <QPixmap>

#include "ui/ImageListBox.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace tb::ui
{
class RecentDocuments;

class RecentDocumentListBox : public ImageListBox
{
  Q_OBJECT
public:
  enum class SortMode
  {
    /** Most recently used order, as recorded by the application. */
    Recent,
    /** Case-insensitive file name order. */
    Name,
    /** Last save time, newest first. */
    LastSave,
    /** File size, largest first. */
    FileSize,
  };

  struct DocumentStats
  {
    std::filesystem::path path;
    std::filesystem::file_time_type lastSave{};
    uintmax_t size = 0;
    bool statsValid = false;
  };

private:
  RecentDocuments& m_recentDocuments;

  QPixmap m_documentIcon;

  SortMode m_sortMode = SortMode::Recent;
  std::vector<DocumentStats> m_displayedDocuments;

public:
  explicit RecentDocumentListBox(
    RecentDocuments& recentDocuments, QWidget* parent = nullptr);

  /** Sets the sort order of the displayed documents and reloads the list. */
  void setSortMode(SortMode sortMode);
  SortMode sortMode() const;

  /**
   * Returns the path of the currently selected document, or no value if no document is
   * selected.
   */
  std::optional<std::filesystem::path> selectedDocument() const;

  /**
   * Returns the stats of the currently selected document, or no value if no document is
   * selected.
   */
  std::optional<DocumentStats> selectedDocumentStats() const;

  /** Formats a file size for display, e.g. "1.2 MB". */
  static QString formatFileSize(uintmax_t size);

  /** Formats a last save time for display, e.g. "12/30/26 9:28 PM". */
  static QString formatLastSave(std::filesystem::file_time_type lastSave);

private slots:
  void recentDocumentsDidChange();

private:
  size_t itemCount() const override;
  QPixmap image(size_t index) const override;
  QString title(size_t index) const override;
  QString subtitle(size_t index) const override;

  void doubleClicked(size_t index) override;

  void styleTitleLabel(QWidget* label) const override;
  void styleSubtitleLabel(QWidget* label) const override;
  QString tooltip(size_t index) const override;

  void rebuildDisplayedDocuments();
signals:
  void loadRecentDocument(const std::filesystem::path& path);
};

} // namespace tb::ui
