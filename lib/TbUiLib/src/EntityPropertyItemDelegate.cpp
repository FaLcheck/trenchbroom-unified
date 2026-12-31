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

#include "ui/EntityPropertyItemDelegate.h"

#include <QAbstractItemView>
#include <QCompleter>
#include <QDebug>
#include <QEvent>
#include <QLineEdit>
#include <QPainter>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTimer>

#include "base/PreferenceManager.h"
#include "mdl/PropertyDefinition.h"
#include "prefs/Preferences.h"
#include "ui/EntityPropertyModel.h"
#include "ui/EntityPropertyTable.h"
#include "ui/Theme.h"
#include "ui/ThemeRegistry.h"

namespace tb::ui
{
namespace
{

/**
 * Paints a choice option with its name on the left and its numeric value right aligned
 * in tertiary text color, so the dropdown reads by name while keeping the value pairing
 * visible.
 */
class ChoiceOptionItemDelegate : public QStyledItemDelegate
{
public:
  using QStyledItemDelegate::QStyledItemDelegate;

  void paint(
    QPainter* painter,
    const QStyleOptionViewItem& option,
    const QModelIndex& index) const override
  {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    if (option.state.testFlag(QStyle::State_Selected))
    {
      auto highlight = option.palette.color(QPalette::Highlight);
      painter->setPen(Qt::NoPen);
      painter->setBrush(highlight);
      painter->drawRoundedRect(option.rect.adjusted(1, 1, -1, -1), 2, 2);
    }

    const auto name = index.data(Qt::DisplayRole).toString();
    const auto value = index.data(Qt::EditRole).toString();

    const auto& theme = ThemeRegistry::instance().resolveTheme(
      QString::fromStdString(pref(Preferences::Theme)));
    const auto valueColor = theme.tokens.tertiaryText;
    const auto nameColor = option.palette.color(
      option.state.testFlag(QStyle::State_Selected) ? QPalette::HighlightedText
                                                    : QPalette::Text);

    const auto valueWidth =
      option.fontMetrics.horizontalAdvance(value) + 2 * ValueRightMargin;
    auto nameRect = option.rect.adjusted(LeftMargin, 0, -valueWidth - LeftMargin, 0);
    const auto elidedName =
      option.fontMetrics.elidedText(name, Qt::ElideRight, nameRect.width());

    painter->setFont(option.font);
    painter->setPen(nameColor);
    painter->drawText(nameRect, Qt::AlignVCenter | Qt::AlignLeft, elidedName);
    painter->setPen(valueColor);
    painter->drawText(
      option.rect.adjusted(0, 0, -ValueRightMargin, 0),
      Qt::AlignVCenter | Qt::AlignRight,
      value);

    painter->restore();
  }

