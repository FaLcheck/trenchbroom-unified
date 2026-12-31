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

#pragma once

#include <QWidget>

#include <string>

class QLineEdit;
class QToolButton;

namespace tb::ui
{
class AppController;
class MapDocument;
class SearchHelpPopup;
class SignalDelayer;

/**
 * A search box that filters/selects map objects.
 *
 * Edited text runs the query after a short delay, replacing the current selection with
 * the query's result. Pressing return runs the query immediately, even if it already ran,
 * so that it replaces a selection that was changed in the meantime. The info button next
 * to the search box opens a popup below it that shows the result of the last search and
 * a short syntax reference; clicking anywhere outside the search box and the popup
 * closes it. Clearing the box entirely deselects everything.
 *
 * The panel is expanded while the search box has focus or contains text. It is up to the
 * containing widget to give an expanded panel more space.
 */
class SearchPanel : public QWidget
{
  Q_OBJECT
private:
  MapDocument& m_document;
  QLineEdit* m_searchBox = nullptr;
  QToolButton* m_infoButton = nullptr;
  SignalDelayer* m_searchDelayer = nullptr;
  SearchHelpPopup* m_popup = nullptr;
  bool m_focused = false;
  bool m_expanded = false;

public:
  SearchPanel(
    AppController& appController, MapDocument& document, QWidget* parent = nullptr);
  ~SearchPanel() override;

  bool expanded() const;

signals:
  void expandedChanged(bool expanded);

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  void createGui(AppController& appController);
  void focusChanged(QWidget* old, QWidget* now);
  void togglePopup();
  void showPopup();
  void hidePopup();
  void updateExpanded();
  void runQuery(const std::string& queryText);
};

} // namespace tb::ui
