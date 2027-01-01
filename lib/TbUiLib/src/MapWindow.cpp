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

#include "ui/MapWindow.h"

#include <QApplication>
#include <QCheckBox>
#include <QChildEvent>
#include <QClipboard>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainterPath>
#include <QPushButton>
#include <QRegion>
#include <QResizeEvent>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QString>
#include <QStringList>
#include <QTableWidget>
#include <QTextStream>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtGlobal>

#include "base/PreferenceManager.h"
#include "gl/GlManager.h"
#include "gl/MaterialManager.h"
#include "gl/ResourceManager.h"
#include "mdl/Autosaver.h"
#include "mdl/BrushBuilder.h"
#include "mdl/BrushFace.h"
#include "mdl/BrushNode.h"
#include "mdl/EditorContext.h"
#include "mdl/Entity.h"
#include "mdl/EntityDefinition.h"
#include "mdl/EntityDefinitionManager.h"
#include "mdl/EntityDefinitionUtils.h"
#include "mdl/EntityNode.h"
#include "mdl/EntityNodeBase.h"
#include "mdl/EnvironmentConfig.h"
#include "mdl/EntityProperties.h"
#include "mdl/ExportOptions.h"
#include "mdl/GameInfo.h"
#include "mdl/Grid.h"
#include "mdl/Group.h"
#include "mdl/GroupNode.h"
#include "mdl/LayerNode.h"
#include "mdl/Map.h"
#include "mdl/MapFormat.h"
#include "mdl/Map_Assets.h"
#include "mdl/Map_Brushes.h"
#include "mdl/Map_Geometry.h"
#include "mdl/ModelUtils.h"
#include "mdl/Node.h"
#include "mdl/NodeQueries.h"
#include "mdl/PasteType.h"
#include "mdl/PatchNode.h"
#include "mdl/NodeHandleManager.h"
#include "mdl/NodeHandles.h"
#include "mdl/VisualEffect.h"
#include "mdl/WorldNode.h"
#include "prefs/Preferences.h"
#include "ui/Action.h"
#include "ui/ActionBuilder.h"
#include "ui/ActionExecutionContext.h"
#include "ui/ActionManager.h"
#include "ui/AppController.h"
#include "ui/ChoosePathTypeDialog.h"
#include "ui/ColorButton.h"
#include "ui/CommandPaletteDialog.h"
#include "ui/CompilationDialog.h"
#include "ui/CompilationRun.h"
#include "ui/Console.h"
#include "ui/CrashReporter.h"
#include "ui/EdgeTool.h"
#include "ui/EntityBrowser.h"
#include "ui/FaceInspector.h"
#include "ui/FaceTool.h"
#include "ui/FractureDialog.h"
#include "ui/GuideCapture.h"
#include "ui/PerforateDialog.h"
#include "ui/SettleDialog.h"
#include "ui/InfoPanel.h"
#include "ui/Inspector.h"
#include "ui/LaunchGameEngineDialog.h"
#include "ui/LightmapPreview.h"
#include "ui/MapCommandSurface.h"
#include "ui/MapDocument.h"
#include "ui/MapEditorController.h"
#include "ui/MapEditorView.h"
#include "ui/MapStatus.h"
#include "ui/MapView2D.h"
#include "ui/MapView3D.h"
#include "ui/MapViewBase.h"
#include "ui/MapViewLayout.h"
#include "ui/MapViewToolBox.h"
#include "ui/MapWindowManager.h"
#include "ui/ModelBrowser.h"
#include "ui/ModelBrushImporter.h"
#include "ui/ObjExportDialog.h"
#include "ui/PluginInspector.h"
#include "ui/ProjectSession.h"
#include "ui/PythonConsole.h"
#include "ui/QPathUtils.h"
#include "ui/QStringUtils.h"
#include "ui/QStyleUtils.h"
#include "ui/QVecUtils.h"
#include "ui/RecentDocuments.h"
#include "ui/RenderView.h"
#include "ui/ReplaceMaterialDialog.h"
#include "ui/RockGeneratorDialog.h"
#include "ui/SignalDelayer.h"
#include "ui/Splitter.h"
#include "ui/SwitchableMapViewContainer.h"
#include "ui/TerrainGeneratorDialog.h"
#include "ui/UnitySyncDialog.h"
#include "ui/UpdateNotifications.h"
#include "ui/VertexTool.h"
#include "ui/ViewConstants.h"
#include "ui/ViewUtils.h"
#include "ui/WadUtils.h"
#include "ui/WidgetState.h"
#include "ui/WorkbenchSurface.h"
#include "ui/WorkspaceToolPanel.h"
#include "ui/python/PythonHandleRegistry.h"
#include "ui/python/PythonPluginManifest.h"
#include "ui/python/PythonRuntime.h"
#include "ui/python/PythonScripting.h"
#include "update/Updater.h"

#include "kd/const_overload.h"
#include "kd/contracts.h"
#include "kd/k.h"
#include "kd/overload.h"
#include "kd/ranges/to.h"
#include "kd/string_format.h"
#include "kd/string_utils.h"

#include "vm/vec.h"
#include "vm/vec_io.h"

#include <fmt/format.h>
#include <fmt/std.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iomanip>
#include <iterator>
#include <map>
#include <ranges>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>


namespace tb::ui
{
namespace
{


void showModelessDialog(QDialog* dialog)
{
  // https://doc.qt.io/qt-5/qdialog.html#code-examples
  dialog->show();
  dialog->raise();
  dialog->activateWindow();
}

QString lastCompilationProfileSettingsKey(const std::string& gameName)
{
  return QString::fromLatin1("Compilation/LastProfile/%1")
    .arg(QString::fromStdString(gameName));
}

constexpr auto SpawnMasterDestinationKey = "_tb_spawn_master_destination";
constexpr auto SpawnMasterClassnameKey = "_tb_spawn_master_classname";
constexpr auto SpawnMasterTeleportTargetKey = "_tb_spawn_master_teleport_target";
constexpr auto SpawnMasterGroupKey = "_tb_spawn_master_group";
constexpr auto SpawnMasterClosetGroupName = "SpawnMasterCloset";

std::string entityPropertyOrEmpty(
  const mdl::EntityNodeBase& entityNode, const std::string& key)
{
  if (const auto* value = entityNode.entity().property(key))
  {
    return *value;
  }
  return "";
}

std::string entityPropertyOrEmpty(const mdl::Entity& entity, const std::string& key)
{
  if (const auto* value = entity.property(key))
  {
    return *value;
  }
  return "";
}

bool isSpawnMasterSourceEntity(const mdl::EntityNodeBase& entityNode)
{
  const auto& classname = entityNode.entity().classname();
  if (classname == mdl::EntityPropertyValues::WorldspawnClassname)
  {
    return false;
  }

  return classname.starts_with("trigger_") || classname == "func_button"
         || classname.find("button") != std::string::npos;
}

mdl::EntityNodeBase* selectedSpawnMasterSource(mdl::Map& map)
{
  auto sourceEntities = map.selection().allEntities();
  sourceEntities.erase(
    std::remove_if(
      std::begin(sourceEntities),
      std::end(sourceEntities),
      [](const auto* entityNode) { return !isSpawnMasterSourceEntity(*entityNode); }),
    std::end(sourceEntities));

  sourceEntities = kdl::vec_sort_and_remove_duplicates(std::move(sourceEntities));
  return sourceEntities.size() == 1u ? sourceEntities.front() : nullptr;
}

void collectTargetnames(const mdl::Node& node, std::set<std::string>& targetnames)
{
  node.accept(
    kdl::overload(
      [&](auto&& thisLambda, const mdl::WorldNode& worldNode) {
        worldNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::LayerNode& layerNode) {
        layerNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::GroupNode& groupNode) {
        groupNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::EntityNode& entityNode) {
        if (
          const auto* targetname =
            entityNode.entity().property(mdl::EntityPropertyKeys::Targetname))
        {
          if (!targetname->empty())
          {
            targetnames.insert(*targetname);
          }
        }
        entityNode.visitChildren(thisLambda);
      },
      [](const mdl::BrushNode&) {},
      [](const mdl::PatchNode&) {}));
}

std::vector<std::string> collectTargetnames(const mdl::Map& map)
{
  auto targetnames = std::set<std::string>{};
  collectTargetnames(map.worldNode(), targetnames);
  return targetnames | std::views::all | kdl::ranges::to<std::vector>();
}

void collectGroupNames(const mdl::Node& node, std::set<std::string>& groupNames)
{
  node.accept(
    kdl::overload(
      [&](auto&& thisLambda, const mdl::WorldNode& worldNode) {
        worldNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::LayerNode& layerNode) {
        layerNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::GroupNode& groupNode) {
        groupNames.insert(groupNode.group().name());
        groupNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::EntityNode& entityNode) {
        entityNode.visitChildren(thisLambda);
      },
      [](const mdl::BrushNode&) {},
      [](const mdl::PatchNode&) {}));
}

std::string nextSpawnMasterName(
  std::set<std::string>& usedNames, const std::string& prefix)
{
  for (auto index = 1; index < 1000000; ++index)
  {
    auto stream = std::ostringstream{};
    stream << prefix << "_" << std::setw(3) << std::setfill('0') << index;
    auto name = stream.str();
    if (!usedNames.contains(name))
    {
      usedNames.insert(name);
      return name;
    }
  }

  return prefix;
}

std::set<std::string> collectUsedTargetnames(const mdl::Map& map)
{
  auto usedNames = std::set<std::string>{};
  collectTargetnames(map.worldNode(), usedNames);
  return usedNames;
}

std::string defaultSpawnMasterClassname(const mdl::Map& map)
{
  const auto& definitionManager = map.entityDefinitionManager();
  const auto& definitions = definitionManager.definitions(
    mdl::EntityDefinitionType::Point, mdl::EntityDefinitionSortOrder::Name);

  const auto monsterIt = std::ranges::find_if(definitions, [](const auto* definition) {
    return definition && definition->name.starts_with("monster_");
  });
  if (monsterIt != std::end(definitions))
  {
    return (*monsterIt)->name;
  }

  const auto itemIt = std::ranges::find_if(definitions, [](const auto* definition) {
    return definition && definition->name.starts_with("item_");
  });
  if (itemIt != std::end(definitions))
  {
    return (*itemIt)->name;
  }

  return definitions.empty() ? "" : definitions.front()->name;
}

class SpawnMasterDialog : public QDialog
{
private:
  std::vector<std::string> m_targetnames;
  std::string m_selectedTargetname;
  std::string m_selectedClassname;

  QLineEdit* m_targetSearch = nullptr;
  QListWidget* m_targetList = nullptr;
  QLabel* m_selectedEntityLabel = nullptr;
  QDialogButtonBox* m_buttonBox = nullptr;

public:
  SpawnMasterDialog(
    AppController& appController,
    MapDocument& document,
    std::vector<std::string> targetnames,
    std::string initialTargetname,
    std::string initialClassname,
    QWidget* parent)
    : QDialog{parent}
    , m_targetnames{std::move(targetnames)}
    , m_selectedTargetname{std::move(initialTargetname)}
    , m_selectedClassname{std::move(initialClassname)}
  {
    setWindowTitle(tr("Spawn Master"));
    resize(780, 520);

    if (m_selectedTargetname.empty() && !m_targetnames.empty())
    {
      m_selectedTargetname = m_targetnames.front();
    }
    if (m_selectedClassname.empty())
    {
      m_selectedClassname = defaultSpawnMasterClassname(document.map());
    }

    m_targetSearch = new QLineEdit{};
    m_targetSearch->setPlaceholderText(tr("Search targetname"));

    m_targetList = new QListWidget{};
    m_targetList->setSelectionMode(QAbstractItemView::SingleSelection);

    auto* targetPanel = new QWidget{};
    auto* targetLayout = new QVBoxLayout{};
    targetLayout->setContentsMargins(0, 0, 0, 0);
    targetLayout->setSpacing(LayoutConstants::NarrowVMargin);
    targetLayout->addWidget(new QLabel{tr("Destination targetname")}, 0);
    targetLayout->addWidget(m_targetSearch, 0);
    targetLayout->addWidget(m_targetList, 1);
    targetPanel->setLayout(targetLayout);

    auto* entityBrowser = new EntityBrowser{appController, document};
    entityBrowser->setSelectedEntityDefinition(m_selectedClassname);
    m_selectedEntityLabel = new QLabel{};
    m_selectedEntityLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto* entityPanel = new QWidget{};
    auto* entityLayout = new QVBoxLayout{};
    entityLayout->setContentsMargins(0, 0, 0, 0);
    entityLayout->setSpacing(LayoutConstants::NarrowVMargin);
    entityLayout->addWidget(new QLabel{tr("Spawn entity")}, 0);
    entityLayout->addWidget(m_selectedEntityLabel, 0);
    entityLayout->addWidget(entityBrowser, 1);
    entityPanel->setLayout(entityLayout);

    auto* splitter = new QSplitter{Qt::Horizontal};
    splitter->addWidget(targetPanel);
    splitter->addWidget(entityPanel);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);

    m_buttonBox = new QDialogButtonBox{QDialogButtonBox::Ok | QDialogButtonBox::Cancel};

    auto* outerLayout = new QVBoxLayout{};
    outerLayout->addWidget(splitter, 1);
    outerLayout->addWidget(m_buttonBox, 0);
    setLayout(outerLayout);

    connect(
      m_targetSearch, &QLineEdit::textChanged, this, [this] { reloadTargetList(); });
    connect(m_targetList, &QListWidget::itemSelectionChanged, this, [this] {
      if (auto* item = m_targetList->currentItem())
      {
        m_selectedTargetname = item->data(Qt::UserRole).toString().toStdString();
      }
      updateUi();
    });
    connect(
      entityBrowser,
      &EntityBrowser::entityDefinitionSelected,
      this,
      [this](const QString& classname) {
        m_selectedClassname = classname.toStdString();
        updateUi();
      });
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    reloadTargetList();
    updateUi();
  }

  const std::string& selectedTargetname() const { return m_selectedTargetname; }
  const std::string& selectedClassname() const { return m_selectedClassname; }

private:
  void reloadTargetList()
  {
    const auto filter = m_targetSearch->text();
    const auto previousSelection = m_selectedTargetname;

    m_targetList->clear();
    for (const auto& targetname : m_targetnames)
    {
      const auto text = QString::fromStdString(targetname);
      if (filter.isEmpty() || text.contains(filter, Qt::CaseInsensitive))
      {
        auto* item = new QListWidgetItem{text};
        item->setData(Qt::UserRole, text);
        m_targetList->addItem(item);
        if (targetname == previousSelection)
        {
          item->setSelected(true);
          m_targetList->setCurrentItem(item);
        }
      }
    }

    if (!m_targetList->currentItem() && m_targetList->count() > 0)
    {
      m_targetList->setCurrentRow(0);
    }
    updateUi();
  }