  QSize sizeHint(
    const QStyleOptionViewItem& option, const QModelIndex& index) const override
  {
    const auto name = index.data(Qt::DisplayRole).toString();
    const auto value = index.data(Qt::EditRole).toString();
    return {
      LeftMargin + option.fontMetrics.horizontalAdvance(name)
        + option.fontMetrics.horizontalAdvance(value) + ValueRightMargin * 3,
      option.fontMetrics.height() + 2};
  }

private:
  static constexpr auto LeftMargin = 6;
  static constexpr auto ValueRightMargin = 6;
};

/** Marks a completer that offers choice options, so it opens immediately. */
constexpr auto ChoiceCompleterProperty = "tbChoiceCompleter";

} // namespace

EntityPropertyItemDelegate::EntityPropertyItemDelegate(
  EntityPropertyTable* table,
  const EntityPropertyModel* model,
  const QSortFilterProxyModel* proxyModel,
  QWidget* parent)
  : QStyledItemDelegate{parent}
  , m_table{table}
  , m_model{model}
  , m_proxyModel{proxyModel}
{
}

QWidget* EntityPropertyItemDelegate::createEditor(
  QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
  auto* editor = QStyledItemDelegate::createEditor(parent, option, index);
  if (auto* lineEdit = dynamic_cast<QLineEdit*>(editor))
  {
    setupCompletions(lineEdit, index);
  }
  return editor;
}

void EntityPropertyItemDelegate::setEditorData(
  QWidget* editor, const QModelIndex& index) const
{
  QStyledItemDelegate::setEditorData(editor, index);

  if (auto* lineEdit = dynamic_cast<QLineEdit*>(editor))
  {
    // Choice properties offer their names as a dropdown; opening it immediately makes
    // the value picker visible without typing. Other completions only open when the
    // editor's text is empty (see below).
    if (
      auto* completer = lineEdit->completer();
      completer && completer->property(ChoiceCompleterProperty).toBool())
    {
      // Delay to work around https://github.com/TrenchBroom/TrenchBroom/issues/3082
      QTimer::singleShot(0, lineEdit, [completer]() {
        completer->setCompletionPrefix("");
        completer->complete();
      });
      return;
    }

    // Delay to work around https://github.com/TrenchBroom/TrenchBroom/issues/3082
    // Briefly, when typing the first letter of the text you want to enter to open the
    // cell editor, when setEditorData() runs, the letter has not been inserted into
    // the QLineEdit yet. Opening the completion popup and then typing the letter causes
    // the editor to close, which is issue #3082 and quite annoying. Only happens on
    // Linux.
    QTimer::singleShot(0, lineEdit, [lineEdit]() {
      const auto text = lineEdit->text();
      if (text.isEmpty())
      {
        if (auto* completer = lineEdit->completer())
        {
          completer->setCompletionPrefix("");
          completer->complete();
        }
      }
    });
  }
}

void EntityPropertyItemDelegate::setupCompletions(
  QLineEdit* lineEdit, const QModelIndex& index) const
{
  if (
    const auto options = m_model->getChoiceOptions(m_proxyModel->mapToSource(index));
    !options.empty())
  {
    setupChoiceCompletions(lineEdit, options);
    return;
  }

  auto* completer = new QCompleter{getCompletions(index), lineEdit};
  completer->setCaseSensitivity(Qt::CaseInsensitive);
  completer->setModelSorting(QCompleter::CaseInsensitivelySortedModel);
  lineEdit->setCompleter(completer);

  connect(
    completer,
    QOverload<const QString&>::of(&QCompleter::activated),
    this,
    [&, lineEdit](const QString& value) {
      lineEdit->setText(value);
      m_table->finishEditing(lineEdit);
    });

  connect(lineEdit, &QLineEdit::returnPressed, this, [&, lineEdit, completer]() {
    if (completer->popup()->isVisible() && !completer->popup()->currentIndex().isValid())
    {
      m_table->finishEditing(lineEdit);
    }
  });
}

void EntityPropertyItemDelegate::setupChoiceCompletions(
  QLineEdit* lineEdit,
  const std::vector<mdl::PropertyValueTypes::ChoiceOption>& options) const
{
  // The dropdown lists the options by name; choosing one stores its value, and typing
  // the value directly keeps working because the editor itself is still a line edit.
  auto* model = new QStandardItemModel{int(options.size()), 1, lineEdit};
  for (int row = 0; row < int(options.size()); ++row)
  {
    const auto& option = options[size_t(row)];
    auto* item = new QStandardItem{QString::fromStdString(option.description)};
    item->setData(QString::fromStdString(option.value), Qt::EditRole);
    model->setItem(row, item);
  }

  auto* completer = new QCompleter{model, lineEdit};
  completer->setCaseSensitivity(Qt::CaseInsensitive);
  completer->setModelSorting(QCompleter::CaseInsensitivelySortedModel);
  completer->setCompletionRole(Qt::DisplayRole);
  completer->setProperty(ChoiceCompleterProperty, true);
  completer->popup()->setItemDelegate(new ChoiceOptionItemDelegate{completer});
  lineEdit->setCompleter(completer);

  connect(
    completer,
    QOverload<const QModelIndex&>::of(&QCompleter::activated),
    this,
    [&, lineEdit](const QModelIndex& index) {
      lineEdit->setText(index.data(Qt::EditRole).toString());
      m_table->finishEditing(lineEdit);
    });

  connect(lineEdit, &QLineEdit::returnPressed, this, [&, lineEdit, completer]() {
    if (completer->popup()->isVisible() && !completer->popup()->currentIndex().isValid())
    {
      m_table->finishEditing(lineEdit);
    }
  });
}

QStringList EntityPropertyItemDelegate::getCompletions(const QModelIndex& index) const
{
  auto completions = m_model->getCompletions(m_proxyModel->mapToSource(index));
  completions.sort(Qt::CaseInsensitive);
  return completions;
}

} // namespace tb::ui
