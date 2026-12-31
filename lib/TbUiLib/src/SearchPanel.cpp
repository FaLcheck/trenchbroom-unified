/*
 Copyright (C) 2026 Kristian Duske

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

#include "ui/SearchPanel.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QToolButton>

#include "mdl/EditorContext.h"
#include "mdl/Map.h"
#include "mdl/Map_Selection.h"
#include "mdl/Selection.h"
#include "ql/Query.h"
#include "ui/BitmapButton.h"
#include "ui/MapDocument.h"
#include "ui/SearchBox.h"
#include "ui/SearchHelpPopup.h"
#include "ui/SignalDelayer.h"

#include <chrono> // IWYU pragma: keep

namespace tb::ui
{

using namespace std::chrono_literals;

namespace
{

QString statusText(const std::string& queryText, const mdl::Selection& selection)
{
  if (selection.hasNodes())
  {
    const auto count = selection.nodes.size();
    return count == 1u ? SearchPanel::tr("1 object selected")
                       : SearchPanel::tr("%1 objects selected").arg(count);
  }
  if (selection.hasBrushFaces())
  {
    const auto count = selection.brushFaces.size();
    return count == 1u ? SearchPanel::tr("1 face selected")
                       : SearchPanel::tr("%1 faces selected").arg(count);
  }
  return SearchPanel::tr("'%1' did not match anything")
    .arg(QString::fromStdString(queryText));
}

} // namespace

SearchPanel::SearchPanel(
  AppController& appController, MapDocument& document, QWidget* parent)
  : QWidget{parent}
  , m_document{document}
  , m_searchDelayer{new SignalDelayer{500ms, this}}
{
  createGui(appController);
  connect(qApp, &QApplication::focusChanged, this, &SearchPanel::focusChanged);
  // Watching the application catches presses on widgets that never take focus, so
  // clicking empty space still leaves the search box.
  qApp->installEventFilter(this);
}

SearchPanel::~SearchPanel()
{
  // destroying the popup can change the focus widget after this destructor has run
  disconnect(qApp, &QApplication::focusChanged, this, &SearchPanel::focusChanged);
}

bool SearchPanel::expanded() const
{
  return m_expanded;
}

bool SearchPanel::eventFilter(QObject* watched, QEvent* event)
{
  // A press outside the search box, the info button and the popup leaves the search box,
  // even when the press lands on a widget that does not take focus itself, so clicking
  // empty space always closes the search.
  if (event->type() == QEvent::MouseButtonPress)
  {
    const auto outsideWidget = qobject_cast<QWidget*>(watched);
    const auto insideSearch =
      watched == m_searchBox || watched == m_infoButton || watched == m_popup
      || (outsideWidget && m_popup->isAncestorOf(outsideWidget))
      || (outsideWidget && outsideWidget->isAncestorOf(m_searchBox));
    if (!insideSearch && (m_popup->isVisible() || m_searchBox->hasFocus()))
    {
      hidePopup();
      m_searchDelayer->flushSignal();
      m_searchBox->clearFocus();
    }
  }

  if (!m_popup->isVisible())
  {
    return QWidget::eventFilter(watched, event);
  }

  if (watched == m_searchBox && event->type() == QEvent::KeyPress)
  {
    if (static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape)
    {
      hidePopup();
      return true;
    }
  }
  else if (event->type() == QEvent::Move || event->type() == QEvent::Resize)
  {
    // a widget only receives move events when its position relative to its parent
    // changes, so the search box's ancestors must be watched too
    if (
      auto* widget = qobject_cast<QWidget*>(watched);
      widget == m_searchBox || (widget && widget->isAncestorOf(m_searchBox)))
    {
      m_popup->showBelow(*m_searchBox);
    }
  }

  return QWidget::eventFilter(watched, event);
}

void SearchPanel::createGui(AppController& appController)
{
  m_popup = new SearchHelpPopup{appController, this};

  m_searchBox = createSearchBox();
  m_searchBox->setObjectName("SearchPanel_SearchBox");
  m_searchBox->setPlaceholderText(tr("Type to search..."));
  m_searchBox->setMinimumWidth(200);
  // The search box must not pick up focus on window activation or tabbing; it is only
  // focused directly, so the view keeps the keyboard at startup.
  m_searchBox->setFocusPolicy(Qt::ClickFocus);
  m_searchBox->installEventFilter(this);

  m_infoButton = createBitmapButton("SearchInfo.svg", tr("Search help"), this);
  m_infoButton->setObjectName("SearchPanel_InfoButton");
  m_infoButton->setCheckable(true);
  m_infoButton->setProperty("tbControlRole", "sort");
  m_infoButton->installEventFilter(this);

  connect(m_infoButton, &QAbstractButton::clicked, this, &SearchPanel::togglePopup);

  connect(
    m_searchBox, &QLineEdit::textEdited, m_searchDelayer, &SignalDelayer::queueSignal);
  connect(m_searchBox, &QLineEdit::textChanged, this, &SearchPanel::updateExpanded);
  connect(m_searchBox, &QLineEdit::returnPressed, this, [&] {
    // run the search even if it isn't pending, since the selection may have changed
    m_searchDelayer->queueSignal();
    m_searchDelayer->flushSignal();
  });
  connect(m_searchDelayer, &SignalDelayer::processSignal, this, [&] {
    runQuery(m_searchBox->text().trimmed().toStdString());
  });

  auto* layout = new QHBoxLayout{};
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  layout->addWidget(m_searchBox, 1);
  layout->addWidget(m_infoButton, 0, Qt::AlignVCenter);
  setLayout(layout);
}

void SearchPanel::focusChanged(QWidget*, QWidget* now)
{
  const auto searchBoxHasFocus = now == m_searchBox;
  const auto popupHasFocus = now && (now == m_popup || m_popup->isAncestorOf(now));
  if (!searchBoxHasFocus && !popupHasFocus && m_infoButton && !m_infoButton->hasFocus())
  {
    hidePopup();
    m_searchDelayer->flushSignal();
  }

  m_focused = searchBoxHasFocus || popupHasFocus;
  updateExpanded();
}

void SearchPanel::togglePopup()
{
  if (m_popup->isVisible())
  {
    hidePopup();
  }
  else
  {
    showPopup();
  }
}

void SearchPanel::showPopup()
{
  // the search box may have been reparented since the popup was last shown, and
  // installing an event filter twice has no effect
  for (auto* widget = m_searchBox->parentWidget(); widget;
       widget = widget->parentWidget())
  {
    widget->installEventFilter(this);
  }
  if (m_infoButton)
  {
    m_infoButton->setChecked(true);
  }
  m_popup->showBelow(*m_searchBox);
}

void SearchPanel::hidePopup()
{
  if (m_infoButton)
  {
    m_infoButton->setChecked(false);
  }
  m_popup->hide();
}

void SearchPanel::updateExpanded()
{
  if (
    const auto expanded = m_focused || !m_searchBox->text().isEmpty();
    expanded != m_expanded)
  {
    m_expanded = expanded;
    emit expandedChanged(m_expanded);
  }
}

void SearchPanel::runQuery(const std::string& queryText)
{
  auto& map = m_document.map();

  if (!map.editorContext().canChangeSelection())
  {
    m_popup->setStatus(tr("The current tool prevents changing the selection"));
  }
  else if (queryText.empty())
  {
    mdl::deselectAll(map);
    m_popup->setStatus("");
  }
  else
  {
    ql::executeQuery(map, ql::parseQuery(queryText));
    m_popup->setStatus(statusText(queryText, map.selection()));
  }
}

} // namespace tb::ui