  void updateUi()
  {
    m_selectedEntityLabel->setText(
      m_selectedClassname.empty()
        ? tr("No entity selected")
        : tr("Selected: %1").arg(QString::fromStdString(m_selectedClassname)));

    if (auto* okButton = m_buttonBox->button(QDialogButtonBox::Ok))
    {
      okButton->setEnabled(!m_selectedTargetname.empty() && !m_selectedClassname.empty());
    }
  }
};

void collectOccupiedBounds(const mdl::Node& node, std::vector<vm::bbox3d>& bounds)
{
  node.accept(
    kdl::overload(
      [&](auto&& thisLambda, const mdl::WorldNode& worldNode) {
        worldNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::LayerNode& layerNode) {
        layerNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::GroupNode& groupNode) {
        groupNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, const mdl::EntityNode& entityNode) {
        if (entityNode.hasChildren())
        {
          entityNode.visitChildren(thisLambda);
        }
        else
        {
          bounds.push_back(entityNode.logicalBounds());
        }
      },
      [&](const mdl::BrushNode& brushNode) {
        bounds.push_back(brushNode.logicalBounds());
      },
      [](const mdl::PatchNode&) {}));
}

bool overlapsOccupiedBounds(
  const vm::bbox3d& candidateBounds, const std::vector<vm::bbox3d>& occupiedBounds)
{
  return std::ranges::any_of(occupiedBounds, [&](const auto& bounds) {
    return candidateBounds.intersects(bounds);
  });
}

vm::bbox3d findClosetBounds(const mdl::Map& map, const mdl::EntityNodeBase& source)
{
  auto occupiedBounds = std::vector<vm::bbox3d>{};
  collectOccupiedBounds(map.worldNode(), occupiedBounds);

  const auto closetSize = vm::vec3d{256.0, 256.0, 176.0};
  const auto baseCenter = source.logicalBounds().center() + vm::vec3d{0.0, 0.0, -1000.0};
  const auto offsets = std::array{
    vm::vec3d{0.0, 0.0, 0.0},
    vm::vec3d{320.0, 0.0, 0.0},
    vm::vec3d{-320.0, 0.0, 0.0},
    vm::vec3d{0.0, 320.0, 0.0},
    vm::vec3d{0.0, -320.0, 0.0},
    vm::vec3d{320.0, 320.0, 0.0},
    vm::vec3d{-320.0, 320.0, 0.0},
    vm::vec3d{320.0, -320.0, 0.0},
    vm::vec3d{-320.0, -320.0, 0.0},
    vm::vec3d{640.0, 0.0, 0.0},
    vm::vec3d{-640.0, 0.0, 0.0},
    vm::vec3d{0.0, 640.0, 0.0},
    vm::vec3d{0.0, -640.0, 0.0},
  };

  auto fallback =
    vm::bbox3d{baseCenter - closetSize / 2.0, baseCenter + closetSize / 2.0};

  for (const auto& offset : offsets)
  {
    const auto center = baseCenter + offset;
    const auto candidateBounds =
      vm::bbox3d{center - closetSize / 2.0, center + closetSize / 2.0};
    if (
      map.worldBounds().contains(candidateBounds)
      && !overlapsOccupiedBounds(candidateBounds, occupiedBounds))
    {
      return candidateBounds;
    }
  }

  return fallback;
}

mdl::GroupNode* findGroupByName(mdl::Node& node, const std::string& groupName)
{
  if (groupName.empty())
  {
    return nullptr;
  }

  auto* result = static_cast<mdl::GroupNode*>(nullptr);
  node.accept(
    kdl::overload(
      [&](auto&& thisLambda, mdl::WorldNode& worldNode) {
        worldNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, mdl::LayerNode& layerNode) {
        layerNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, mdl::GroupNode& groupNode) {
        if (!result && groupNode.group().name() == groupName)
        {
          result = &groupNode;
          return;
        }
        groupNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, mdl::EntityNode& entityNode) {
        entityNode.visitChildren(thisLambda);
      },
      [](mdl::BrushNode&) {},
      [](mdl::PatchNode&) {}));

  return result;
}

bool addCuboidBrush(
  mdl::GroupNode& groupNode,
  const mdl::BrushBuilder& builder,
  const vm::bbox3d& bounds,
  const std::string& materialName)
{
  auto brushResult = builder.createCuboid(bounds, materialName);
  if (brushResult.is_error())
  {
    return false;
  }

  groupNode.addChild(new mdl::BrushNode{std::move(brushResult).value()});
  return true;
}

struct SpawnMasterEntry
{
  std::string destinationTargetname;
  std::string spawnClassname;
  std::string teleportTargetname;
  const mdl::EntityDefinition* spawnDefinition = nullptr;
};

bool isConfiguredSpawnMasterEntity(const mdl::Entity& entity)
{
  return !entityPropertyOrEmpty(entity, SpawnMasterDestinationKey).empty()
         && !entityPropertyOrEmpty(entity, SpawnMasterClassnameKey).empty()
         && !entityPropertyOrEmpty(entity, SpawnMasterTeleportTargetKey).empty();
}

void collectConfiguredSpawnMasterSources(
  mdl::Node& node, std::vector<mdl::EntityNodeBase*>& sources)
{
  node.accept(
    kdl::overload(
      [&](auto&& thisLambda, mdl::WorldNode& worldNode) {
        worldNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, mdl::LayerNode& layerNode) {
        layerNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, mdl::GroupNode& groupNode) {
        groupNode.visitChildren(thisLambda);
      },
      [&](auto&& thisLambda, mdl::EntityNode& entityNode) {
        if (
          isSpawnMasterSourceEntity(entityNode)
          && isConfiguredSpawnMasterEntity(entityNode.entity()))
        {
          sources.push_back(&entityNode);
        }
        entityNode.visitChildren(thisLambda);
      },
      [](mdl::BrushNode&) {},
      [](mdl::PatchNode&) {}));
}

bool makeSpawnMasterEntry(
  const mdl::Map& map, const mdl::Entity& entity, SpawnMasterEntry& entry)
{
  auto destinationTargetname = entityPropertyOrEmpty(entity, SpawnMasterDestinationKey);
  auto spawnClassname = entityPropertyOrEmpty(entity, SpawnMasterClassnameKey);
  auto teleportTargetname = entityPropertyOrEmpty(entity, SpawnMasterTeleportTargetKey);
  if (
    destinationTargetname.empty() || spawnClassname.empty() || teleportTargetname.empty())
  {
    return false;
  }

  const auto* spawnDefinition = map.entityDefinitionManager().definition(spawnClassname);
  if (!spawnDefinition || !spawnDefinition->pointEntityDefinition)
  {
    return false;
  }

  entry = SpawnMasterEntry{
    std::move(destinationTargetname),
    std::move(spawnClassname),
    std::move(teleportTargetname),
    spawnDefinition};
  return true;
}

std::vector<SpawnMasterEntry> collectSpawnMasterEntries(
  mdl::Map& map, const mdl::EntityNodeBase& editedSource, const mdl::Entity& editedEntity)
{
  auto sourceNodes = std::vector<mdl::EntityNodeBase*>{};
  collectConfiguredSpawnMasterSources(map.worldNode(), sourceNodes);

  auto entries = std::vector<SpawnMasterEntry>{};
  auto usedTeleportTargetnames = std::set<std::string>{};
  auto editedSourceWasCollected = false;

  const auto addEntity = [&](const mdl::Entity& entity) {
    auto entry = SpawnMasterEntry{};
    if (
      makeSpawnMasterEntry(map, entity, entry)
      && usedTeleportTargetnames.insert(entry.teleportTargetname).second)
    {
      entries.push_back(std::move(entry));
    }
  };

  for (auto* sourceNode : sourceNodes)
  {
    if (sourceNode == &editedSource)
    {
      editedSourceWasCollected = true;
      addEntity(editedEntity);
    }
    else
    {
      addEntity(sourceNode->entity());
    }
  }

  if (!editedSourceWasCollected)
  {
    addEntity(editedEntity);
  }

  return entries;
}

std::set<std::string> collectSpawnMasterGroupNames(mdl::Map& map)
{
  auto sourceNodes = std::vector<mdl::EntityNodeBase*>{};
  collectConfiguredSpawnMasterSources(map.worldNode(), sourceNodes);

  auto groupNames = std::set<std::string>{SpawnMasterClosetGroupName};
  for (const auto* sourceNode : sourceNodes)
  {
    auto groupName = entityPropertyOrEmpty(*sourceNode, SpawnMasterGroupKey);
    if (!groupName.empty())
    {
      groupNames.insert(std::move(groupName));
    }
  }
  return groupNames;
}

bool isLegacySpawnMasterGroupName(const std::string& groupName)
{
  constexpr auto LegacyPrefix = std::string_view{"SpawnMaster_"};
  if (!groupName.starts_with(LegacyPrefix))
  {
    return false;
  }

  const auto suffix = std::string_view{groupName}.substr(LegacyPrefix.size());
  return !suffix.empty() && std::ranges::all_of(suffix, [](const char c) {
    return c >= '0' && c <= '9';
  });
}

vm::bbox3d findSpawnMasterClosetSeedBounds(
  mdl::Map& map,
  const mdl::EntityNodeBase& source,
  const std::set<std::string>& groupNames)
{
  if (auto* group = findGroupByName(map.worldNode(), SpawnMasterClosetGroupName))
  {
    if (!group->isAncestorOf(source))
    {
      return group->logicalBounds();
    }
  }

  for (const auto& groupName : groupNames)
  {
    if (groupName == SpawnMasterClosetGroupName)
    {
      continue;
    }

    if (auto* group = findGroupByName(map.worldNode(), groupName))
    {
      if (!group->isAncestorOf(source))
      {
        return group->logicalBounds();
      }
    }
  }

  return findClosetBounds(map, source);
}

vm::bbox3d entityDefinitionBounds(const mdl::EntityDefinition& spawnDefinition)
{
  if (spawnDefinition.pointEntityDefinition)
  {
    return vm::bbox3d{spawnDefinition.pointEntityDefinition->bounds};
  }
  return vm::bbox3d{-16.0, 16.0};
}

std::unique_ptr<mdl::GroupNode> createSpawnMasterCloset(
  mdl::Map& map,
  const std::vector<SpawnMasterEntry>& entries,
  const std::string& groupName,
  const vm::bbox3d& seedBounds)
{
  if (entries.empty())
  {
    return nullptr;
  }

  auto groupNode = std::make_unique<mdl::GroupNode>(mdl::Group{groupName});
  const auto builder = mdl::BrushBuilder{map.worldNode().mapFormat(), map.worldBounds()};
  const auto wallMaterial =
    map.currentMaterialName().empty() ? "skip" : map.currentMaterialName();
  const auto triggerMaterial = "trigger";

  const auto wall = 16.0;
  const auto cellGap = 32.0;
  auto maxEntitySize = vm::vec3d{32.0, 32.0, 64.0};
  for (const auto& entry : entries)
  {
    const auto size = entityDefinitionBounds(*entry.spawnDefinition).size();
    maxEntitySize[0] = std::max(maxEntitySize[0], size[0]);
    maxEntitySize[1] = std::max(maxEntitySize[1], size[1]);
    maxEntitySize[2] = std::max(maxEntitySize[2], size[2]);
  }

  const auto cellSize = vm::vec3d{
    std::max(224.0, maxEntitySize[0] + 64.0),
    std::max(224.0, maxEntitySize[1] + 64.0),
    std::max(144.0, maxEntitySize[2] + 48.0)};
  const auto columnCount = std::max<size_t>(
    1u, static_cast<size_t>(std::ceil(std::sqrt(double(entries.size())))));
  const auto rowCount = (entries.size() + columnCount - 1u) / columnCount;
  const auto innerSize = vm::vec3d{
    double(columnCount) * cellSize[0] + double(columnCount - 1u) * cellGap,
    double(rowCount) * cellSize[1] + double(rowCount - 1u) * cellGap,
    cellSize[2]};
  const auto closetBounds =
    vm::bbox3d{seedBounds.min, seedBounds.min + innerSize + vm::vec3d{wall * 2.0}};
  const auto innerMin = closetBounds.min + vm::vec3d{wall, wall, wall};
  const auto innerMax = closetBounds.max - vm::vec3d{wall, wall, wall};

  const auto floor = vm::bbox3d{
    closetBounds.min,
    vm::vec3d{closetBounds.max.x(), closetBounds.max.y(), innerMin.z()}};
  const auto ceiling = vm::bbox3d{
    vm::vec3d{closetBounds.min.x(), closetBounds.min.y(), innerMax.z()},
    closetBounds.max};
  const auto leftWall = vm::bbox3d{
    vm::vec3d{closetBounds.min.x(), closetBounds.min.y(), innerMin.z()},
    vm::vec3d{innerMin.x(), closetBounds.max.y(), innerMax.z()}};
  const auto rightWall = vm::bbox3d{
    vm::vec3d{innerMax.x(), closetBounds.min.y(), innerMin.z()},
    vm::vec3d{closetBounds.max.x(), closetBounds.max.y(), innerMax.z()}};
  const auto frontWall = vm::bbox3d{
    vm::vec3d{innerMin.x(), closetBounds.min.y(), innerMin.z()},
    vm::vec3d{innerMax.x(), innerMin.y(), innerMax.z()}};
  const auto backWall = vm::bbox3d{
    vm::vec3d{innerMin.x(), innerMax.y(), innerMin.z()},
    vm::vec3d{innerMax.x(), closetBounds.max.y(), innerMax.z()}};

  for (const auto& brushBounds :
       {floor, ceiling, leftWall, rightWall, frontWall, backWall})
  {
    if (!addCuboidBrush(*groupNode, builder, brushBounds, wallMaterial))
    {
      return nullptr;
    }
  }

  for (size_t i = 0; i < entries.size(); ++i)
  {
    const auto& entry = entries[i];
    const auto column = i % columnCount;
    const auto row = i / columnCount;
    const auto cellMin = innerMin
                         + vm::vec3d{
                           double(column) * (cellSize[0] + cellGap),
                           double(row) * (cellSize[1] + cellGap),
                           0.0};
    const auto cellMax = cellMin + cellSize;
    const auto cellBounds = vm::bbox3d{cellMin, cellMax};

    auto teleportEntity = mdl::Entity{{
      {mdl::EntityPropertyKeys::Classname, "trigger_teleport"},
      {mdl::EntityPropertyKeys::Targetname, entry.teleportTargetname},
      {mdl::EntityPropertyKeys::Target, entry.destinationTargetname},
    }};
    auto* teleportNode = new mdl::EntityNode{std::move(teleportEntity)};
    auto teleportBrushResult = builder.createCuboid(cellBounds, triggerMaterial);
    if (teleportBrushResult.is_error())
    {
      delete teleportNode;
      return nullptr;
    }
    teleportNode->addChild(new mdl::BrushNode{std::move(teleportBrushResult).value()});
    groupNode->addChild(teleportNode);

    auto spawnEntity =
      mdl::Entity{{{mdl::EntityPropertyKeys::Classname, entry.spawnClassname}}};
    if (map.worldNode().entityPropertyConfig().setDefaultProperties)
    {
      mdl::setDefaultProperties(
        *entry.spawnDefinition, spawnEntity, mdl::SetDefaultPropertyMode::SetAll);
    }

    const auto definitionBounds = entityDefinitionBounds(*entry.spawnDefinition);
    const auto cellCenter = cellBounds.center();
    const auto entityOrigin = vm::vec3d{
      cellCenter.x() - definitionBounds.center().x(),
      cellCenter.y() - definitionBounds.center().y(),
      cellMin.z() - definitionBounds.min.z()};
    spawnEntity.setOrigin(entityOrigin);
    groupNode->addChild(new mdl::EntityNode{std::move(spawnEntity)});
  }


  return groupNode;
}

bool configureSpawnMaster(
  mdl::Map& map,
  mdl::EntityNodeBase& source,
  const std::string& destinationTargetname,
  const std::string& spawnClassname)
{
  const auto* spawnDefinition = map.entityDefinitionManager().definition(spawnClassname);
  if (!spawnDefinition || !spawnDefinition->pointEntityDefinition)
  {
    return false;
  }

  auto usedTargetnames = collectUsedTargetnames(map);
  auto teleportTargetname = entityPropertyOrEmpty(source, SpawnMasterTeleportTargetKey);
  if (teleportTargetname.empty())
  {
    teleportTargetname = nextSpawnMasterName(usedTargetnames, "sm_teleport");
  }

  auto usedGroupNames = std::set<std::string>{};
  collectGroupNames(map.worldNode(), usedGroupNames);

  auto groupName = entityPropertyOrEmpty(source, SpawnMasterGroupKey);
  if (groupName.empty())
  {
    groupName = nextSpawnMasterName(usedGroupNames, "SpawnMaster");
  }

  auto sourceEntity = source.entity();
  sourceEntity.addOrUpdateProperty(mdl::EntityPropertyKeys::Target, teleportTargetname);
  sourceEntity.addOrUpdateProperty(SpawnMasterDestinationKey, destinationTargetname);
  sourceEntity.addOrUpdateProperty(SpawnMasterClassnameKey, spawnClassname);
  sourceEntity.addOrUpdateProperty(SpawnMasterTeleportTargetKey, teleportTargetname);
  sourceEntity.addOrUpdateProperty(SpawnMasterGroupKey, SpawnMasterClosetGroupName);

  auto& parent = mdl::parentForNodes(map, {&source});
  auto groupNamesToRemove = collectSpawnMasterGroupNames(map);
  groupNamesToRemove.insert(groupName);
  groupNamesToRemove.insert(SpawnMasterClosetGroupName);
  for (const auto& usedGroupName : usedGroupNames)
  {
    if (isLegacySpawnMasterGroupName(usedGroupName))
    {
      groupNamesToRemove.insert(usedGroupName);
    }
  }

  const auto closetSeedBounds =
    findSpawnMasterClosetSeedBounds(map, source, groupNamesToRemove);
  auto spawnEntries = collectSpawnMasterEntries(map, source, sourceEntity);
  auto closet = createSpawnMasterCloset(
    map, spawnEntries, SpawnMasterClosetGroupName, closetSeedBounds);
  if (!closet)
  {
    return false;
  }

  auto transaction = mdl::Transaction{map, "Spawn Master"};

  auto groupsToRemove = std::vector<mdl::Node*>{};
  for (const auto& groupNameToRemove : groupNamesToRemove)
  {
    if (auto* group = findGroupByName(map.worldNode(), groupNameToRemove))
    {
      if (
        !group->isAncestorOf(source)
        && std::ranges::find(groupsToRemove, group) == std::end(groupsToRemove))
      {
        groupsToRemove.push_back(group);
      }
    }
  }

  if (!groupsToRemove.empty())
  {
    mdl::removeNodes(map, groupsToRemove);
  }

  if (!mdl::updateNodeContents(
        map,
        "Configure Spawn Master",
        {{&source, mdl::NodeContents{std::move(sourceEntity)}}}))
  {
    transaction.cancel();
    return false;
  }

  if (mdl::addNodes(map, {{&parent, {closet.release()}}}).empty())
  {
    transaction.cancel();
    return false;
  }

  return transaction.commit();
}

} // namespace

