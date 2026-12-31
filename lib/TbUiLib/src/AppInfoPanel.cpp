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

#include "ui/AppInfoPanel.h"

#include <QApplication>
#include <QClipboard>
#include <QFont>
#include <QLabel>
#include <QPixmap>
#include <QString>
#include <QStringBuilder>
#include <QVBoxLayout>

#include "ui/AppController.h"
#include "ui/BorderLine.h"
#include "ui/ClickableLabel.h"
#include "ui/GetVersion.h"
#include "ui/ImageUtils.h"
#include "ui/QStyleUtils.h"
#include "ui/ViewConstants.h"
#include "update/Updater.h"

namespace tb::ui
{
namespace
{

// The preview image is rendered larger than needed so scaling down stays crisp; the
// guard field matches the welcome window's panel margins for an even frame.
constexpr auto PreviewSize = 512;
constexpr auto PanelMargin = 16;

} // namespace

AppInfoPanel::AppInfoPanel(AppController& appController, QWidget* parent)
  : QWidget{parent}
{
  // The header area shows an isometric preview of the selected recent document, or
  // nothing when no document is selected. Caption above and file stats below stay
  // de-emphasized so the preview image keeps the attention.
  auto* previewHeader = new QLabel{tr("Map preview"), this};
  setTertiaryStyle(previewHeader);

  m_previewNameLabel = new QLabel{this};
  setTertiaryStyle(m_previewNameLabel);
  auto nameFont = m_previewNameLabel->font();
  nameFont.setWeight(QFont::DemiBold);
  m_previewNameLabel->setFont(nameFont);

  m_previewLabel = new QLabel{this};
  // The preview fills the available header space; the rendered image is larger than
  // most on-screen sizes so it only scales down.
  m_previewLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  m_previewLabel->setMinimumSize(PreviewSize / 2, PreviewSize / 2);
  m_previewLabel->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
  m_previewLabel->setScaledContents(true);

  m_lastSavedLabel = new QLabel{this};
  setTertiaryStyle(m_lastSavedLabel);

  m_fileSizeLabel = new QLabel{this};
  setTertiaryStyle(m_fileSizeLabel);

  auto* previewFooter = new QHBoxLayout{};
  previewFooter->setContentsMargins(0, 0, 0, 0);
  previewFooter->setSpacing(0);
  previewFooter->addWidget(m_lastSavedLabel);
  previewFooter->addStretch();
  previewFooter->addWidget(m_fileSizeLabel);

  auto* previewLayout = new QVBoxLayout{};
  previewLayout->setContentsMargins(0, 0, 0, 0);
  previewLayout->setSpacing(2);
  previewLayout->addWidget(previewHeader, 0, Qt::AlignLeft);
  previewLayout->addWidget(m_previewNameLabel, 0, Qt::AlignLeft);
  previewLayout->addWidget(m_previewLabel, 0, Qt::AlignHCenter);
  previewLayout->addLayout(previewFooter);

  m_previewWidget = new QWidget{this};
  m_previewWidget->setLayout(previewLayout);

  auto* appName = new QLabel{tr("TrenchBroom"), this};
  setHeaderStyle(appName);

  auto* appLine = new BorderLine{BorderLine::Direction::Horizontal, 1, this};
  auto* appClaim = new QLabel{tr("Level Editor"), this};

  auto version = new ClickableLabel{tr("Version %1").arg(getBuildVersion()), this};
  auto build = new ClickableLabel{tr("Build %1").arg(getBuildIdStr()), this};
  auto qtVersion =
    new ClickableLabel{tr("Qt %1").arg(QString::fromLocal8Bit(qVersion())), this};

  setInfoStyle(version);
  setInfoStyle(build);
  setInfoStyle(qtVersion);
  build->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);

  const auto tooltip = tr("Click to copy to clipboard");
  version->setToolTip(tooltip);
  build->setToolTip(tooltip);
  qtVersion->setToolTip(tooltip);

  connect(version, &ClickableLabel::clicked, this, &AppInfoPanel::versionInfoClicked);
  connect(build, &ClickableLabel::clicked, this, &AppInfoPanel::versionInfoClicked);
  connect(qtVersion, &ClickableLabel::clicked, this, &AppInfoPanel::versionInfoClicked);

  auto* updateIndicator = appController.updater().createUpdateIndicator(this);
  setInfoStyle(updateIndicator);

  auto* versionLayout = new QHBoxLayout{};
  versionLayout->setContentsMargins(0, 0, 0, 0);
  versionLayout->setSpacing(LayoutConstants::MediumHMargin);
  versionLayout->addWidget(version);
  versionLayout->addWidget(updateIndicator);

  auto* versionWidget = new QWidget{this};
  versionWidget->setLayout(versionLayout);

  auto* layout = new QVBoxLayout{};
  // One even guard field around everything in the panel; the preview area fills the
  // remaining space above the compact title and build information at the bottom.
  layout->setContentsMargins(PanelMargin, PanelMargin, PanelMargin, PanelMargin);
  layout->setSpacing(LayoutConstants::NarrowVMargin);
  layout->addWidget(m_previewWidget, 1);
  layout->addWidget(appName, 0, Qt::AlignHCenter);
  layout->addWidget(appLine);
  layout->addWidget(appClaim, 0, Qt::AlignHCenter);
  layout->addWidget(versionWidget, 0, Qt::AlignHCenter);
  layout->addWidget(build, 0, Qt::AlignHCenter);
  layout->addWidget(qtVersion, 0, Qt::AlignHCenter);

  setLayout(layout);

  clearMapPreview();
}

void AppInfoPanel::setMapPreview(
  const QImage& image,
  const QString& fileName,
  const QString& lastSaved,
  const QString& fileSize)
{
  m_previewWidget->show();
  m_previewNameLabel->setText(fileName);
  m_lastSavedLabel->setText(lastSaved);
  m_fileSizeLabel->setText(fileSize);
  m_previewLabel->setPixmap(QPixmap::fromImage(image));
}

void AppInfoPanel::clearMapPreview()
{
  m_previewWidget->hide();
  m_previewNameLabel->setText({});
  m_lastSavedLabel->setText({});
  m_fileSizeLabel->setText({});
  m_previewLabel->setPixmap(QPixmap{});
}

void AppInfoPanel::versionInfoClicked()
{
  const auto str =
    tr("TrenchBroom %1 Build %2").arg(getBuildVersion()).arg(getBuildIdStr());

  QApplication::clipboard()->setText(str);
}

} // namespace tb::ui
