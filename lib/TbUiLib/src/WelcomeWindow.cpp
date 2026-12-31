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

#include "ui/WelcomeWindow.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QShowEvent>
#include <QTimer>
#include <QToolButton>
#include <QtConcurrent/QtConcurrentRun>

#include "ui/AppController.h"
#include "ui/AppInfoPanel.h"
#include "ui/AssetLibraryWindow.h"
#include "ui/BorderLine.h"
#include "ui/FileDialogDefaultDir.h"
#include "ui/MapIsometricPreview.h"
#include "ui/QPathUtils.h"
#include "ui/QStyleUtils.h"
#include "ui/ViewConstants.h"

#include <algorithm>
#include <array>

namespace tb::ui
{
namespace
{

constexpr auto PreviewSize = 512;
constexpr auto PreviewCacheCapacity = 8;
/** How long the selection must settle before a map is parsed for the preview. */
constexpr auto PreviewDebounceInterval = 150;

QFont makeActionButtonFont(QFont font)
{
  font.setWeight(QFont::Bold);
  return font;
}

} // namespace

WelcomeWindow::WelcomeWindow(AppController& appController)
  : QMainWindow{nullptr, Qt::Dialog} // Qt::Dialog flag centers window on Ubuntu
  , m_appController{appController}
{
  m_previewWatcher = new QFutureWatcher<QImage>{this};
  connect(
    m_previewWatcher,
    &QFutureWatcher<QImage>::finished,
    this,
    &WelcomeWindow::mapPreviewReady);

  m_previewDebounceTimer = new QTimer{this};
  m_previewDebounceTimer->setSingleShot(true);
  m_previewDebounceTimer->setInterval(PreviewDebounceInterval);
  connect(
    m_previewDebounceTimer,
    &QTimer::timeout,
    this,
    &WelcomeWindow::renderSelectedMapPreview);

  createGui();
}

void WelcomeWindow::createGui()
{
  setWindowIconTB(this);
  setWindowTitle("TrenchBroom");

  m_recentDocumentListBox =
    new RecentDocumentListBox{m_appController.recentDocuments(), this};
  m_recentDocumentListBox->setSizePolicy(
    QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);

  connect(
    m_recentDocumentListBox,
    &RecentDocumentListBox::loadRecentDocument,
    this,
    &WelcomeWindow::openDocument);

  // Update the isometric preview when the user selects a document in the list.
  connect(
    m_recentDocumentListBox,
    &RecentDocumentListBox::itemSelectionChanged,
    this,
    &WelcomeWindow::updateMapPreview);

  auto* innerLayout = new QHBoxLayout{};
  innerLayout->setContentsMargins(QMargins{});
  innerLayout->setSpacing(0);

  auto* appPanel = createAppPanel();

  innerLayout->addWidget(appPanel, 0, Qt::AlignTop);
  innerLayout->addWidget(new BorderLine{BorderLine::Direction::Vertical, 1, this}, 0);
  innerLayout->addWidget(createRecentDocumentsPanel(), 1);

  auto* container = new QWidget{this};
  auto* outerLayout = new QVBoxLayout{};
  outerLayout->setContentsMargins(QMargins{});
  outerLayout->setSpacing(0);

  outerLayout->addLayout(innerLayout);
  insertTitleBarSeparator(outerLayout);

  container->setLayout(outerLayout);

  setCentralWidget(container);
  // The sort row needs more horizontal room next to the action buttons, so the
  // window is slightly wider than the classic 700px welcome layout.
  setFixedSize(760, 500);
}

QWidget* WelcomeWindow::createAppPanel()
{
  auto* appPanel = new QWidget{this};
  auto* infoPanel = new AppInfoPanel{m_appController, appPanel};
  m_appInfoPanel = infoPanel;

  auto* createNewDocumentButton = new QPushButton{"New Map", appPanel};
  createNewDocumentButton->setFont(makeActionButtonFont(createNewDocumentButton->font()));
  createNewDocumentButton->setToolTip("Create a new map document");
  createNewDocumentButton->setFocusPolicy(Qt::NoFocus);
  createNewDocumentButton->setProperty("tbControlRole", "action");
  auto* openOtherDocumentButton = new QPushButton{"Browse", appPanel};
  openOtherDocumentButton->setFont(makeActionButtonFont(openOtherDocumentButton->font()));
  openOtherDocumentButton->setToolTip("Open an existing map document");
  openOtherDocumentButton->setFocusPolicy(Qt::NoFocus);
  openOtherDocumentButton->setProperty("tbControlRole", "action");
  m_openOtherDocumentButton = openOtherDocumentButton;

  connect(
    createNewDocumentButton,
    &QPushButton::clicked,
    this,
    &WelcomeWindow::createNewDocument);
  connect(
    openOtherDocumentButton,
    &QPushButton::clicked,
    this,
    &WelcomeWindow::openOtherDocument);

  auto* buttonLayout = new QHBoxLayout{};
  // Match the info panel's margins so no button touches the window edge or the
  // divider to the document list.
  buttonLayout->setContentsMargins(16, 0, 16, 0);
  buttonLayout->setSpacing(LayoutConstants::WideHMargin);
  buttonLayout->addStretch();
  buttonLayout->addWidget(createNewDocumentButton);
  auto* newProject = new QPushButton{tr("New Project"), appPanel};
  newProject->setFont(makeActionButtonFont(newProject->font()));
  newProject->setFocusPolicy(Qt::NoFocus);
  newProject->setProperty("tbControlRole", "action");
  connect(
    newProject, &QPushButton::clicked, this, [this]() { m_appController.newProject(); });
  buttonLayout->addWidget(newProject);
  // Asset libraries belong to the application, not to a project, so they are reachable
  // before any project exists.
  auto* assetLibrary = new QPushButton{tr("Asset Library"), appPanel};
  assetLibrary->setFont(makeActionButtonFont(assetLibrary->font()));
  assetLibrary->setToolTip(
    tr("Create, inspect or rescan an asset library without opening a project"));
  assetLibrary->setFocusPolicy(Qt::NoFocus);
  assetLibrary->setProperty("tbControlRole", "action");
  connect(assetLibrary, &QPushButton::clicked, this, [this, assetLibrary]() {
    // Keep the pressed look for as long as the dialog it opened is showing.
    assetLibrary->setChecked(true);
    auto window = AssetLibraryWindow{this};
    window.exec();
    assetLibrary->setChecked(false);
  });
  buttonLayout->addWidget(assetLibrary);
  buttonLayout->addWidget(openOtherDocumentButton);
  buttonLayout->addStretch();

  auto* outerLayout = new QVBoxLayout{};
  outerLayout->setContentsMargins(0, 0, 0, 0);
  outerLayout->setSpacing(0);
  // The info panel spans the full width so the preview area can fill the space.
  outerLayout->addWidget(infoPanel, 1);
  outerLayout->addSpacing(20);
  outerLayout->addLayout(buttonLayout);
  outerLayout->addSpacing(20);
  appPanel->setLayout(outerLayout);

  return appPanel;
}

QWidget* WelcomeWindow::createRecentDocumentsPanel()
{
  // The recent documents panel is headed by a row of sort buttons; with no button
  // checked the list keeps the most recently used order.
  auto* panel = new QWidget{this};
  auto* layout = new QVBoxLayout{};
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);