using namespace std::chrono_literals;

MapWindow::MapWindow(
  AppController& appController,
  std::shared_ptr<MapDocument> document,
  std::shared_ptr<ProjectSession> project,
  const bool embedded)
  : m_appController{appController}
  , m_document{std::move(document)}
  , m_project{std::move(project)}
  , m_embedded{embedded}
  , m_lastInputTime{std::chrono::system_clock::now()}
  , m_autosaveTimer{new QTimer{this}}
  , m_updateTitleSignalDelayer{new SignalDelayer{500ms, this}}
  , m_updateActionStateSignalDelayer{new SignalDelayer{this}}
{
  contract_pre(m_document != nullptr);

  setAttribute(Qt::WA_DeleteOnClose, !embedded);
  setObjectName("MapWindow");

  installEventFilter(this);

  createGui();
  if (!embedded)
  {
    createMenus();
    createToolBar();
    createStatusBar();
    connectUpdateNotifications(m_editor->notifications(), m_appController.updater());
  }
  if (embedded)
  {
    m_commands->setShortcutsEnabled(false);
  }

  updateShortcuts();
  updateActionState();
  updateUndoRedoActions();
  loadLastCompilationProfileName();
  // The grid combo is created before the observers are connected.
  updateToolBarWidgets();

  m_document->setTargetLogger(m_console);

  m_autosaveTimer->start(1000);

  connectObservers();
  bindEvents();
  if (m_project)
    connect(
      m_project.get(),
      &ProjectSession::stateChanged,
      this,
      &MapWindow::updateTitleDelayed);

  toolBox().lightmapPreview().setProjectInfoProvider(
    [this](const std::filesystem::path& scratchDirectory)
      -> Result<std::optional<ProjectCompileInfo>> {
      auto project = m_project ? m_project : m_appController.projectFor(*m_document);
      if (!project)
        return std::optional<ProjectCompileInfo>{};
      const auto assetId = project->assetFor(*m_document);
      if (!assetId)
        return Error{"The open map is not registered with its project."};
      const auto asset = project->store().findAsset(*assetId);
      if (asset.is_error())
        return std::get<Error>(asset.error());
      if (!asset.value())
        return Error{"The open project map is missing."};
      const auto path = scratchDirectory / "preview.tbproj";
      if (const auto copied = project->writeLightmapPreviewProject(*assetId, path);
          copied.is_error())
        return std::get<Error>(copied.error());
      auto mapName = asset.value()->displayName;
      if (mapName.empty())
        mapName = std::filesystem::path{asset.value()->publishPath}.stem().string();
      return std::optional{ProjectCompileInfo{path, std::move(mapName)}};
    });


  setAcceptDrops(true);

  const auto defaultPluginPaths = QString::fromStdString(
    PreferenceManager::instance().get(Preferences::DefaultPluginPaths));
  if (!defaultPluginPaths.isEmpty())
  {
    const auto paths = defaultPluginPaths.split('|', Qt::SkipEmptyParts);
    QTimer::singleShot(0, this, [this, paths]() {
      for (const auto& pathStr : paths)
      {
        const auto path = pathFromQString(pathStr);
        if (std::filesystem::exists(path))
        {
          PythonScripting::instance().runScript(*this, path);
        }
      }
    });
  }

  reloadPythonPlugins();

  // act as if the document was loaded to update the UI
  m_document->documentWasLoadedNotifier();
}

MapWindow::~MapWindow()
{
  if (m_project && !documentRetainedByProject())
    m_project->unregisterDocument(*m_document);
  for (auto* view : findChildren<MapView3D*>())
  {
    view->stopPlayMode();
  }

  m_pythonPluginManager.unloadPlugins(*this);
  PythonRuntime::instance().cleanupDocument(*this);
  disconnect(qApp, &QApplication::focusChanged, this, &MapWindow::focusChange);

  // Stop the autosave timer
  m_autosaveTimer->stop();

  // Search for a RenderView (QOpenGLWindow subclass) and make it current in order to
  // allow for calling OpenGL methods in destructors.
  auto* renderView = findChild<RenderView*>();
  if (renderView)
  {
    renderView->makeCurrent();
  }

  // The MapDocument's CachingLogger has a pointer to m_console, which
  // is about to be destroyed (DestroyChildren()). Clear the pointer
  // so we don't try to log to a dangling pointer (#1885).
  m_document->setTargetLogger(nullptr);

  m_mapView->toolBox().deactivateCurrentTool();

  m_notifierConnection.disconnect();
  removeRecentDocumentsMenu();
  emit toolPanelsAboutToBeDestroyed();

  // The order of deletion here is important because both the document and the children
  // need the context manager (and its embedded VBO) to clean up their resources.

  // Destroy the children first because they might still access document resources.
  // The children must be deleted in reverse order!
  const auto children = this->children();
  qDeleteAll(std::rbegin(children), std::rend(children));

  // let's trigger a final autosave before releasing the document
  m_document->triggerAutosave();
  m_document.reset();

  // FIXME: m_contextManager is deleted via smart pointer; it may release openGL resources
  // in its destructor
}

bool MapWindow::documentRetainedByProject() const
{
  if (!m_project)
    return false;
  const auto assetId = m_project->assetFor(*m_document);
  return assetId && m_project->retainedDocument(*assetId) != nullptr;
}

MapEditorView& MapWindow::editorView() const
{
  return *m_editor;
}

void MapWindow::positionOnScreen(QWidget* reference)
{
  if (!m_embedded)
  {
    restoreWidgetGeometry(this);
    restoreWidgetState(this);
  }
  if (reference)
  {
    const auto offset = QApplication::style()->pixelMetric(QStyle::PM_TitleBarHeight);
    move(reference->window()->pos() + QPoint(offset, offset));
  }
}

const std::shared_ptr<ProjectSession>& MapWindow::project() const
{
  return m_project;
}

std::shared_ptr<MapDocument> MapWindow::documentHandle() const
{
  return m_document;
}

const MapDocument& MapWindow::document() const
{
  return *m_document;
}

MapDocument& MapWindow::document()
{
  return KDL_CONST_OVERLOAD(document());
}

const MapViewToolBox& MapWindow::toolBox() const
{
  return m_mapView->toolBox();
}

MapViewToolBox& MapWindow::toolBox()
{
  return KDL_CONST_OVERLOAD(toolBox());
}

Logger& MapWindow::logger() const
{
  return *m_console;
}

Logger& MapWindow::pythonLogger() const
{
  return m_pythonConsole != nullptr ? *m_pythonConsole : logger();
}

QAction* MapWindow::findAction(const std::filesystem::path& path)
{
  const auto& actionManager = m_appController.actionManager();
  auto& actionsMap = actionManager.actionsMap();
  if (const auto iAction = actionsMap.find(path); iAction != std::end(actionsMap))
  {
    const auto& action = iAction->second;
    if (m_embedded)
      return &m_commands->actionFor(action, *this);
    if (auto* qAction = m_commands->findAction(action))
    {
      return qAction;
    }
  }
  return nullptr;
}

void MapWindow::updateTitle()
{
  const auto& map = m_document->map();
  setWindowModified(m_project ? m_project->modified() : map.modified());
  setWindowTitle(
    m_project
      ? tr("%1 — %2[*] - TrenchBroom")
          .arg(pathAsQString(map.filename()), pathAsQString(m_project->path().filename()))
      : tr("%1[*] - TrenchBroom").arg(pathAsQString(map.filename())));
  setWindowFilePath(pathAsQPath(m_project ? m_project->path() : map.path()));
}

void MapWindow::updateTitleDelayed()
{
  m_updateTitleSignalDelayer->queueSignal();
}

void MapWindow::createMenus()
{
  auto createMenuResult = m_commands->populateMenuBar(*menuBar());

  m_recentDocumentsMenu = createMenuResult.recentDocumentsMenu;
  m_undoAction = createMenuResult.undoAction;
  m_redoAction = createMenuResult.redoAction;
  m_rerunAction = createMenuResult.rerunAction;

  addRecentDocumentsMenu();
  auto* workspaceMenu = menuBar()->addMenu(tr("Workspace"));
  workspaceMenu->addAction(tr("Reset Layout"), this, [this]() {
    m_editor->resetLayout();
    m_tools->resetLayout();
  });
}

void MapWindow::updateShortcuts()
{
  m_commands->updateShortcuts();
  m_inspector->updateShortcuts();
  emit commandStateChanged();
}

void MapWindow::updateActionState()
{
  m_commands->updateActionState();
  emit commandStateChanged();
}

void MapWindow::updateActionStateDelayed()
{
  m_updateActionStateSignalDelayer->queueSignal();
}

void MapWindow::setCommandToolBar(QToolBar& toolbar)
{
  m_toolBar = &toolbar;
  connect(
    m_toolBar, &QToolBar::visibilityChanged, this, [this]() { updateActionState(); });
}

void MapWindow::refreshCommandSurface(MapCommandSurface& commands)
{
  commands.updateActionState();
  commands.updateHistoryActions(m_document->map());
  if (auto* action = commands.rerunAction())
  {
    action->setText(
      m_lastCompilationProfileName
        ? tr("Re-run \"%1\"...")
            .arg(QString::fromStdString(*m_lastCompilationProfileName))
        : tr("Re-run compilation..."));
  }
}

void MapWindow::updateUndoRedoActions()
{
  m_commands->updateHistoryActions(m_document->map());
  emit commandStateChanged();
}

void MapWindow::addRecentDocumentsMenu()
{
  m_appController.recentDocuments().addMenu(*m_recentDocumentsMenu);
}

void MapWindow::removeRecentDocumentsMenu()
{
  if (m_recentDocumentsMenu)
    m_appController.recentDocuments().removeMenu(*m_recentDocumentsMenu);
}

