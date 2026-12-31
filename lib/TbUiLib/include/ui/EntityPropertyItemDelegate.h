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

#include <QStyledItemDelegate>

#include <vector>

class QLineEdit;
class QSortFilterProxyModel;

namespace tb
{
namespace mdl
{
namespace PropertyValueTypes
{
struct ChoiceOption;
} // namespace PropertyValueTypes
} // namespace mdl

namespace ui
{
class EntityPropertyModel;
class EntityPropertyTable;

class EntityPropertyItemDelegate : public QStyledItemDelegate
{
  Q_OBJECT
private:
  EntityPropertyTable* m_table;
  const EntityPropertyModel* m_model;
  const QSortFilterProxyModel* m_proxyModel;

public:
  EntityPropertyItemDelegate(
    EntityPropertyTable* table,
    const EntityPropertyModel* model,
    const QSortFilterProxyModel* proxyModel,
    QWidget* parent = nullptr);

  QWidget* createEditor(
    QWidget* parent,
    const QStyleOptionViewItem& option,
    const QModelIndex& index) const override;
  void setEditorData(QWidget* editor, const QModelIndex& index) const override;

private:
  void setupCompletions(QLineEdit* lineEdit, const QModelIndex& index) const;
  void setupChoiceCompletions(
    QLineEdit* lineEdit,
    const std::vector<mdl::PropertyValueTypes::ChoiceOption>& options) const;
  QStringList getCompletions(const QModelIndex& index) const;
};

} // namespace ui
} // namespace tb