  auto* sortLayout = new QHBoxLayout{};
  sortLayout->setContentsMargins(
    LayoutConstants::MediumHMargin,
    LayoutConstants::MediumVMargin,
    LayoutConstants::MediumHMargin,
    LayoutConstants::MediumVMargin);
  sortLayout->setSpacing(LayoutConstants::MediumHMargin);
  sortLayout->addStretch();

  auto* sortedByLabel = new QLabel{tr("Sorted by:"), panel};
  setTertiaryStyle(sortedByLabel);
  sortLayout->addWidget(sortedByLabel);

  const auto sortButtons = std::array{
    std::pair{QStringLiteral("Name"), RecentDocumentListBox::SortMode::Name},
    std::pair{QStringLiteral("Last Save"), RecentDocumentListBox::SortMode::LastSave},
    std::pair{QStringLiteral("File Size"), RecentDocumentListBox::SortMode::FileSize},
  };

  auto* sortGroup = new QButtonGroup{this};
  sortGroup->setExclusive(true);
  auto firstSortButton = true;
  for (const auto& [text, mode] : sortButtons)
  {
    // Separate the toggles with the same vertical rules the file rows use, so their
    // hover fields never touch.
    if (!firstSortButton)
    {
      sortLayout->addWidget(new BorderLine{BorderLine::Direction::Vertical, 1, panel});
    }
    firstSortButton = false;

    auto* button = createSortButton(text, mode, panel);
    sortGroup->addButton(button);
    // QToolButton with a plain-text label can shrink past its text width; keep the
    // full label visible.
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setMinimumWidth(button->sizeHint().width());
    sortLayout->addWidget(button);
  }

  layout->addLayout(sortLayout);
  layout->addWidget(m_recentDocumentListBox, 1);
  panel->setLayout(layout);
  return panel;
}

QToolButton* WelcomeWindow::createSortButton(
  const QString& text, const RecentDocumentListBox::SortMode sortMode, QWidget* parent)
{
  auto* button = new QToolButton{parent};
  button->setText(text);
  button->setCheckable(true);
  button->setProperty("tbControlRole", "sort");
  auto font = button->font();
  if (font.pointSize() > 0)
  {
    font.setPointSize(font.pointSize() - 1);
  }
  button->setFont(font);
  connect(
    button, &QToolButton::toggled, this, [this, button, sortMode](const bool checked) {
      if (checked)
      {
        m_recentDocumentListBox->setSortMode(sortMode);
      }
    });
  return button;
}