void MapWindow::updateRecentDocumentsMenu()
{
  if (m_project)
  {
    m_appController.recentDocuments().updatePath(m_project->path());
    return;
  }
  const auto& map = m_document->map();
  const auto path = map.path();
  if (path.is_absolute())
  {
    m_appController.recentDocuments().updatePath(path);
  }
}

void MapWindow::createGui()
{
  // Opt-in timing for the UI construction path (set TB_TIMING=1 when profiling).
  const auto timeCreateGui = qEnvironmentVariableIsSet("TB_TIMING");
  auto createGuiTimer = QElapsedTimer{};
  if (timeCreateGui)
  {
    createGuiTimer.start();
  }

  setWindowIconTB(this);
  setWindowTitle("ReyondBroom");

  m_editor = new MapEditorView{m_appController, document()};
  if (m_embedded)
  {
    setCentralWidget(m_editor);
  }

  // The view owns the workbench widgets; the window borrows them to route its commands.
  m_mapView = m_editor->mapView();
  m_editor->toolBox().setActionContextFactory([this](MapViewBase* view) {
    return ActionExecutionContext{m_appController, this, view};
  });

  // SwitchableMapViewContainer should have constructed a MapViewBase
  contract_assert(m_editor->currentMapViewBase());

  m_infoPanel = m_editor->infoPanel();
  m_inspector = m_editor->inspector();
  m_editor->currentMapViewBase()->setFocus();
  if (!m_embedded)
  {
    m_tools = new WorkspaceToolPanel{WorkspaceKind::Map, m_editor, m_infoPanel, this};
    m_tools->registerMapEditor(*m_editor);
    m_tools->setMapEditor(m_editor);
    setCentralWidget(m_tools);
    connect(this, &MapWindow::toolPanelsAboutToBeDestroyed, m_tools, [this]() {
      m_tools->unregisterMapEditor(*m_editor);
    });
    connect(
      m_editor,
      &MapEditorView::infoPanelPageRequested,
      m_tools,
      &WorkspaceToolPanel::showInfoPage);
    connect(
      m_editor,
      &MapEditorView::infoPanelToggleRequested,
      m_tools,
      &WorkspaceToolPanel::toggle);
    connect(m_editor, &MapEditorView::entityBrowserRequested, this, [this] {
      m_tools->showContent();
      if (auto* browser = m_infoPanel->findChild<ModelBrowser*>())
        browser->showEntityBrowser();
    });
  }
  m_console = m_infoPanel->console();
  m_pythonConsole = m_infoPanel->pythonConsole();

  m_pythonConsole->setCommandExecutor([this](const std::string& source) {
    PythonScripting::instance().runConsoleCommand(*this, source);
  });
  m_pythonConsole->setCompletionRootProvider([this](const std::string_view name) {
    return PythonScripting::instance().consoleCompletionRoot(*this, name);
  });

  m_commands = std::make_unique<MapCommandSurface>(m_appController, [this]() {
    return ActionExecutionContext{m_appController, this, currentMapViewBase()};
  });

  if (timeCreateGui)
  {
    const auto path = QStandardPaths::writableLocation(QStandardPaths::TempLocation)
                      + QStringLiteral("/tb-create-gui-timing.log");
    auto file = QFile{path};
    if (file.open(QIODevice::Append | QIODevice::Text))
    {
      QTextStream{&file}
        << QStringLiteral("MapWindow::createGui %1 ms\n").arg(createGuiTimer.elapsed());
    }
  }
}

void MapWindow::createToolBar()
{
  m_toolBar = addToolBar("Toolbar");
  m_toolBar->setObjectName("MapWindowToolBar");
  m_toolBar->setFloatable(false);
  m_toolBar->setMovable(false);
  // Keep toolbar icons compact and aligned with the shared application style metric.
  m_toolBar->setIconSize(QSize(20, 20));

  m_commands->populateToolBar(*m_toolBar);

  static constexpr const char* CustomToolActions[] = {
    "Menu/Edit/Tools/Polygon Cut Tool",
    "Menu/Edit/Tools/Polygon Spawn Tool",
    "Menu/Edit/Tools/Generate Terrain",
    "Menu/Edit/Tools/Generate Rock",
    "Menu/Edit/Tools/Grid Rotation",
    "Menu/View/Preview Quake Lighting",
    "Menu/Edit/Tools/Symmetry Tool",
    "Menu/Edit/Tools/Bevel Tool",
    "Menu/Edit/Tools/Inset Tool",
    "Menu/Edit/Tools/Spin Tool",
    "Menu/Edit/Tools/Sculpt Tool",
    "Menu/Edit/Tools/Array Tool",
    "Menu/Edit/Tools/Subdivision Tool",
    "Menu/Edit/Tools/Bezier Bend Tool",
    "Menu/Edit/Tools/Spawn Master",
  };

  for (const auto* actionPath : CustomToolActions)
  {
    if (auto* action = findAction(actionPath))
    {
      m_toolBar->removeAction(action);
    }
  }

  m_autoSnapVerticesToInteger =
    QSettings{}.value("MapWindow/AutoSnapVerticesToInteger", false).toBool();
  m_autoSnapVerticesToIntegerButton = new QToolButton{};
  m_autoSnapVerticesToIntegerButton->setObjectName("MapWindow_AutoSnapVerticesToInteger");
  m_autoSnapVerticesToIntegerButton->setText(tr("Snap Int"));
  m_autoSnapVerticesToIntegerButton->setToolTip(
    tr("Automatically snap selected brush vertices to integer coordinates after edits"));
  m_autoSnapVerticesToIntegerButton->setCheckable(true);
  m_autoSnapVerticesToIntegerButton->setAutoRaise(true);
  m_autoSnapVerticesToIntegerButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
  m_autoSnapVerticesToIntegerButton->setStyleSheet(
    "QToolButton:checked { background-color: palette(highlight); color: "
    "palette(highlighted-text); }");
  m_autoSnapVerticesToIntegerButton->setChecked(m_autoSnapVerticesToInteger);
  connect(
    m_autoSnapVerticesToIntegerButton,
    &QToolButton::toggled,
    this,
    [this](const bool checked) {
      m_autoSnapVerticesToInteger = checked;
      QSettings{}.setValue("MapWindow/AutoSnapVerticesToInteger", checked);
      statusBar()->showMessage(
        checked ? tr("Auto snap vertices to integer enabled")
                : tr("Auto snap vertices to integer disabled"),
        3000);
      if (checked)
      {
        applyAutoSnapVerticesToInteger();
      }
    });

  m_toolBar->addWidget(m_autoSnapVerticesToIntegerButton);
  m_gridChoice = new QComboBox{};
  m_gridChoice->setObjectName("MapWindow_GridChoice");
  for (int i = mdl::Grid::MinSize; i <= mdl::Grid::MaxSize; ++i)
  {
    const auto gridSize = mdl::Grid::actualSize(i);
    const auto gridSizeStr = tr("Grid %1").arg(QString::number(gridSize, 'g'));
    m_gridChoice->addItem(gridSizeStr, QVariant(i));
  }

  m_toolBar->addWidget(m_gridChoice);
  m_toolBar->addSeparator();

  for (const auto* actionPath : CustomToolActions)
  {
    if (auto* action = findAction(actionPath))
    {
      m_toolBar->addAction(action);
    }
  }
}

void MapWindow::updateToolBarWidgets()
{
  const auto& map = m_document->map();
  const auto& grid = map.grid();
  const auto sizeIndex = grid.size() - mdl::Grid::MinSize;
  if (m_gridChoice != nullptr)
  {
    m_gridChoice->setCurrentIndex(sizeIndex);
  }
  if (m_autoSnapVerticesToIntegerButton != nullptr)
  {
    const auto blocker = QSignalBlocker{m_autoSnapVerticesToIntegerButton};
    m_autoSnapVerticesToIntegerButton->setChecked(m_autoSnapVerticesToInteger);
  }
}

void MapWindow::applyAutoSnapVerticesToInteger()
{
  if (!m_autoSnapVerticesToInteger || m_applyingAutoSnapVerticesToInteger)
  {
    return;
  }

  auto& map = m_document->map();
  if (map.hasOpenTransaction() || map.selection().allBrushes().empty())
  {
    return;
  }

  m_applyingAutoSnapVerticesToInteger = true;
  snapVertices(map, 1.0);
  m_applyingAutoSnapVerticesToInteger = false;
}

void MapWindow::createStatusBar()
{
  auto* status = new MapStatus{false, this};
  status->setDocument(m_document);
  auto* statusSurface = new QWidget{m_tools};
  auto* layout = new QHBoxLayout{statusSurface};
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(status, 1);
  m_tools->addStatusWidget(statusSurface);
}

void MapWindow::reloadPythonPlugins()
{
  m_pythonPluginManager.unloadPlugins(*this);

  const auto pluginDirectories =
    PreferenceManager::instance().get(Preferences::PythonPluginDirectories);
  m_pythonPluginManager.reload(splitPythonPluginDirectories(pluginDirectories));

  if (!pluginDirectories.empty())
  {
    QTimer::singleShot(0, this, [this]() { m_pythonPluginManager.loadPlugins(*this); });
  }
}

void MapWindow::connectObservers()
{
  auto& prefs = PreferenceManager::instance();
  m_notifierConnection +=
    prefs.preferenceDidChangeNotifier.connect(this, &MapWindow::preferenceDidChange);

  auto& resourceManager = m_appController.glManager().resourceManager();
  m_notifierConnection += resourceManager.resourcesWereProcessedNotifier.connect(
    this, &MapWindow::resourcesWereProcessed);

  m_notifierConnection +=
    m_document->documentWasLoadedNotifier.connect(this, &MapWindow::documentWasLoaded);
  m_notifierConnection +=
    m_document->documentWasSavedNotifier.connect(this, &MapWindow::documentWasSaved);

  m_notifierConnection +=
    m_document->pointFileWasLoadedNotifier.connect(this, &MapWindow::pointFileDidChange);
  m_notifierConnection += m_document->pointFileWasUnloadedNotifier.connect(
    this, &MapWindow::pointFileDidChange);
  m_notifierConnection += m_document->portalFileWasLoadedNotifier.connect(
    this, &MapWindow::portalFileDidChange);
  m_notifierConnection += m_document->portalFileWasUnloadedNotifier.connect(
    this, &MapWindow::portalFileDidChange);

  m_notifierConnection += m_document->modificationStateDidChangeNotifier.connect(
    this, &MapWindow::mapModificationStateDidChange);
  m_notifierConnection +=
    m_document->selectionDidChangeNotifier.connect(this, &MapWindow::selectionDidChange);
  m_notifierConnection +=
    m_document->nodesWillBeRemovedNotifier.connect([](const auto& nodes) {
      const auto removedNodes = mdl::collectNodesAndDescendants(nodes);
      auto& registry = PythonHandleRegistry::instance();
      registry.invalidateNodeLifetimes(removedNodes);
    });
  m_notifierConnection += m_document->triggerVisualEffectNotifier.connect(
    this, &MapWindow::triggerVisualEffect);

  m_notifierConnection +=
    m_document->transactionDoneNotifier.connect(this, &MapWindow::transactionDone);
  m_notifierConnection +=
    m_document->transactionUndoneNotifier.connect(this, &MapWindow::transactionUndone);

  m_notifierConnection +=
    m_document->gridDidChangeNotifier.connect(this, &MapWindow::gridDidChange);

  m_notifierConnection +=
    m_mapView->toolBox().toolActivatedNotifier.connect(this, &MapWindow::toolActivated);
  m_notifierConnection += m_mapView->toolBox().baseToolDidChangeNotifier.connect(
    this, &MapWindow::updateActionState);
  m_notifierConnection += m_mapView->toolBox().toolDeactivatedNotifier.connect(
    this, &MapWindow::toolDeactivated);
  m_notifierConnection += m_mapView->toolBox().toolHandleSelectionChangedNotifier.connect(
    this, &MapWindow::toolHandleSelectionChanged);
}

void MapWindow::documentWasLoaded()
{
  updateTitle();
  updateActionState();
  updateUndoRedoActions();
  updateRecentDocumentsMenu();
  loadLastCompilationProfileName();
  // Loading a map replaces the grid, but does not report a grid change.
  updateToolBarWidgets();
  PythonRuntime::instance().emitEvent("document_loaded", *this, false);
}

void MapWindow::showCommandPalette()
{
  auto selectedActionPath = std::optional<std::filesystem::path>{};
  {
    auto context = ActionExecutionContext{m_appController, this, currentMapViewBase()};
    auto dialog = CommandPaletteDialog{
      m_appController.actionManager(),
      context,
      std::filesystem::path{"Menu/View/Command Palette..."},
      this};

    if (dialog.exec() == QDialog::Accepted)
    {
      selectedActionPath = dialog.selectedActionPath();
    }
  }

  if (!selectedActionPath)
  {
    return;
  }

  const auto& actionsMap = m_appController.actionManager().actionsMap();
  if (const auto it = actionsMap.find(*selectedActionPath); it != std::end(actionsMap))
  {
    auto executeContext =
      ActionExecutionContext{m_appController, this, currentMapViewBase()};
    it->second.execute(executeContext);
  }
}

void MapWindow::documentWasSaved()
{
  updateTitle();
  updateActionState();
  updateUndoRedoActions();
  updateRecentDocumentsMenu();
  PythonRuntime::instance().emitEvent("document_saved", *this, false);
}

void MapWindow::mapModificationStateDidChange()
{
  updateTitleDelayed();
}

void MapWindow::transactionDone(
  const std::string& name, const bool, const bool isModification)
{
  QTimer::singleShot(0, this, [this]() {
    // FIXME: Delaying this with QTimer::singleShot is a hack to work around the lack of
    // a notification that's called _after_ the CommandProcessor undo/redo stacks are
    // modified.
    //
    // The current transactionDoneNotifier is called after the transaction executes, but
    // before it's pushed onto the undo stack, but we need to read the undo stack in
    // updateUndoRedoActions(), so this QTimer::singleShot is needed for now.
    updateUndoRedoActions();
  });

  if (
    isModification && name != "Snap Brush Vertices"
    && !m_applyingAutoSnapVerticesToInteger)
  {
    QTimer::singleShot(0, this, [this]() { applyAutoSnapVerticesToInteger(); });
  }
}

void MapWindow::transactionUndone(const std::string&, const bool, const bool)
{
  QTimer::singleShot(0, this, [this]() {
    // FIXME: see MapWindow::transactionDone
    updateUndoRedoActions();
  });
}

