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

#include "ui/RecentDocumentListBox.h"

#include <QDateTime>
#include <QFont>
#include <QLabel>
#include <QLocale>
#include <QString>

#include "ui/ImageUtils.h"
#include "ui/QPathUtils.h"
#include "ui/QStyleUtils.h"
#include "ui/RecentDocuments.h"
#include "ui/ViewConstants.h"

#include "kd/contracts.h"
#include "kd/range_utils.h"

#include <algorithm>
#include <cassert>
#include <system_error>

namespace tb::ui
{
namespace
{

RecentDocumentListBox::DocumentStats makeDocumentStats(const std::filesystem::path& path)
{
  auto stats = RecentDocumentListBox::DocumentStats{};
  stats.path = path;

  auto error = std::error_code{};
  const auto lastSave = std::filesystem::last_write_time(path, error);
  if (!error)
  {
    stats.lastSave = lastSave;
  }
  error.clear();
  stats.size = std::filesystem::file_size(path, error);
  stats.statsValid = !error;

  return stats;
}

} // namespace

RecentDocumentListBox::RecentDocumentListBox(
  RecentDocuments& recentDocuments, QWidget* parent)
  : ImageListBox{"No Recent Documents", true, parent}
  , m_recentDocuments{recentDocuments}
  , m_documentIcon{loadPixmap("DocIcon.png")}
{
  // Increase the vertical spacing between documents so each entry reads as its own row.
  setItemMargins(
    QMargins{
      LayoutConstants::MediumHMargin,
      LayoutConstants::NarrowVMargin * 3,
      LayoutConstants::MediumHMargin,
      LayoutConstants::NarrowVMargin * 3});

  connect(
    &m_recentDocuments,
    &RecentDocuments::didChange,
    this,
    &RecentDocumentListBox::recentDocumentsDidChange);

  rebuildDisplayedDocuments();
  reload();
}

void RecentDocumentListBox::setSortMode(const SortMode sortMode)
{
  if (m_sortMode == sortMode)
  {
    return;
  }

  // Reloading rebuilds the list items, which drops the selection. Keep the selected
  // document across the sort change so the preview and highlight survive.
  const auto selected = selectedDocument();

  m_sortMode = sortMode;
  rebuildDisplayedDocuments();
  reload();

  if (selected)
  {
    const auto row = kdl::index_of(
      m_displayedDocuments, [&](const auto& stats) { return stats.path == *selected; });
    if (row)
    {
      setCurrentRow(int(*row));
    }
  }
}

RecentDocumentListBox::SortMode RecentDocumentListBox::sortMode() const
{
  return m_sortMode;
}

std::optional<std::filesystem::path> RecentDocumentListBox::selectedDocument() const
{
  const auto stats = selectedDocumentStats();
  if (!stats)
  {
    return std::nullopt;
  }
  return stats->path;
}

std::optional<RecentDocumentListBox::DocumentStats> RecentDocumentListBox::
  selectedDocumentStats() const
{
  const auto row = currentRow();
  if (row < 0 || size_t(row) >= m_displayedDocuments.size())
  {
    return std::nullopt;
  }
  return m_displayedDocuments[size_t(row)];
}

QString RecentDocumentListBox::formatFileSize(const uintmax_t size)
{
  return QLocale::system().formattedDataSize(
    qint64(size), 1, QLocale::DataSizeTraditionalFormat);
}

QString RecentDocumentListBox::formatLastSave(
  const std::filesystem::file_time_type lastSave)
{
  // file_time_type counts from the file clock's own epoch, not from the Unix
  // epoch, so convert through the system clock before interpreting seconds.
  const auto sysTime = std::chrono::clock_cast<std::chrono::system_clock>(lastSave);
  const auto lastSaveDate = QDateTime::fromSecsSinceEpoch(qint64(
    std::chrono::duration_cast<std::chrono::seconds>(sysTime.time_since_epoch())
      .count()));
  return QLocale::system().toString(lastSaveDate, QLocale::ShortFormat);
}

void RecentDocumentListBox::recentDocumentsDidChange()
{
  rebuildDisplayedDocuments();
  reload();
}

size_t RecentDocumentListBox::itemCount() const
{
  return m_displayedDocuments.size();
}

QPixmap RecentDocumentListBox::image(const size_t /* index */) const
{
  return m_documentIcon;
}

QString RecentDocumentListBox::title(const size_t index) const
{
  contract_assert(index < m_displayedDocuments.size());
  return pathAsQString(m_displayedDocuments[index].path.filename());
}

QString RecentDocumentListBox::subtitle(const size_t index) const
{
  contract_assert(index < m_displayedDocuments.size());
  return pathAsQString(m_displayedDocuments[index].path);
}

void RecentDocumentListBox::doubleClicked(const size_t index)
{
  if (index < m_displayedDocuments.size())
  {
    emit loadRecentDocument(m_displayedDocuments[index].path);
  }
}

void RecentDocumentListBox::styleTitleLabel(QWidget* label) const
{
  auto font = label->font();
  if (font.pointSize() > 0)
  {
    font.setPointSize(font.pointSize() + 1);
  }
  font.setWeight(QFont::DemiBold);
  label->setFont(font);
  for (auto* child : label->findChildren<QLabel*>())
  {
    child->setFont(font);
  }
}

void RecentDocumentListBox::styleSubtitleLabel(QWidget* label) const
{
  // ElidedLabel paints its text with an inner QLabel, so the text role must be
  // applied to that child for the stylesheet color to take effect.
  setTertiaryStyle(label);
  for (auto* child : label->findChildren<QLabel*>())
  {
    setTertiaryStyle(child);
  }
}

QString RecentDocumentListBox::tooltip(const size_t index) const
{
  contract_assert(index < m_displayedDocuments.size());

  // Size and last save time are shown next to the preview; the tooltip only carries
  // the full path, which the subtitle elides.
  return pathAsQString(m_displayedDocuments[index].path);
}

void RecentDocumentListBox::rebuildDisplayedDocuments()
{
  const auto& recentDocuments = m_recentDocuments.recentDocuments();

  m_displayedDocuments.clear();
  m_displayedDocuments.reserve(recentDocuments.size());
  for (const auto& path : recentDocuments)
  {
    m_displayedDocuments.push_back(makeDocumentStats(path));
  }

  const auto byName = [](const DocumentStats& lhs, const DocumentStats& rhs) {
    return pathAsQString(lhs.path.filename()).toLower()
           < pathAsQString(rhs.path.filename()).toLower();
  };
  const auto byLastSave = [&byName](const DocumentStats& lhs, const DocumentStats& rhs) {
    if (lhs.lastSave != rhs.lastSave)
    {
      return lhs.lastSave > rhs.lastSave;
    }
    return byName(lhs, rhs);
  };
  const auto byFileSize = [&byName](const DocumentStats& lhs, const DocumentStats& rhs) {
    if (lhs.size != rhs.size)
    {
      return lhs.size > rhs.size;
    }
    return byName(lhs, rhs);
  };

  switch (m_sortMode)
  {
  case SortMode::Name:
    std::ranges::stable_sort(m_displayedDocuments, byName);
    break;
  case SortMode::LastSave:
    std::ranges::stable_sort(m_displayedDocuments, byLastSave);
    break;
  case SortMode::FileSize:
    std::ranges::stable_sort(m_displayedDocuments, byFileSize);
    break;
  case SortMode::Recent:
    break;
  }
}

} // namespace tb::ui