void WelcomeWindow::showEvent(QShowEvent* event)
{
  QMainWindow::showEvent(event);

  // Drop keyboard focus that a button kept from before the window was hidden, so no
  // button appears pressed or focused when the welcome window returns.
  if (auto* focused = focusWidget())
  {
    focused->clearFocus();
  }

  // Without a selection the preview area stays empty and the window feels bare on
  // first launch, so select the first recent document.
  if (m_recentDocumentListBox->currentRow() < 0 && m_recentDocumentListBox->count() > 0)
  {
    m_recentDocumentListBox->setCurrentRow(0);
  }
}

void WelcomeWindow::updateMapPreview()
{
  // Arrow-key navigation fires a selection change per row; debounce so the map is
  // only parsed once the selection settles instead of once per step.
  if (!m_recentDocumentListBox->selectedDocument())
  {
    m_previewDebounceTimer->stop();
    m_previewStats = std::nullopt;
    m_appInfoPanel->clearMapPreview();
    return;
  }

  m_previewDebounceTimer->start();
}

void WelcomeWindow::renderSelectedMapPreview()
{
  const auto stats = m_recentDocumentListBox->selectedDocumentStats();
  if (!stats)
  {
    m_previewStats = std::nullopt;
    m_appInfoPanel->clearMapPreview();
    return;
  }

  // Serve a previously rendered preview from the cache, but only when the file has
  // not been saved since it was rendered.
  for (auto it = m_previewCache.begin(); it != m_previewCache.end(); ++it)
  {
    if (it->path == stats->path)
    {
      if (it->lastSave == stats->lastSave)
      {
        m_previewCache.splice(m_previewCache.end(), m_previewCache, it);
        m_previewStats = stats;
        applyMapPreview(m_previewCache.back().image);
        return;
      }

      // The map changed on disk; drop the stale preview and re-render it.
      m_previewCache.erase(it);
      break;
    }
  }

  m_previewStats = stats;
  auto& taskManager = m_appController.taskManager();
  m_previewWatcher->setFuture(QtConcurrent::run([&taskManager, path = stats->path]() {
    return MapIsometricPreview::render(
      path, QSize{PreviewSize, PreviewSize}, taskManager);
  }));
}

void WelcomeWindow::mapPreviewReady()
{
  auto image = m_previewWatcher->result();
  if (image.isNull())
  {
    m_appInfoPanel->clearMapPreview();
    return;
  }

  if (m_previewStats)
  {
    // Cache the rendered preview, evicting the oldest entry when full.
    m_previewCache.emplace_back(
      m_previewStats->path, m_previewStats->lastSave, std::move(image));
    if (m_previewCache.size() > PreviewCacheCapacity)
    {
      m_previewCache.pop_front();
    }

    // Only apply the preview if the selection did not change while rendering.
    const auto stats = m_recentDocumentListBox->selectedDocumentStats();
    if (stats && stats->path == m_previewStats->path)
    {
      applyMapPreview(m_previewCache.back().image);
    }
    else
    {
      m_appInfoPanel->clearMapPreview();
    }
  }
  else
  {
    m_appInfoPanel->clearMapPreview();
  }
}

void WelcomeWindow::applyMapPreview(const QImage& image)
{
  const auto stats = m_recentDocumentListBox->selectedDocumentStats();
  if (!stats)
  {
    m_appInfoPanel->clearMapPreview();
    return;
  }

  m_appInfoPanel->setMapPreview(
    image,
    pathAsQString(stats->path.filename()),
    stats->statsValid ? RecentDocumentListBox::formatLastSave(stats->lastSave)
                      : QString{},
    stats->statsValid ? RecentDocumentListBox::formatFileSize(stats->size) : QString{});
}

void WelcomeWindow::createNewDocument()
{
  if (!m_appController.newDocument())
  {
    show();
  }
}

void WelcomeWindow::openOtherDocument()
{
  // Keep the pressed look for as long as the file dialog it opened is showing.
  if (m_openOtherDocumentButton)
  {
    m_openOtherDocumentButton->setChecked(true);
  }
  const auto pathStr = QFileDialog::getOpenFileName(
    nullptr,
    tr("Open Map"),
    fileDialogDefaultDirectory(FileDialogDir::Map),
    "Map files (*.map);;Any files (*.*)");
  if (m_openOtherDocumentButton)
  {
    m_openOtherDocumentButton->setChecked(false);
  }
  const auto path = pathFromQString(pathStr);

  if (!path.empty())
  {
    updateFileDialogDefaultDirectoryWithFilename(FileDialogDir::Map, pathStr);
    openDocument(path);
  }
}

void WelcomeWindow::openDocument(const std::filesystem::path& path)
{
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const auto opened = m_appController.openDocument(path);
  QApplication::restoreOverrideCursor();
  if (!opened)
  {
    show();
  }
}

} // namespace tb::ui