void MapWindow::preferenceDidChange(const std::filesystem::path& path)
{
  if (path == Preferences::MapViewLayout.path)
  {
    m_mapView->switchToMapView(
      static_cast<MapViewLayout>(pref(Preferences::MapViewLayout)));
  }
  else if (path == Preferences::PythonPluginDirectories.path)
  {
    reloadPythonPlugins();
  }

  updateShortcuts();
  updateActionStateDelayed();
}

void MapWindow::resourcesWereProcessed(const std::vector<gl::ResourceId>&)
{
  updateActionState();
}

void MapWindow::gridDidChange()
{
  updateActionStateDelayed();
  updateToolBarWidgets();
}

void MapWindow::toolActivated(Tool&)
{
  updateActionStateDelayed();
}

void MapWindow::toolDeactivated(Tool&)
{
  updateActionStateDelayed();
}

void MapWindow::toolHandleSelectionChanged(Tool&)
{
  updateActionStateDelayed();
}

void MapWindow::selectionDidChange(const mdl::SelectionChange&)
{
  updateActionStateDelayed();
  PythonRuntime::instance().emitEvent("selection_changed", *this, false);
}

void MapWindow::triggerVisualEffect(const mdl::VisualEffect visualEffect)
{
  switch (visualEffect)
  {
  case mdl::VisualEffect::FlashSelection:
    m_mapView->flashSelection();
    break;
  }
}

void MapWindow::pointFileDidChange()
{
  updateActionStateDelayed();
}

void MapWindow::portalFileDidChange()
{
  updateActionStateDelayed();
}

void MapWindow::bindEvents()
{
  // Restoring the workspace can change panel visibility during createGui(),
  // before the command surface exists. Bind after construction's initial refresh.
  connect(
    m_editor,
    &MapEditorView::infoPanelVisibilityChanged,
    this,
    &MapWindow::updateActionState);
  connect(m_autosaveTimer, &QTimer::timeout, this, &MapWindow::triggerAutosave);
  connect(qApp, &QApplication::focusChanged, this, &MapWindow::focusChange);
  if (m_gridChoice != nullptr)
  {
    connect(
      m_gridChoice,
      QOverload<int>::of(&QComboBox::activated),
      this,
      [this](const int index) { setGridSize(index + mdl::Grid::MinSize); });
  }
  connect(QApplication::clipboard(), &QClipboard::dataChanged, this, [this]() {
    // update the "Paste" menu items
    this->updateActionState();
  });
  if (m_toolBar)
    connect(
      m_toolBar, &QToolBar::visibilityChanged, this, [this](const bool /* visible */) {
        // update the "Toggle Toolbar" menu item
        this->updateActionState();
      });

  connect(
    m_updateTitleSignalDelayer,
    &SignalDelayer::processSignal,
    this,
    &MapWindow::updateTitle);
  connect(
    m_updateActionStateSignalDelayer,
    &SignalDelayer::processSignal,
    this,
    &MapWindow::updateActionState);
}

bool MapWindow::saveDocument()
{
  auto& map = m_document->map();

  if (map.persistent())
  {
    const auto startTime = std::chrono::high_resolution_clock::now();
    return map.save() | kdl::transform([&]() {
             const auto endTime = std::chrono::high_resolution_clock::now();

             logger().info() << "Saved " << map.path() << " in "
                             << std::chrono::duration_cast<std::chrono::milliseconds>(
                                  endTime - startTime)
                                  .count()
                             << "ms";
           })
           | kdl::transform_error([&](const auto& e) {
               QMessageBox::critical(
                 this,
                 "",
                 QString::fromStdString(
                   fmt::format("Error while saving {}: {}", map.path(), e.msg)),
                 QMessageBox::Ok);
             })
           | kdl::is_success();
  }
  return saveDocumentAs();
}

bool MapWindow::saveDocumentAs()
{
  if (m_project)
  {
    const auto path = QFileDialog::getSaveFileName(
      this,
      tr("Save Project Copy"),
      pathAsQString(m_project->path()),
      "TB projects (*.tbproj)");
    if (path.isEmpty())
      return false;
    const auto result = m_project->saveCopy(pathFromQString(path));
    if (result.is_error())
      QMessageBox::critical(
        this,
        tr("Save Project Copy"),
        QString::fromStdString(std::get<Error>(result.error()).msg));
    return result.is_success();
  }
  auto& map = m_document->map();

  const auto defaultPath = map.persistent()
                             ? map.path()
                             : m_appController.environmentConfig().userDataFolderPath;

  const auto newFileName = QFileDialog::getSaveFileName(
    this, tr("Save map file"), pathAsQPath(defaultPath), "Map files (*.map)");
  if (newFileName.isEmpty())
  {
    return false;
  }

  const auto path = pathFromQString(newFileName);

  const auto startTime = std::chrono::high_resolution_clock::now();
  return map.saveAs(path) | kdl::transform([&]() {
           const auto endTime = std::chrono::high_resolution_clock::now();

           logger().info() << "Saved " << map.path() << " in "
                           << std::chrono::duration_cast<std::chrono::milliseconds>(
                                endTime - startTime)
                                .count()
                           << "ms";
         })
         | kdl::transform_error([&](const auto& e) {
             QMessageBox::critical(
               this,
               "",
               QString::fromStdString(
                 fmt::format("Error while saving {}: ", path, e.msg)),
               QMessageBox::Ok);
           })
         | kdl::is_success();
}

void MapWindow::revertDocument()
{
  auto& map = m_document->map();
  if (map.persistent() && confirmRevertDocument())
  {
    if (m_project)
    {
      const auto id = m_project->assetFor(*m_document);
      if (!id)
        return;
      const auto prepared = m_project->prepareMap(*id);
      if (prepared.is_error())
      {
        logger().error() << "Failed to revert project map: "
                         << std::get<Error>(prepared.error()).msg;
        return;
      }
    }
    m_document->reload() | kdl::transform_error([&](auto e) {
      logger().error() << "Failed to revert document: " << e.msg;
    });
  }
}

bool MapWindow::exportDocumentAsObj()
{
  if (!m_objExportDialog)
  {
    m_objExportDialog = new ObjExportDialog{this};
  }

  m_objExportDialog->updateExportPath();
  showModelessDialog(m_objExportDialog);
  return true;
}

void MapWindow::showGuideScreenshotDialog()
{
  ui::showGuideScreenshotDialog(*this);
}

void MapWindow::showUnitySyncDialog()
{
  if (!m_unitySyncDialog)
  {
    m_unitySyncDialog = new UnitySyncDialog{this};
  }

  m_unitySyncDialog->updateDefaultPath();
  showModelessDialog(m_unitySyncDialog);
}

bool MapWindow::exportDocumentAsMap()
{
  const auto& map = m_document->map();
  const auto& originalPath = map.path();

  const auto newFileName = QFileDialog::getSaveFileName(
    this, tr("Export Map file"), pathAsQPath(originalPath), "Map files (*.map)");
  if (newFileName.isEmpty())
  {
    return false;
  }

  const auto options = mdl::MapExportOptions{
    pathFromQString(newFileName),
    !K(stripTbProperties),
    std::nullopt,
    std::nullopt,
  };
  return exportDocument(options);
}

bool MapWindow::exportDocument(const mdl::ExportOptions& options)
{
  const auto& map = m_document->map();
  const auto exportPath = std::visit([](const auto& o) { return o.exportPath; }, options);

  if (exportPath == map.path())
  {
    QMessageBox::critical(
      this,
      "",
      tr(
        "You can't overwrite the current document.\nPlease choose a different file name "
        "to export "
        "to."));
    return false;
  }

  return map.exportAs(options) | kdl::transform([&]() {
           logger().info() << "Exported " << exportPath;
           return true;
         })
         | kdl::transform_error([&](auto e) {
             logger().error() << "Could not export '" << exportPath << "': " + e.msg;
             QMessageBox::critical(this, "", QString::fromStdString(e.msg));
             return false;
           })
         | kdl::value();
}

/**
 * Returns whether the window should close.
 */
bool MapWindow::confirmOrDiscardChanges()
{
  const auto& map = m_document->map();
  if (!map.modified())
  {
    return true;
  }

  const auto result = QMessageBox::question(
    this,
    "TrenchBroom",
    m_project ? tr("%1 has been modified. Save the entire project, including changes in "
                   "other open maps?")
                  .arg(pathAsQString(map.filename()))
              : tr("%1 has been modified. Do you want to save the changes?")
                  .arg(pathAsQString(map.filename())),
    QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);

  if (result == QMessageBox::Yes)
  {
    return saveDocument();
  }
  return result == QMessageBox::No;
}

/**
 * Returns whether the document should be reverted.
 */
bool MapWindow::confirmRevertDocument()
{
  const auto& map = m_document->map();
  if (!map.modified())
  {
    return true;
  }

  auto messageBox = QMessageBox{this};
  messageBox.setWindowTitle("ReyondBroom");
  messageBox.setIcon(QMessageBox::Question);
  messageBox.setText(tr("Revert %1 to %2?")
                       .arg(pathAsQString(map.filename()))
                       .arg(pathAsQString(map.path())));
  messageBox.setInformativeText(
    tr("This will discard all unsaved changes and reload the document from disk."));

  auto* revertButton = messageBox.addButton(tr("Revert"), QMessageBox::DestructiveRole);
  auto* cancelButton = messageBox.addButton(QMessageBox::Cancel);
  messageBox.setDefaultButton(cancelButton);

  messageBox.exec();

  return messageBox.clickedButton() == revertButton;
}

void MapWindow::loadPointFile()
{
  const auto& map = m_document->map();
  const auto path = map.path();
  const auto defaultDir = !path.empty() ? pathAsQPath(path.parent_path()) : QString{};

  const auto fileName = QFileDialog::getOpenFileName(
    this,
    tr("Load Point File"),
    defaultDir,
    "Point files (*.pts *.lin);;Any files (*.*)");

  if (!fileName.isEmpty())
  {
    m_document->loadPointFile(pathFromQString(fileName));
  }
}

void MapWindow::reloadPointFile()
{
  if (canReloadPointFile())
  {
    m_document->reloadPointFile();
  }
}

void MapWindow::unloadPointFile()
{
  if (canUnloadPointFile())
  {
    m_document->unloadPointFile();
  }
}

bool MapWindow::canUnloadPointFile() const
{
  return m_document->isPointFileLoaded();
}

bool MapWindow::canReloadPointFile() const
{
  return m_document->canReloadPointFile();
}

void MapWindow::loadPortalFile()
{
  const auto& map = m_document->map();
  const auto path = map.path();
  const auto defaultDir = !path.empty() ? pathAsQPath(path.parent_path()) : QString{};

  const auto fileName = QFileDialog::getOpenFileName(
    this, tr("Load Portal File"), defaultDir, "Portal files (*.prt);;Any files (*.*)");

  if (!fileName.isEmpty())
  {
    m_document->loadPortalFile(pathFromQString(fileName));
  }
}

void MapWindow::reloadPortalFile()
{
  if (canReloadPortalFile())
  {
    m_document->reloadPortalFile();
  }
}

void MapWindow::unloadPortalFile()
{
  if (canUnloadPortalFile())
  {
    m_document->unloadPortalFile();
  }
}

bool MapWindow::canUnloadPortalFile() const
{
  return m_document->isPortalFileLoaded();
}

bool MapWindow::canReloadPortalFile() const
{
  return m_document->canReloadPortalFile();
}

void MapWindow::reloadMaterialCollections()
{
  mdl::reloadMaterialCollections(m_document->map());
}

void MapWindow::reloadEntityDefinitions()
{
  mdl::reloadEntityDefinitions(m_document->map());
}

bool MapWindow::canReloadMaterialCollections() const
{
  return !m_appController.glManager().resourceManager().needsProcessing();
}

bool MapWindow::canReloadEntityDefinitions() const
{
  return !m_appController.glManager().resourceManager().needsProcessing();
}

void MapWindow::refreshMapViews()
{
  if (m_mapView)
  {
    m_mapView->refreshViews();
  }
}

MapViewLayout MapWindow::currentMapViewLayout() const
{
  return m_mapView->currentMapViewLayout();
}

void MapWindow::switchMapViewLayout(const MapViewLayout layout)
{
  m_mapView->switchToMapView(layout);
  refreshMapViews();
}

void MapWindow::closeDocument(const bool discardChanges)
{
  if (m_project && documentRetainedByProject())
  {
    if (!closeCompileDialog())
      return;
    m_appController.mapWindowManager().closeMapView(*this);
    return;
  }
  m_discardChangesOnClose = discardChanges;
  close();
}

void MapWindow::undo()
{
  if (m_mapView->mapViewToolBox().undoActiveToolStep())
  {
    updateActionStateDelayed();
    return;
  }

  if (
    m_document->map().canUndoCommand() && !m_mapView->cancelMouseDrag()
    && !m_inspector->cancelMouseDrag())
  {
    m_editor->undo();
  }
}

void MapWindow::redo()
{
  m_editor->redo();
}

bool MapWindow::canUndo() const
{
  return m_document->map().canUndoCommand()
         || m_mapView->mapViewToolBox().polygonCutToolActive()
         || m_mapView->mapViewToolBox().polygonSpawnToolActive()
         || m_mapView->mapViewToolBox().spinToolActive()
         || m_mapView->mapViewToolBox().bezierBendToolActive()
         || m_mapView->mapViewToolBox().sculptToolActive()
         || m_mapView->mapViewToolBox().arrayToolActive();
}

bool MapWindow::canRedo() const
{
  return m_editor->canRedo();
}

void MapWindow::repeatLastCommands()
{
  m_editor->repeatLastCommands();
}

void MapWindow::clearRepeatableCommands()
{
  m_editor->clearRepeatableCommands();
}

bool MapWindow::hasRepeatableCommands() const
{
  return m_editor->hasRepeatableCommands();
}

void MapWindow::cutSelection()
{
  m_editor->controller().cutSelection();
}

void MapWindow::copySelection()
{
  m_editor->controller().copySelection();
}

void MapWindow::copyToClipboard()
{
  m_editor->controller().copyToClipboard();
}

bool MapWindow::canCutSelection() const
{
  return m_editor->controller().canCutSelection();
}

bool MapWindow::canCopySelection() const
{
  return m_editor->controller().canCopySelection();
}

void MapWindow::pasteAtCursorPosition()
{
  m_editor->controller().pasteAtCursorPosition();
}

void MapWindow::pasteAtOriginalPosition()
{
  m_editor->controller().pasteAtOriginalPosition();
}

mdl::PasteType MapWindow::paste()
{
  return m_editor->controller().paste();
}

bool MapWindow::canPaste() const
{
  return m_editor->controller().canPaste();
}

void MapWindow::duplicateSelection()
{
  m_editor->controller().duplicateSelection();
}

bool MapWindow::canDuplicateSelection() const
{
  return m_editor->controller().canDuplicateSelection();
}

void MapWindow::deleteSelection()
{
  m_editor->controller().deleteSelection();
}

bool MapWindow::canDeleteSelection() const
{
  return m_editor->controller().canDeleteSelection();
}

void MapWindow::selectAll()
{
  m_editor->controller().selectAll();
}

void MapWindow::selectSiblings()
{
  m_editor->controller().selectSiblings();
}

void MapWindow::selectTouching()
{
  m_editor->controller().selectTouching();
}

void MapWindow::selectInside()
{
  m_editor->controller().selectInside();
}

void MapWindow::selectTall()
{
  m_editor->controller().selectTall();
}

void MapWindow::selectByLineNumber()
{
  m_editor->controller().selectByLineNumber();
}

void MapWindow::selectInverse()
{
  m_editor->controller().selectInverse();
}

void MapWindow::selectNone()
{
  m_editor->controller().selectNone();
}

bool MapWindow::canSelect() const
{
  return m_editor->controller().canSelect();
}

bool MapWindow::canSelectSiblings() const
{
  return m_editor->controller().canSelectSiblings();
}

bool MapWindow::canSelectByBrush() const
{
  return m_editor->controller().canSelectByBrush();
}

bool MapWindow::canSelectTall() const
{
  return m_editor->controller().canSelectTall();
}

bool MapWindow::canDeselect() const
{
  return m_editor->controller().canDeselect();
}

bool MapWindow::canChangeSelection() const
{
  return m_editor->controller().canChangeSelection();
}

bool MapWindow::canSelectInverse() const
{
  return m_editor->controller().canSelectInverse();
}

void MapWindow::groupSelectedObjects()
{
  m_editor->controller().groupSelectedObjects();
}

bool MapWindow::canGroupSelectedObjects() const
{
  return m_editor->controller().canGroupSelectedObjects();
}

void MapWindow::ungroupSelectedObjects()
{
  m_editor->controller().ungroupSelectedObjects();
}

bool MapWindow::canUngroupSelectedObjects() const
{
  return m_editor->controller().canUngroupSelectedObjects();
}

void MapWindow::renameSelectedGroups()
{
  m_editor->controller().renameSelectedGroups();
}

bool MapWindow::canRenameSelectedGroups() const
{
  return m_editor->controller().canRenameSelectedGroups();
}

void MapWindow::replaceMaterial()
{
  m_editor->controller().replaceMaterial();
}

void MapWindow::moveSelectedObjects()
{
  m_editor->controller().moveSelectedObjects();
}

bool MapWindow::canMoveSelectedObjects() const
{
  return m_editor->controller().canMoveSelectedObjects();
}

void MapWindow::togglePathTool()
{
  m_editor->controller().togglePathTool();
}

bool MapWindow::canTogglePathTool() const
{
  return m_editor->controller().canTogglePathTool();
}

bool MapWindow::pathToolActive() const
{
  return m_editor->controller().pathToolActive();
}

void MapWindow::performPathCreation()
{
  m_editor->controller().performPathCreation();
}

void MapWindow::removeLastPathPoint()
{
  m_editor->controller().removeLastPathPoint();
}

bool MapWindow::anyModalToolActive() const
{
  return m_mapView->anyModalToolActive();
}

void MapWindow::toggleAssembleBrushTool()
{
  if (canToggleAssembleBrushTool())
  {
    m_mapView->toggleAssembleBrushTool();
  }
}

bool MapWindow::canToggleAssembleBrushTool() const
{
  return m_mapView->canToggleAssembleBrushTool();
}

bool MapWindow::assembleBrushToolActive() const
{
  return m_mapView->assembleBrushToolActive();
}

void MapWindow::toggleClipTool()
{
  if (canToggleClipTool())
  {
    m_mapView->toggleClipTool();
  }
}

bool MapWindow::canToggleClipTool() const
{
  return m_mapView->canToggleClipTool();
}

bool MapWindow::clipToolActive() const
{
  return m_mapView->clipToolActive();
}

void MapWindow::togglePolygonCutTool()
{
  if (canTogglePolygonCutTool())
  {
    m_mapView->togglePolygonCutTool();
  }
}

bool MapWindow::canTogglePolygonCutTool() const
{
  return m_mapView->canTogglePolygonCutTool();
}

bool MapWindow::polygonCutToolActive() const
{
  return m_mapView->polygonCutToolActive();
}

void MapWindow::togglePolygonSpawnTool()
{
  if (canTogglePolygonSpawnTool())
  {
    m_mapView->togglePolygonSpawnTool();
  }
}

bool MapWindow::canTogglePolygonSpawnTool() const
{
  return m_mapView->canTogglePolygonSpawnTool();
}

bool MapWindow::polygonSpawnToolActive() const
{
  return m_mapView->polygonSpawnToolActive();
}

void MapWindow::showTerrainGeneratorDialog()
{
  if (canShowTerrainGeneratorDialog())
  {
    m_mapView->mapViewToolBox().toggleGeneratorTool(GeneratorTool::Kind::Terrain);
    updateActionStateDelayed();
  }
}

bool MapWindow::canShowTerrainGeneratorDialog() const
{
  return m_mapView->mapViewToolBox().canToggleGeneratorTool(GeneratorTool::Kind::Terrain);
}

bool MapWindow::terrainGeneratorActive() const
{
  return m_mapView->mapViewToolBox().generatorToolActive(GeneratorTool::Kind::Terrain);
}

void MapWindow::showRockGeneratorDialog()
{
  if (canShowRockGeneratorDialog())
  {
    m_mapView->mapViewToolBox().toggleGeneratorTool(GeneratorTool::Kind::Rock);
    updateActionStateDelayed();
  }
}

bool MapWindow::canShowRockGeneratorDialog() const
{
  return m_mapView->mapViewToolBox().canToggleGeneratorTool(GeneratorTool::Kind::Rock);
}

bool MapWindow::rockGeneratorActive() const
{
  return m_mapView->mapViewToolBox().generatorToolActive(GeneratorTool::Kind::Rock);
}

void MapWindow::showSpawnMasterDialog()
{
  if (!canShowSpawnMasterDialog())
  {
    return;
  }

  auto& map = m_document->map();
  auto* source = selectedSpawnMasterSource(map);
  if (!source)
  {
    return;
  }

  auto targetnames = collectTargetnames(map);
  if (targetnames.empty())
  {
    QMessageBox::warning(
      this,
      tr("Spawn Master"),
      tr(
        "No existing targetname was found in the map. Create an "
        "info_teleport_destination or another target first."));
    return;
  }

  auto dialog = SpawnMasterDialog{
    m_appController,
    *m_document,
    std::move(targetnames),
    entityPropertyOrEmpty(*source, SpawnMasterDestinationKey),
    entityPropertyOrEmpty(*source, SpawnMasterClassnameKey),
    this};

  if (dialog.exec() == QDialog::Accepted)
  {
    if (!configureSpawnMaster(
          map, *source, dialog.selectedTargetname(), dialog.selectedClassname()))
    {
      QMessageBox::warning(
        this,
        tr("Spawn Master"),
        tr("Could not create a valid monster closet for this setup."));
    }
    updateActionStateDelayed();
  }
}

bool MapWindow::canShowSpawnMasterDialog() const
{
  auto& map = const_cast<mdl::Map&>(m_document->map());
  return selectedSpawnMasterSource(map) != nullptr && !m_mapView->anyModalToolActive();
}

void MapWindow::importModelAsBrushes()
{
  if (!canImportModelAsBrushes())
  {
    return;
  }

  const auto filePath = QFileDialog::getOpenFileName(
    this,
    tr("Import Model as Brushes"),
    QString{},
    tr("3D Models (*.obj *.fbx);;Wavefront OBJ (*.obj);;FBX (*.fbx);;All Files (*)"));
  if (filePath.isEmpty())
  {
    return;
  }

#ifdef _WIN32
  const auto path = std::filesystem::path{filePath.toStdWString()};
#else
  const auto path = std::filesystem::path{filePath.toStdString()};
#endif

  auto importResult = tb::ui::importModelAsBrushes(*m_document, path);
  if (!importResult)
  {
    const auto error = std::get<tb::Error>(importResult.error());
    QMessageBox::warning(
      this, tr("Import Model as Brushes"), QString::fromStdString(error.msg));
    return;
  }

  const auto stats = std::move(importResult).value();
  auto message = stats.usedSimplifiedImport
                   ? tr("Imported %1 simplified brush(es) from %2 face(s), voxel grid %3")
                       .arg(stats.brushCount)
                       .arg(stats.sourceFaceCount)
                       .arg(stats.simplifiedResolution)
                   : tr("Imported %1 brush(es) from %2 face(s), skipped %3 face(s)")
                       .arg(stats.brushCount)
                       .arg(stats.sourceFaceCount)
                       .arg(stats.skippedFaceCount);
  if (stats.importScale != 1.0)
  {
    message += tr(", auto scale x%1").arg(stats.importScale, 0, 'f', 2);
  }
  statusBar()->showMessage(message, 5000);
  updateActionStateDelayed();
}

bool MapWindow::canImportModelAsBrushes() const
{
  return !m_mapView->anyModalToolActive();
}

void MapWindow::convertTriangulatedBrushes()
{
  if (!canConvertTriangulatedBrushes())
  {
    return;
  }

  if (mdl::convertTriangulatedBrushes(m_document->map()))
  {
    statusBar()->showMessage(tr("Converted triangulated brushes"), 5000);
  }
  else
  {
    statusBar()->showMessage(tr("Could not convert triangulated brushes"), 5000);
  }
  updateActionStateDelayed();
}

bool MapWindow::canConvertTriangulatedBrushes() const
{
  const auto& map = m_document->map();
  return (!map.selection().allBrushes().empty() || !map.selection().brushFaces.empty()
          || map.nodeHandles().anyHandleSelected<mdl::VertexHandle>()
          || map.nodeHandles().anyHandleSelected<mdl::EdgeHandle>()
          || map.nodeHandles().anyHandleSelected<mdl::FaceHandle>())
         && !m_mapView->anyModalToolActive();
}

void MapWindow::showGridRotationDialog()
{
  if (!canShowGridRotationDialog())
  {
    return;
  }

  m_mapView->mapViewToolBox().toggleGeneratorTool(GeneratorTool::Kind::GridRotation);
  updateActionStateDelayed();
}

bool MapWindow::canShowGridRotationDialog() const
{
  return true;
}

bool MapWindow::gridRotationActive() const
{
  return m_mapView->mapViewToolBox().generatorToolActive(
    GeneratorTool::Kind::GridRotation);
}

void MapWindow::toggleRotateTool()
{
  if (canToggleRotateTool())
  {
    m_mapView->toggleRotateTool();
  }
}

bool MapWindow::canToggleRotateTool() const
{
  return m_mapView->canToggleRotateTool();
}

bool MapWindow::rotateToolActive() const
{
  return m_mapView->rotateToolActive();
}

void MapWindow::toggleScaleTool()
{
  if (canToggleScaleTool())
  {
    m_mapView->toggleScaleTool();
  }
}

bool MapWindow::canToggleScaleTool() const
{
  return m_mapView->canToggleScaleTool();
}

bool MapWindow::scaleToolActive() const
{
  return m_mapView->scaleToolActive();
}

void MapWindow::toggleShearTool()
{
  if (canToggleShearTool())
  {
    m_mapView->toggleShearTool();
  }
}

bool MapWindow::canToggleShearTool() const
{
  return m_mapView->canToggleShearTool();
}

bool MapWindow::shearToolActive() const
{
  return m_mapView->shearToolActive();
}

void MapWindow::toggleSymmetryTool()
{
  if (canToggleSymmetryTool())
  {
    m_mapView->toggleSymmetryTool();
  }
}

bool MapWindow::canToggleSymmetryTool() const
{
  return m_mapView->canToggleSymmetryTool();
}

bool MapWindow::symmetryToolActive() const
{
  return m_mapView->symmetryToolActive();
}

bool MapWindow::symmetryToolPanelSelected() const
{
  return m_mapView->symmetryToolPanelSelected();
}

bool MapWindow::symmetryModifierActive() const
{
  return m_mapView->symmetryModifierActive();
}

bool MapWindow::anyVertexToolActive() const
{
  return m_mapView->anyVertexToolActive();
}

void MapWindow::toggleVertexTool()
{
  if (canToggleVertexTool())
  {
    m_mapView->toggleVertexTool();
  }
}

bool MapWindow::canToggleVertexTool() const
{
  return m_mapView->canToggleVertexTools();
}

bool MapWindow::vertexToolActive() const
{
  return m_mapView->vertexToolActive();
}

void MapWindow::toggleEdgeTool()
{
  if (canToggleEdgeTool())
  {
    m_mapView->toggleEdgeTool();
  }
}

bool MapWindow::canToggleEdgeTool() const
{
  return m_mapView->canToggleVertexTools();
}

bool MapWindow::edgeToolActive() const
{
  return m_mapView->edgeToolActive();
}

void MapWindow::toggleBevelTool()
{
  if (canToggleBevelTool())
  {
    m_mapView->toggleBevelTool();
  }
}

bool MapWindow::canToggleBevelTool() const
{
  return m_mapView->canToggleBevelTool();
}

bool MapWindow::bevelToolActive() const
{
  return m_mapView->bevelToolActive();
}

void MapWindow::applyBevelTool()
{
  if (bevelToolActive())
  {
    m_mapView->applyBevelTool();
  }
}

void MapWindow::toggleFaceTool()
{
  if (canToggleFaceTool())
  {
    m_mapView->toggleFaceTool();
  }
}

bool MapWindow::canToggleFaceTool() const
{
  return m_mapView->canToggleVertexTools();
}

bool MapWindow::faceToolActive() const
{
  return m_mapView->faceToolActive();
}

void MapWindow::toggleInsetTool()
{
  if (canToggleInsetTool())
  {
    m_mapView->toggleInsetTool();
  }
}

bool MapWindow::canToggleInsetTool() const
{
  return m_mapView->canToggleInsetTool();
}

bool MapWindow::insetToolActive() const
{
  return m_mapView->insetToolActive();
}

void MapWindow::applyInsetTool()
{
  if (insetToolActive())
  {
    m_mapView->applyInsetTool();
  }
}

void MapWindow::toggleSpinTool()
{
  if (canToggleSpinTool())
  {
    m_mapView->toggleSpinTool();
  }
}

bool MapWindow::canToggleSpinTool() const
{
  return m_mapView->canToggleSpinTool();
}

bool MapWindow::spinToolActive() const
{
  return m_mapView->spinToolActive();
}

void MapWindow::applySpinTool()
{
  if (spinToolActive())
  {
    m_mapView->applySpinTool(m_autoSnapVerticesToInteger);
  }
}

void MapWindow::toggleBezierBendTool()
{
  if (canToggleBezierBendTool())
  {
    m_mapView->toggleBezierBendTool();
  }
}

bool MapWindow::canToggleBezierBendTool() const
{
  return m_mapView->canToggleBezierBendTool();
}

bool MapWindow::bezierBendToolActive() const
{
  return m_mapView->bezierBendToolActive();
}

void MapWindow::applyBezierBendTool()
{
  if (bezierBendToolActive())
  {
    m_mapView->applyBezierBendTool();
  }
}

void MapWindow::toggleSculptTool()
{
  if (canToggleSculptTool())
  {
    m_mapView->toggleSculptTool();
  }
}

bool MapWindow::canToggleSculptTool() const
{
  return m_mapView->canToggleSculptTool();
}

bool MapWindow::sculptToolActive() const
{
  return m_mapView->sculptToolActive();
}

void MapWindow::toggleArrayTool()
{
  if (canToggleArrayTool())
  {
    m_mapView->toggleArrayTool();
  }
}

bool MapWindow::canToggleArrayTool() const
{
  return m_mapView->canToggleArrayTool();
}

bool MapWindow::arrayToolActive() const
{
  return m_mapView->arrayToolActive();
}

void MapWindow::applyArrayTool()
{
  if (arrayToolActive())
  {
    m_mapView->applyArrayTool();
  }
}

void MapWindow::toggleSubdivisionTool()
{
  if (canToggleSubdivisionTool())
  {
    m_mapView->toggleSubdivisionTool();
  }
}

bool MapWindow::canToggleSubdivisionTool() const
{
  return m_mapView->canToggleSubdivisionTool();
}

bool MapWindow::subdivisionToolActive() const
{
  return m_mapView->subdivisionToolActive();
}

void MapWindow::applySubdivisionTool()
{
  if (subdivisionToolActive())
  {
    m_mapView->applySubdivisionTool();
  }
}

void MapWindow::csgConvexMerge()
{
  m_editor->controller().csgConvexMerge();
}

bool MapWindow::canDoCsgConvexMerge() const
{
  return m_editor->controller().canDoCsgConvexMerge();
}

void MapWindow::csgSubtract()
{
  m_editor->controller().csgSubtract();
}

bool MapWindow::canDoCsgSubtract() const
{
  return m_editor->controller().canDoCsgSubtract();
}

void MapWindow::csgSubtract2()
{
  if (canDoCsgSubtract2())
  {
    mdl::csgSubtract2(m_document->map());
  }
}

bool MapWindow::canDoCsgSubtract2() const
{
  return canDoCsgSubtract();
}

void MapWindow::csgHollow()
{
  m_editor->controller().csgHollow();
}

bool MapWindow::canDoCsgHollow() const
{
  return m_editor->controller().canDoCsgHollow();
}

void MapWindow::settleBrushes()
{
  if (!canSettleBrushes())
  {
    return;
  }
  auto& map = m_document->map();
  const auto& selected = map.selection().brushes;
  auto source = std::vector<mdl::Brush>{};
  for (const auto* node : selected)
  {
    source.push_back(node->brush());
  }
  auto obstacles = std::vector<mdl::Brush>{};
  auto triangles = std::vector<mdl::SettleTriangle>{};
  const auto collect = [&](auto&& self, mdl::Node& node) -> void {
    if (auto* brush = dynamic_cast<mdl::BrushNode*>(&node))
    {
      if (
        map.editorContext().visible(*brush)
        && std::find(selected.begin(), selected.end(), brush) == selected.end())
      {
        obstacles.push_back(brush->brush());
      }
      return;
    }
    if (auto* patch = dynamic_cast<mdl::PatchNode*>(&node))
    {
      if (map.editorContext().visible(*patch))
      {
        const auto& grid = patch->grid();
        for (size_t row = 0; row + 1 < grid.pointRowCount && triangles.size() <= 262144;
             ++row)
          for (size_t col = 0;
               col + 1 < grid.pointColumnCount && triangles.size() <= 262144;
               ++col)
          {
            const auto a = grid.point(row, col).position;
            const auto b = grid.point(row, col + 1).position;
            const auto c = grid.point(row + 1, col + 1).position;
            const auto d = grid.point(row + 1, col).position;
            triangles.push_back({a, b, c});
            triangles.push_back({c, d, a});
          }
      }
      return;
    }
    for (auto* child : node.children())
    {
      self(self, *child);
    }
  };
  collect(collect, map.worldNode());
  if (triangles.size() > 262144)
  {
    QMessageBox::warning(
      this,
      tr("Settle Brushes"),
      tr("Too many visible patch triangles. Hide unrelated patches."));
    return;
  }
  if (obstacles.size() > mdl::BrushSettleSimulation::MaxObstacles)
  {
    QMessageBox::warning(
      this,
      tr("Settle Brushes"),
      tr(
        "Too many visible obstacle brushes (maximum 4096). Hide unrelated layers before "
        "using Settle."));
    return;
  }
  auto dialog = SettleDialog{
    std::move(source),
    std::move(obstacles),
    map.worldBounds(),
    this,
    std::move(triangles)};
  if (
    dialog.exec() == QDialog::Accepted
    && !mdl::applySettledBrushes(map, dialog.takeBrushes()))
  {
    QMessageBox::warning(
      this, tr("Settle Brushes"), tr("Could not apply the settled brushes."));
  }
}

bool MapWindow::canSettleBrushes() const
{
  const auto& selection = m_document->map().selection();
  return selection.hasOnlyBrushes() && !selection.brushes.empty()
         && selection.brushes.size() <= mdl::BrushSettleSimulation::MaxBodies
         && !m_mapView->toolBox().anyModalToolActive();
}

void MapWindow::perforateBrush()
{
  if (!canPerforateBrush())
    return;
  auto& map = m_document->map();
  const auto face = map.selection().brushFaces.front();
  auto dialog = PerforateDialog{
    face.node().brush(),
    face.faceIndex(),
    map.worldBounds(),
    map.worldNode().mapFormat(),
    this};
  if (
    dialog.exec() == QDialog::Accepted
    && !mdl::replaceWithPerforation(map, dialog.takePerforation(), dialog.keepPlugs()))
    QMessageBox::warning(this, tr("Perforate Brush"), tr("Could not replace the brush."));
}

bool MapWindow::canPerforateBrush() const
{
  return m_document->map().selection().brushFaces.size() == 1
         && !m_mapView->toolBox().anyModalToolActive();
}

void MapWindow::fractureBrush()
{
  if (!canFractureBrush())
  {
    return;
  }
  auto& map = m_document->map();
  auto dialog = FractureDialog{
    map.selection().brushes.front()->brush(),
    map.worldBounds(),
    map.worldNode().mapFormat(),
    map.currentMaterialName(),
    this};
  if (
    dialog.exec() == QDialog::Accepted
    && !mdl::replaceWithFracture(map, dialog.takeFragments(), dialog.createFuncWalls()))
  {
    QMessageBox::warning(this, tr("Fracture Brush"), tr("Could not replace the brush."));
  }
}

bool MapWindow::canFractureBrush() const
{
  const auto& selection = m_document->map().selection();
  return selection.hasOnlyBrushes() && selection.brushes.size() == 1
         && !m_mapView->toolBox().anyModalToolActive();
}

void MapWindow::csgIntersect()
{
  m_editor->controller().csgIntersect();
}

bool MapWindow::canDoCsgIntersect() const
{
  return m_editor->controller().canDoCsgIntersect();
}

void MapWindow::snapVerticesToInteger()
{
  m_editor->controller().snapVerticesToInteger();
}

void MapWindow::snapVerticesToGrid()
{
  m_editor->controller().snapVerticesToGrid();
}

bool MapWindow::canSnapVertices() const
{
  return m_editor->controller().canSnapVertices();
}

void MapWindow::convertSelectionToPatches()
{
  m_editor->controller().convertSelectionToPatches();
}

bool MapWindow::canConvertSelectionToPatches() const
{
  return m_editor->controller().canConvertSelectionToPatches();
}

void MapWindow::toggleAlignmentLock()
{
  m_editor->controller().toggleAlignmentLock();
}

void MapWindow::toggleUvLock()
{
  m_editor->controller().toggleUvLock();
}

void MapWindow::toggleShowGrid()
{
  m_editor->controller().toggleShowGrid();
}

void MapWindow::toggleSnapToGrid()
{
  m_editor->controller().toggleSnapToGrid();
}

void MapWindow::incGridSize()
{
  m_editor->controller().incGridSize();
}

bool MapWindow::canIncGridSize() const
{
  return m_editor->controller().canIncGridSize();
}

void MapWindow::decGridSize()
{
  m_editor->controller().decGridSize();
}

bool MapWindow::canDecGridSize() const
{
  return m_editor->controller().canDecGridSize();
}

void MapWindow::setGridSize(const int size)
{
  m_editor->controller().setGridSize(size);
}

void MapWindow::moveCameraToNextPoint()
{
  m_editor->moveCameraToNextTracePoint();
}

bool MapWindow::canMoveCameraToNextPoint() const
{
  return m_editor->canMoveCameraToNextTracePoint();
}

void MapWindow::moveCameraToPreviousPoint()
{
  m_editor->moveCameraToPreviousTracePoint();
}

bool MapWindow::canMoveCameraToPreviousPoint() const
{
  return m_editor->canMoveCameraToPreviousTracePoint();
}

void MapWindow::reset2dCameras()
{
  m_editor->reset2dCameras(*currentMapViewBase());
}

void MapWindow::focusCameraOnSelection()
{
  focusCameraOnSelection(true);
}

void MapWindow::focusCameraOnSelection(const bool animate)
{
  m_editor->focusCameraOnSelection(animate);
}

bool MapWindow::canFocusCamera() const
{
  return m_editor->canFocusCamera();
}

void MapWindow::moveCameraToPosition()
{
  auto ok = false;
  const auto str = QInputDialog::getText(
    this,
    "Move Camera",
    "Enter a position (x y z) for the camera.",
    QLineEdit::Normal,
    toString(vm::vec3d{}),
    &ok);
  if (ok)
  {
    if (const auto position = parse<float, 3>(str))
    {
      m_mapView->moveCameraToPosition(*position, true);
    }
  }
}

void MapWindow::isolateSelection()
{
  m_editor->controller().isolateSelection();
}

bool MapWindow::canIsolateSelection() const
{
  return m_editor->controller().canIsolateSelection();
}

void MapWindow::hideSelection()
{
  m_editor->controller().hideSelection();
}

bool MapWindow::canHideSelection() const
{
  return m_editor->controller().canHideSelection();
}

void MapWindow::showAll()
{
  m_editor->controller().showAll();
}

void MapWindow::switchToInspectorPage(const InspectorPage page)
{
  m_editor->showInspectorPage(page);
}

void MapWindow::switchToInfoPanelPage(const InfoPanelPage page)
{
  m_editor->showInfoPanelPage(page);
}

void MapWindow::toggleToolbar()
{
  if (m_toolBar)
    m_toolBar->setVisible(!m_toolBar->isVisible());
}

bool MapWindow::toolbarVisible() const
{
  return m_toolBar && m_toolBar->isVisible();
}

void MapWindow::toggleInfoPanel()
{
  m_editor->toggleInfoPanel();
}

bool MapWindow::infoPanelVisible() const
{
  return m_editor->isInfoPanelVisible();
}

void MapWindow::toggleInspector()
{
  m_editor->toggleInspector();
}

bool MapWindow::inspectorVisible() const
{
  return m_editor->isInspectorVisible();
}

void MapWindow::toggleMaximizeCurrentView()
{
  m_editor->toggleMaximizeCurrentView();
}

bool MapWindow::currentViewMaximized() const
{
  return m_editor->currentViewMaximized();
}

void MapWindow::showCompileDialog()
{
  if (!m_compilationDialog)
  {
    const auto& camera = m_mapView->perspectiveCamera();

    m_compilationDialog =
      new CompilationDialog{m_appController, *m_document, camera, this};
    m_compilationDialog->setNotificationCenter(m_editor->notifications());
    connect(
      m_compilationDialog,
      &CompilationDialog::compilationProfileStarted,
      this,
      [this](const std::string& profileName) {
        setLastCompilationProfileName(profileName);
      });
  }

  if (!m_compilationDialog->isRunning())
  {
    if (const auto* profile = lastCompilationProfile())
      m_compilationDialog->selectProfile(*profile);
    else
      m_compilationDialog->selectFirstProfile();
  }

  showModelessDialog(m_compilationDialog);
}

void MapWindow::rerunLastCompilation()
{
  if (m_lastCompilationProfileName)
  {
    showCompileDialog();

    if (const auto* profile = lastCompilationProfile())
    {
      m_compilationDialog->selectProfile(*profile);
      m_compilationDialog->runSelectedProfile();
    }
  }
}

bool MapWindow::runCompilationProfile(const std::string& profileName)
{
  showCompileDialog();
  if (!m_compilationDialog)
  {
    return false;
  }
  return m_compilationDialog->runProfileByName(profileName);
}

bool MapWindow::compilationRunning() const
{
  return m_compilationDialog && m_compilationDialog->isRunning();
}

QString MapWindow::compilationOutputText() const
{
  return m_compilationDialog ? m_compilationDialog->outputText() : QString{};
}

bool MapWindow::hasLastCompilationProfile() const
{
  return lastCompilationProfile() != nullptr;
}

const mdl::CompilationProfile* MapWindow::lastCompilationProfile() const
{
  if (m_lastCompilationProfileName)
  {
    const auto& compilationProfiles =
      m_document->map().gameInfo().compilationConfig.profiles;

    if (const auto iLastCompilationProfile = std::ranges::find_if(
          compilationProfiles,
          [&](const auto& profile) {
            return profile.name == *m_lastCompilationProfileName;
          });
        iLastCompilationProfile != compilationProfiles.end())
    {
      return &*iLastCompilationProfile;
    }
  }

  return nullptr;
}

void MapWindow::setLastCompilationProfileName(std::string name)
{
  m_lastCompilationProfileName = std::move(name);

  const auto key =
    lastCompilationProfileSettingsKey(m_document->map().gameInfo().gameConfig.name);

  auto settings = QSettings{};
  settings.setValue(key, QString::fromStdString(*m_lastCompilationProfileName));

  updateRerunAction();
}

void MapWindow::loadLastCompilationProfileName()
{
  const auto key =
    lastCompilationProfileSettingsKey(m_document->map().gameInfo().gameConfig.name);

  const auto settings = QSettings{};
  const auto value = settings.value(key);

  m_lastCompilationProfileName =
    value.isValid() ? std::optional{value.toString().toStdString()} : std::nullopt;

  updateRerunAction();
}

void MapWindow::updateRerunAction()
{
  if (m_rerunAction)
  {
    m_rerunAction->setText(
      m_lastCompilationProfileName
        ? tr("Re-run \"%1\"...")
            .arg(QString::fromStdString(*m_lastCompilationProfileName))
        : tr("Re-run compilation..."));
  }

  updateActionState();
}

bool MapWindow::closeCompileDialog()
{
  if (!m_compilationDialog)
  {
    return true;
  }

  if (m_compilationDialog->closeForDocument())
  {
    delete m_compilationDialog.data();
    m_compilationDialog = nullptr;
    return true;
  }

  return false;
}

void MapWindow::showLaunchEngineDialog()
{
  auto dialog = LaunchGameEngineDialog{m_appController, document(), this};
  dialog.exec();
}

void MapWindow::runPythonScript()
{
  const auto pathStr = QFileDialog::getOpenFileName(
    this, tr("Run Python Script"), QString{}, tr("Python Scripts (*.py);;All Files (*)"));

  if (pathStr.isEmpty())
  {
    return;
  }

  if (!PythonScripting::instance().runScript(*this, pathFromQString(pathStr)))
  {
    QMessageBox::warning(
      this,
      tr("Python Script Failed"),
      tr("The Python script failed. See the Python console for details."));
  }
}

PluginPanelRegistration MapWindow::addPluginPanel(
  const QString& title, const QString& content)
{
  auto registration = m_inspector->pluginInspector()->addPluginPanel(title);
  auto* container = registration.content();
  if (!content.isEmpty())
  {
    auto* layout = new QVBoxLayout{};
    auto* label = new QLabel{content};
    label->setWordWrap(true);
    layout->addWidget(label);
    container->setLayout(layout);
  }
  return registration;
}

MapView3D* MapWindow::playModeView()
{
  // Prefer the view the user is working in, otherwise the first visible 3D view.
  if (auto* view3D = dynamic_cast<MapView3D*>(currentMapViewBase());
      view3D && view3D->isVisible())
  {
    return view3D;
  }
  for (auto* view3D : findChildren<MapView3D*>())
  {
    if (view3D->isVisible())
    {
      return view3D;
    }
  }
  return nullptr;
}

void MapWindow::startPlayMode(const bool fromCamera)
{
  if (auto* view3D = playModeView())
  {
    view3D->startPlayMode(fromCamera);
  }
}

namespace
{

const gl::Material* materialToReveal(const mdl::Map& map)
{
  const auto& selection = map.selection();

  const auto& allBrushFaces = selection.allBrushFaces();
  if (allBrushFaces.empty())
    return map.materialManager().material(map.currentMaterialName());
  const auto* firstMaterial = allBrushFaces.front().face().material();
  const auto allFacesHaveIdenticalMaterial = std::ranges::all_of(
    allBrushFaces,
    [&](const auto& face) { return face.face().material() == firstMaterial; });

  return allFacesHaveIdenticalMaterial ? firstMaterial : nullptr;
}

} // namespace

bool MapWindow::canRevealMaterial() const
{
  return materialToReveal(m_document->map()) != nullptr;
}

void MapWindow::revealMaterial()
{
  if (const auto* material = materialToReveal(m_document->map()))
  {
    revealMaterial(material);
  }
}

void MapWindow::revealMaterial(const gl::Material* material)
{
  m_inspector->switchToPage(InspectorPage::Face);
  m_inspector->faceInspector()->revealMaterial(material);
}

AppController& MapWindow::appController()
{
  return m_appController;
}

void MapWindow::debugPrintVertices()
{
  const auto& selection = m_document->map().selection();
  if (selection.hasBrushFaces())
  {
    for (const auto& handle : selection.brushFaces)
    {
      auto str = std::stringstream{};
      str.precision(17);
      for (const auto* vertex : handle.face().vertices())
      {
        str << "(" << vertex->position() << ") ";
      }
      logger().info() << str.str();
    }
  }
  else if (selection.hasBrushes())
  {
    for (const auto* brushNode : selection.brushes)
    {
      const auto& brush = brushNode->brush();

      auto str = std::stringstream{};
      str.precision(17);
      for (const auto* vertex : brush.vertices())
      {
        str << vertex->position() << " ";
      }
      logger().info() << str.str();
    }
  }
}

void MapWindow::debugCreateBrush()
{
  auto ok = false;
  const auto str = QInputDialog::getText(
    this,
    "Create Brush",
    "Enter a list of at least 4 points (x y z) (x y z) ...",
    QLineEdit::Normal,
    "",
    &ok);
  if (ok)
  {
    auto positions = std::vector<vm::vec3d>{};
    vm::parse_all<double, 3>(str.toStdString(), std::back_inserter(positions));

    createBrush(m_document->map(), positions);
  }
}

void MapWindow::debugCreateCube()
{
  auto ok = false;
  const auto str = QInputDialog::getText(
    this, "Create Cube", "Enter bounding box size", QLineEdit::Normal, "", &ok);
  if (ok)
  {
    const auto size = str.toDouble();
    const auto bounds = vm::bbox3d{size / 2.0};
    const auto positions = bounds.vertices() | kdl::ranges::to<std::vector>();

    createBrush(m_document->map(), positions);
  }
}

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wold-style-cast"
#pragma clang diagnostic ignored "-Wcast-qual"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
#endif
static void debugSegfault()
{
  volatile void* test = nullptr;
  printf("%p\n", *((void**)test));
}
#ifdef __clang__
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

[[noreturn]] static void debugException()
{
  const auto e = std::runtime_error{"Let's crash!"};
  throw e;
}

void MapWindow::debugCrash()
{
  auto items = QStringList{};
  items << "Null pointer dereference"
        << "Unhandled exception"
        << "Contract failed";

  bool ok;
  const auto item =
    QInputDialog::getItem(this, "Crash", "Choose a crash type", items, 0, false, &ok);
  if (ok)
  {
    const auto idx = items.indexOf(item);
    if (idx == 0)
    {
      debugSegfault();
    }
    else if (idx == 1)
    {
      debugException();
    }
    else if (idx == 2)
    {
      contract_assert(false);
    }
  }
}

void MapWindow::debugThrowExceptionDuringCommand()
{
  auto& map = m_document->map();
  map.throwExceptionDuringCommand();
}

void MapWindow::debugSetWindowSize()
{
  auto ok = false;
  const auto str = QInputDialog::getText(
    this, "Window Size", "Enter Size (W H)", QLineEdit::Normal, "1920 1080", &ok);
  if (ok)
  {
    if (const auto size = parse<int, 2>(str))
    {
      resize(size->x(), size->y());
    }
  }
}

void MapWindow::debugShowPalette()
{
  auto* window = new DebugPaletteWindow{this};
  showModelessDialog(window);
}

void MapWindow::focusChange(QWidget* /* oldFocus */, QWidget* /* newFocus */)
{
  updateActionState();
  updateUndoRedoActions();
}

MapView3D* MapWindow::currentOrFirstVisible3DMapView()
{
  return m_editor->currentOrFirstVisible3DMapView();
}

MapView3D& MapWindow::activate3DMapView()
{
  return m_editor->activate3DMapView();
}

MapViewBase* MapWindow::currentMapViewBase()
{
  return m_editor->currentMapViewBase();
}

bool MapWindow::canCompile() const
{
  const auto& map = m_document->map();
  return map.persistent();
}

bool MapWindow::canLaunch() const
{
  const auto& map = m_document->map();
  return map.persistent();
}

void MapWindow::dragEnterEvent(QDragEnterEvent* event)
{
  const auto& map = m_document->map();
  if (
    map.gameInfo().gameConfig.materialConfig.property && event->mimeData()->hasUrls()
    && std::ranges::all_of(event->mimeData()->urls(), [](const auto& url) {
         if (!url.isLocalFile())
         {
           return false;
         }

         const auto fileInfo = QFileInfo{url.toLocalFile()};
         return fileInfo.isFile() && fileInfo.fileName().toLower().endsWith(".wad");
       }))
  {
    event->accept();
  }
}

void MapWindow::dropEvent(QDropEvent* event)
{
  const auto urls = event->mimeData()->urls();
  if (urls.empty())
  {
    return;
  }

  auto pathQStrs = QStringList{};
  pathQStrs.reserve(urls.size());
  for (const auto& url : urls)
  {
    pathQStrs.push_back(url.toLocalFile());
  }

  if (addWadPaths(pathQStrs, m_document->map(), this))
  {
    event->acceptProposedAction();
  }
}

void MapWindow::changeEvent(QEvent*)
{
  if (m_mapView)
  {
    m_mapView->windowActivationStateChanged(isActiveWindow());
  }
}

void MapWindow::closeEvent(QCloseEvent* event)
{
  for (auto* view : findChildren<MapView3D*>())
  {
    view->stopPlayMode();
  }

  if (!closeCompileDialog() || (!m_discardChangesOnClose && !confirmOrDiscardChanges()))
  {
    m_discardChangesOnClose = false;
    event->ignore();
    return;
  }

  disconnect(qApp, &QApplication::focusChanged, this, &MapWindow::focusChange);

  if (!m_embedded)
  {
    saveWidgetGeometry(this);
    saveWidgetState(this);
  }
  m_editor->saveWidgetState();

  if (m_project && !documentRetainedByProject())
    m_project->unregisterDocument(*m_document);
  m_appController.mapWindowManager().removeMapWindow(this);
  event->accept();
  if (m_embedded)
    deleteLater();
  m_discardChangesOnClose = false;
  // Don't call superclass implementation
}

template <typename F>
static void applyRecursively(QObject* object, const F& f)
{
  f(object);
  for (auto* child : object->children())
  {
    applyRecursively(child, f);
  }
}

bool MapWindow::eventFilter(QObject* target, QEvent* event)
{
  if (
    (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)
    && m_mapView && m_mapView->mapViewToolBox().parameterToolActive()
    && !QApplication::activeModalWidget())
  {
    const auto* keyEvent = static_cast<QKeyEvent*>(event);
    if (keyEvent->key() == Qt::Key_Escape && keyEvent->modifiers() == Qt::NoModifier)
    {
      event->accept();
      if (event->type() == QEvent::KeyPress)
      {
        m_mapView->deactivateCurrentTool();
        updateActionStateDelayed();
      }
      return true;
    }
  }

  if (
    event->type() == QEvent::MouseButtonPress
    || event->type() == QEvent::MouseButtonRelease
    || event->type() == QEvent::MouseButtonDblClick || event->type() == QEvent::MouseMove
    || event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease)
  {
    m_lastInputTime = std::chrono::system_clock::now();
  }
  else if (event->type() == QEvent::ChildAdded)
  {
    auto* childEvent = static_cast<QChildEvent*>(event);
    applyRecursively(
      childEvent->child(), [&](auto* object) { object->installEventFilter(this); });
  }
  else if (event->type() == QEvent::ChildRemoved)
  {
    auto* childEvent = static_cast<QChildEvent*>(event);
    applyRecursively(
      childEvent->child(), [&](auto* object) { object->removeEventFilter(this); });
  }
  return QMainWindow::eventFilter(target, event);
}

void MapWindow::triggerAutosave()
{
  using namespace std::chrono_literals;
  if (
    QGuiApplication::mouseButtons() == Qt::NoButton
    && std::chrono::system_clock::now() - m_lastInputTime > 2s)
  {
    m_document->triggerAutosave();
  }
}

// DebugPaletteWindow

DebugPaletteWindow::DebugPaletteWindow(QWidget* parent)
  : QDialog(parent)
{
  setWindowTitle(tr("Palette"));

  const auto roles = std::vector<std::pair<QPalette::ColorRole, QString>>{
    {QPalette::Window, "Window"},
    {QPalette::WindowText, "WindowText"},
    {QPalette::Base, "Base"},
    {QPalette::AlternateBase, "AlternateBase"},
    {QPalette::ToolTipBase, "ToolTipBase"},
    {QPalette::ToolTipText, "ToolTipText"},
    {QPalette::PlaceholderText, "PlaceholderText"},
    {QPalette::Text, "Text"},
    {QPalette::Button, "Button"},
    {QPalette::ButtonText, "ButtonText"},
    {QPalette::BrightText, "BrightText"},
    {QPalette::Light, "Light"},
    {QPalette::Midlight, "Midlight"},
    {QPalette::Dark, "Dark"},
    {QPalette::Mid, "Mid"},
    {QPalette::Shadow, "Shadow"},
    {QPalette::Highlight, "Highlight"},
    {QPalette::HighlightedText, "HighlightedText"}};

  const auto groups = std::vector<std::pair<QPalette::ColorGroup, QString>>{
    {QPalette::Disabled, "Disabled"},
    {QPalette::Active, "Active"},
    {QPalette::Inactive, "Inactive"}};

  auto verticalHeaderLabels = QStringList{};
  for (const auto& [role, roleLabel] : roles)
  {
    verticalHeaderLabels.append(roleLabel);
  }

  auto horizontalHeaderLabels = QStringList{};
  for (const auto& [group, groupLabel] : groups)
  {
    horizontalHeaderLabels.append(groupLabel);
  }

  auto* table = new QTableWidget{int(roles.size()), int(groups.size())};
  table->setHorizontalHeaderLabels(horizontalHeaderLabels);
  table->setVerticalHeaderLabels(verticalHeaderLabels);

  for (int x = 0; x < table->columnCount(); ++x)
  {
    for (int y = 0; y < table->rowCount(); ++y)
    {
      const auto role = roles.at(size_t(y)).first;
      const auto group = groups.at(size_t(x)).first;

      auto* button = new ColorButton{};
      table->setCellWidget(y, x, button);

      button->setColor(qApp->palette().color(group, role));

      connect(button, &ColorButton::colorChangedByUser, this, [=](const QColor& color) {
        auto palette = qApp->palette();
        palette.setColor(group, role, color);
        qApp->setPalette(palette);
      });
    }
  }

  auto* layout = new QVBoxLayout{};
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  layout->addWidget(table);
  setLayout(layout);
}

DebugPaletteWindow::~DebugPaletteWindow() = default;

} // namespace tb::ui
