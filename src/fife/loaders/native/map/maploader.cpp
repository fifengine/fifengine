// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "maploader.h"

// Standard C++ library includes
#include <cassert>
#include <format>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

// FIFE includes
#include "animationloader.h"
#include "atlasloader.h"
#include "model/metamodel/action.h"
#include "model/metamodel/grids/cellgrid.h"
#include "model/metamodel/modelcoords.h"
#include "model/model.h"
#include "model/structures/cell.h"
#include "model/structures/cellcache.h"
#include "model/structures/instance.h"
#include "model/structures/layer.h"
#include "model/structures/trigger.h"
#include "model/structures/triggercontroller.h"
#include "objectloader.h"
#include "util/base/exception.h"
#include "util/base/stringutils.h"
#include "util/log/logger.h"
#include "util/resource/resource.h"
#include "util/structures/rect.h"
#include "util/xml/xmlhelper.h"
#include "vfs/filesystem.h"
#include "vfs/raw/rawdata.h"
#include "vfs/vfs.h"
#include "vfs/vfsdirectory.h"
#include "video/animationmanager.h"
#include "video/image.h"
#include "video/imagemanager.h"
#include "video/renderbackend.h"
#include "view/camera.h"
#include "view/renderers/instancerenderer.h"
#include "view/renderers/lightrenderer.h"
#include "view/visual.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_NATIVE_LOADERS);
            return log;
        }

        constexpr int kTriggerSchemaVersion = 1;
    } // namespace

    MapLoader::MapLoader(Model* model, VFS* vfs, ImageManager* imageManager, RenderBackend* renderBackend) :
        m_model(model),
        m_vfs(vfs),
        m_imageManager(imageManager),
        m_animationManager(AnimationManager::instance()),
        m_renderBackend(renderBackend),
        m_loaderName("fife")

    {
        auto animTemp = std::make_unique<AnimationLoader>(m_vfs, m_imageManager, m_animationManager);
        std::shared_ptr<IAnimationLoader> const animationLoader(animTemp.release());
        auto atlasTemp = std::make_unique<AtlasLoader>(m_model, m_vfs, m_imageManager, m_animationManager);
        std::shared_ptr<IAtlasLoader> const atlasLoader(atlasTemp.release());
        auto objTemp = std::make_unique<ObjectLoader>(
            m_model, m_vfs, m_imageManager, m_animationManager, animationLoader, atlasLoader);
        m_objectLoader = std::shared_ptr<IObjectLoader>(objTemp.release());
    }

    MapLoader::~MapLoader() = default;

    Map* MapLoader::load(std::string const & filename)
    {
        Map* map = nullptr;

        // reset percent done listener just in case
        // it has residual data from last load
        m_percentDoneListener.reset();

        fs::path const mapPath(filename);

        if (HasParentPath(mapPath)) {
            if (GetParentPath(mapPath).string() != m_mapDirectory) {
                // save the directory where the map file is located
                m_mapDirectory = GetParentPath(mapPath).string();
            }
        }

        XML::Document mapFile;

        std::string const mapFilename = mapPath.string();

        try {
            auto data = m_vfs->open(mapFilename);

            if (data != nullptr) {
                if (data->getDataLength() != 0) {
                    std::string const xml = data->readString(data->getDataLength());

                    if (!XML::Parse(mapFile, xml)) {
                        std::ostringstream oss;
                        oss << " Failed to load" << mapFilename << " : " << __FILE__ << " [" << __LINE__ << "]" << '\n';
                        FL_ERR(_log(), oss.str());

                        return map;
                    }
                }
            }
        } catch (NotFound& e) {
            FL_ERR(_log(), e.what());

            // TODO - should we abort here
            //        or rethrow the exception
            //        or just keep going

            return map;
        }

        // if we get here then everything loaded properly
        // so we can just parse out the contents
        XML::Element const * root = mapFile.RootElement();

        if (root != nullptr) {
            char const * loaderName = XML::Attribute(root, "loaderName");

            if (loaderName != nullptr) {
                m_loaderName = loaderName;
            }

            int numElements = 0;
            XML::QueryAttribute(root, "elements", &numElements);
            assert(numElements >= 0);
            m_percentDoneListener.setTotalNumberOfElements(static_cast<unsigned int>(numElements));

            char const * mapName = XML::Attribute(root, "id");

            if (mapName != nullptr) {
                try {
                    map = m_model->createMap(mapName);
                } catch (NameClash& e) {
                    FL_ERR(_log(), e.what());

                    // just rethrow to client
                    throw;
                }

                if (map != nullptr) {
                    map->setFilename(mapFilename);

                    std::string ns;
                    for (XML::Element const * importElement = root->FirstChildElement("import");
                         importElement != nullptr;
                         importElement = importElement->NextSiblingElement("import")) {
                        char const * importDir  = XML::Attribute(importElement, "dir");
                        char const * importFile = XML::Attribute(importElement, "file");

                        std::string directory;
                        if (importDir != nullptr) {
                            directory = importDir;
                        }

                        std::string file;
                        if (importFile != nullptr) {
                            file = importFile;
                        }

                        if ((importDir != nullptr) && (importFile == nullptr)) {
                            fs::path fullPath(m_mapDirectory);
                            fullPath /= directory;
                            loadImportDirectory(fullPath.string());
                        } else if (importFile != nullptr) {
                            fs::path fullFilePath(file);
                            fs::path fullDirPath(directory);
                            if (importDir != nullptr) {
                                fullDirPath = fs::path(m_mapDirectory);
                                fullDirPath /= directory;
                            } else {
                                fullFilePath = fs::path(m_mapDirectory);
                                fullFilePath /= file;
                            }
                            loadImportFile(fullFilePath.string(), fullDirPath.string());
                        }
                    }
                    // converts multiobject part id to object pointer
                    std::list<std::string> namespaces = m_model->getNamespaces();
                    auto name_it                      = namespaces.begin();
                    for (; name_it != namespaces.end(); ++name_it) {
                        std::list<Object*> objects = m_model->getObjects(*name_it);
                        auto object_it             = objects.begin();
                        for (; object_it != objects.end(); ++object_it) {
                            if ((*object_it)->isMultiObject()) {
                                std::list<std::string> const & multiParts = (*object_it)->getMultiPartIds();
                                auto multi_it                             = multiParts.begin();
                                for (; multi_it != multiParts.end(); ++multi_it) {
                                    Object* partObj = m_model->getObject(*multi_it, *name_it);
                                    if (partObj != nullptr) {
                                        partObj->setMultiPart(true);
                                        (*object_it)->addMultiPart(partObj);
                                    }
                                }
                            }
                        }
                    }

                    // iterate over elements looking for layers
                    for (XML::Element const * layerElement = root->FirstChildElement("layer"); layerElement != nullptr;
                         layerElement                      = layerElement->NextSiblingElement("layer")) {
                        // defaults
                        double xOffset  = 0.0;
                        double yOffset  = 0.0;
                        double zOffset  = 0.0;
                        double xScale   = 1.0;
                        double yScale   = 1.0;
                        double zScale   = 1.0;
                        double rotation = 0.0;

                        int const xOffsetRetVal = XML::QueryAttribute(layerElement, "x_offset", &xOffset);
                        int const yOffsetRetVal = XML::QueryAttribute(layerElement, "y_offset", &yOffset);
                        XML::QueryAttribute(layerElement, "z_offset", &zOffset);
                        int const xScaleRetVal = XML::QueryAttribute(layerElement, "x_scale", &xScale);
                        int const yScaleRetVal = XML::QueryAttribute(layerElement, "y_scale", &yScale);
                        XML::QueryAttribute(layerElement, "z_scale", &zScale);
                        int const rotationRetVal = XML::QueryAttribute(layerElement, "rotation", &rotation);

                        char const * layerName     = XML::Attribute(layerElement, "id");
                        char const * pathing       = XML::Attribute(layerElement, "pathing");
                        char const * sorting       = XML::Attribute(layerElement, "sorting");
                        char const * gridType      = XML::Attribute(layerElement, "grid_type");
                        char const * layerType     = XML::Attribute(layerElement, "layer_type");
                        char const * layerTypeName = XML::Attribute(layerElement, "layer_type_id");

                        if (xOffsetRetVal == XML::SUCCESS && yOffsetRetVal == XML::SUCCESS &&
                            xScaleRetVal == XML::SUCCESS && yScaleRetVal == XML::SUCCESS &&
                            rotationRetVal == XML::SUCCESS && (layerName != nullptr) && (pathing != nullptr) &&
                            (gridType != nullptr)) {

                            PathingStrategy pathStrategy = CELL_EDGES_ONLY;
                            if (std::string(pathing) == "cell_edges_and_diagonals") {
                                pathStrategy = CELL_EDGES_AND_DIAGONALS;
                            }

                            SortingStrategy sortStrategy = SORTING_CAMERA;
                            if (sorting != nullptr) {
                                if (std::string(sorting) == "location") {
                                    sortStrategy = SORTING_LOCATION;
                                } else if (std::string(sorting) == "camera_and_location") {
                                    sortStrategy = SORTING_CAMERA_AND_LOCATION;
                                }
                            }

                            CellGrid* grid = m_model->getCellGrid(gridType);

                            if (grid != nullptr) {
                                grid->setXShift(xOffset);
                                grid->setXScale(xScale);
                                grid->setYShift(yOffset);
                                grid->setYScale(yScale);
                                grid->setZShift(zOffset);
                                grid->setZScale(zScale);
                                grid->setRotation(rotation);

                                Layer* layer = nullptr;
                                try {
                                    layer = map->createLayer(layerName, grid);
                                } catch (NameClash&) {
                                    // TODO - handle exception
                                    assert(false);
                                }

                                if (layer != nullptr) {
                                    layer->setPathingStrategy(pathStrategy);
                                    layer->setSortingStrategy(sortStrategy);
                                    if (layerType != nullptr) {
                                        if (std::string(layerType) == "walkable") {
                                            layer->setWalkable(true);
                                        } else if (std::string(layerType) == "interact") {
                                            layer->setInteract(true, (layerTypeName != nullptr) ? layerTypeName : "");
                                        }
                                    }

                                    double curr_x = 0;
                                    double curr_y = 0;

                                    for (XML::Element const * instances = layerElement->FirstChildElement("instances");
                                         instances != nullptr;
                                         instances = instances->NextSiblingElement("instances")) {
                                        for (XML::Element const * instance = instances->FirstChildElement("i");
                                             instance != nullptr;
                                             instance = instance->NextSiblingElement("i")) {
                                            double x      = 0;
                                            double y      = 0;
                                            double z      = 0;
                                            int r         = 0;
                                            int stackpos  = 0;
                                            int cellStack = 0;

                                            char const * instanceId = XML::Attribute(instance, "id");
                                            char const * objectId   = XML::Attribute(instance, "o");
                                            char const * costId     = XML::Attribute(instance, "cost_id");

                                            if (objectId == nullptr) {
                                                objectId = XML::Attribute(instance, "object");
                                            }

                                            if (objectId == nullptr) {
                                                objectId = XML::Attribute(instance, "obj");
                                            }

                                            char const * namespaceId = XML::Attribute(instance, "ns");

                                            if (namespaceId == nullptr) {
                                                namespaceId = XML::Attribute(instance, "namespace");
                                            }

                                            int const xRetVal = XML::QueryAttribute(instance, "x", &x);
                                            int const yRetVal = XML::QueryAttribute(instance, "y", &y);
                                            XML::QueryAttribute(instance, "z", &z);
                                            int rRetVal = XML::QueryAttribute(instance, "r", &r);

                                            if (xRetVal == XML::SUCCESS) {
                                                curr_x = x;
                                            } else {
                                                x = ++curr_x;
                                            }

                                            if (yRetVal == XML::SUCCESS) {
                                                curr_y = y;
                                            } else {
                                                y = curr_y;
                                            }

                                            if (rRetVal != XML::SUCCESS) {
                                                rRetVal = XML::QueryAttribute(instance, "rotation", &r);
                                            }

                                            int const stackRetVal =
                                                XML::QueryAttribute(instance, "stackpos", &stackpos);
                                            int const cellStackRetVal =
                                                XML::QueryAttribute(instance, "cellstack", &cellStack);

                                            if (objectId != nullptr) {
                                                if (namespaceId != nullptr) {
                                                    ns = namespaceId;
                                                }

                                                Object* object = m_model->getObject(objectId, ns);

                                                if (object != nullptr) {
                                                    Instance* inst = nullptr;
                                                    if (instanceId != nullptr) {
                                                        inst = layer->createInstance(
                                                            object, ExactModelCoordinate(x, y, z), instanceId);
                                                    } else {
                                                        inst = layer->createInstance(
                                                            object, ExactModelCoordinate(x, y, z));
                                                    }

                                                    if (inst != nullptr) {
                                                        if (rRetVal != XML::SUCCESS) {
                                                            auto* objVisual = object->getVisual<ObjectVisual>();
                                                            std::vector<int> angles;
                                                            objVisual->getStaticImageAngles(angles);
                                                            if (!angles.empty()) {
                                                                r = angles.at(0);
                                                            }
                                                        }

                                                        inst->setRotation(r);

                                                        InstanceVisual* instVisual = InstanceVisual::create(inst);

                                                        if ((instVisual != nullptr) && (stackRetVal == XML::SUCCESS)) {
                                                            instVisual->setStackPosition(stackpos);
                                                        }

                                                        if (cellStackRetVal == XML::SUCCESS) {
                                                            assert(cellStack >= 0);
                                                            assert(
                                                                std::cmp_less_equal(
                                                                    cellStack, std::numeric_limits<uint8_t>::max()));
                                                            inst->setCellStackPosition(static_cast<uint8_t>(cellStack));
                                                        }

                                                        if (costId != nullptr) {
                                                            double cost = 0;
                                                            int const costRetVal =
                                                                XML::QueryAttribute(instance, "cost", &cost);
                                                            if (costRetVal == XML::SUCCESS) {
                                                                inst->setCost(costId, cost);
                                                            }
                                                        }

                                                        if (object->getAction("default") != nullptr) {
                                                            Location const target(layer);

                                                            inst->actRepeat("default", target);
                                                        }
                                                    } else {
                                                        std::ostringstream oss;
                                                        oss << " Failed to create instance of object " << objectId
                                                            << " : " << __FILE__ << " [" << __LINE__ << "]" << '\n';
                                                        FL_ERR(_log(), oss.str());
                                                    }
                                                }
                                            }

                                            // increment % done counter
                                            m_percentDoneListener.incrementCount();
                                        }
                                    }

                                    parseLights(layerElement, layer);
                                    parseSounds(layerElement, layer);
                                }
                            }
                        }

                        // increment % done counter
                        m_percentDoneListener.incrementCount();
                    }

                    // init CellCaches
                    map->initializeCellCaches();
                    // add Cells from xml File
                    for (XML::Element const * cacheElements = root->FirstChildElement("cellcaches");
                         cacheElements != nullptr;
                         cacheElements = cacheElements->NextSiblingElement("cellcaches")) {
                        for (XML::Element const * cacheElement = cacheElements->FirstChildElement("cellcache");
                             cacheElement != nullptr;
                             cacheElement = cacheElement->NextSiblingElement("cellcache")) {
                            double cacheCost     = 1.0;
                            double cacheSpeed    = 1.0;
                            char const * layerId = XML::Attribute(cacheElement, "id");

                            if (layerId != nullptr) {
                                cacheElement->QueryDoubleAttribute("default_cost", &cacheCost);
                                cacheElement->QueryDoubleAttribute("default_speed", &cacheSpeed);

                                Layer* layer = map->getLayer(layerId);
                                if (layer != nullptr) {
                                    CellCache* cache = layer->getCellCache();
                                    if (cache != nullptr) {
                                        int searchNarrow = 0;
                                        cacheElement->QueryIntAttribute("search_narrow", &searchNarrow);
                                        cache->setSearchNarrowCells(searchNarrow != 0);

                                        cache->setDefaultCostMultiplier(cacheCost);
                                        cache->setDefaultSpeedMultiplier(cacheSpeed);
                                        for (XML::Element const * cellElement = cacheElement->FirstChildElement("cell");
                                             cellElement != nullptr;
                                             cellElement = cellElement->NextSiblingElement("cell")) {
                                            int cellX   = 0;
                                            int cellY   = 0;
                                            int success = cellElement->QueryIntAttribute("x", &cellX);
                                            success &= cellElement->QueryIntAttribute("y", &cellY);
                                            if (success == XML::SUCCESS) {
                                                ModelCoordinate const mc(cellX, cellY);
                                                Cell* cell = cache->createCell(mc);

                                                char const * cellBlocker = XML::Attribute(cellElement, "blocker_type");
                                                if (cellBlocker != nullptr) {
                                                    if (std::string(cellBlocker) == "no_blocker") {
                                                        CellTypeInfo const cti = CTYPE_CELL_NO_BLOCKER;
                                                        cell->setCellType(cti);
                                                    } else if (std::string(cellBlocker) == "blocker") {
                                                        CellTypeInfo const cti = CTYPE_CELL_BLOCKER;
                                                        cell->setCellType(cti);
                                                    }
                                                }

                                                double cellCost  = 1.0;
                                                double cellSpeed = 1.0;
                                                success = cellElement->QueryDoubleAttribute("default_cost", &cellCost);
                                                if (success == XML::SUCCESS) {
                                                    cell->setCostMultiplier(cellCost);
                                                }
                                                success =
                                                    cellElement->QueryDoubleAttribute("default_speed", &cellSpeed);
                                                if (success == XML::SUCCESS) {
                                                    cell->setSpeedMultiplier(cellSpeed);
                                                }

                                                int isNarrow = 0;
                                                cellElement->QueryIntAttribute("narrow", &isNarrow);
                                                if (isNarrow != 0) {
                                                    cache->addNarrowCell(cell);
                                                }
                                                // add cost with given id to cell
                                                for (XML::Element const * costElement =
                                                         cellElement->FirstChildElement("cost");
                                                     costElement != nullptr;
                                                     costElement = costElement->NextSiblingElement("cost")) {
                                                    char const * costId = XML::Attribute(costElement, "id");
                                                    double cost         = 1.0;
                                                    success = costElement->QueryDoubleAttribute("value", &cost);
                                                    if ((costId != nullptr) && success == XML::SUCCESS) {
                                                        cache->registerCost(costId, cost);
                                                        cache->addCellToCost(costId, cell);
                                                    }
                                                }
                                                // add area to cell
                                                for (XML::Element const * areaElement =
                                                         cellElement->FirstChildElement("area");
                                                     areaElement != nullptr;
                                                     areaElement = areaElement->NextSiblingElement("area")) {
                                                    char const * areaId = XML::Attribute(areaElement, "id");
                                                    if (areaId != nullptr) {
                                                        cache->addCellToArea(areaId, cell);
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    // finalize CellCaches
                    map->finalizeCellCaches();
                    // add Transistions
                    for (XML::Element const * cacheElements = root->FirstChildElement("cellcaches");
                         cacheElements != nullptr;
                         cacheElements = cacheElements->NextSiblingElement("cellcaches")) {
                        for (XML::Element const * cacheElement = cacheElements->FirstChildElement("cellcache");
                             cacheElement != nullptr;
                             cacheElement = cacheElement->NextSiblingElement("cellcache")) {
                            char const * layerId = XML::Attribute(cacheElement, "id");
                            if (layerId != nullptr) {
                                Layer* layer = map->getLayer(layerId);
                                if (layer != nullptr) {
                                    CellCache* cache = layer->getCellCache();
                                    if (cache != nullptr) {
                                        for (XML::Element const * cellElement = cacheElement->FirstChildElement("cell");
                                             cellElement != nullptr;
                                             cellElement = cellElement->NextSiblingElement("cell")) {
                                            int cellX   = 0;
                                            int cellY   = 0;
                                            int success = cellElement->QueryIntAttribute("x", &cellX);
                                            success &= cellElement->QueryIntAttribute("y", &cellY);
                                            if (success == XML::SUCCESS) {
                                                ModelCoordinate const mc(cellX, cellY);
                                                Cell* cell = cache->getCell(mc);
                                                if (cell == nullptr) {
                                                    continue;
                                                }
                                                for (XML::Element const * transitionElement =
                                                         cellElement->FirstChildElement("transition");
                                                     transitionElement != nullptr;
                                                     transitionElement =
                                                         transitionElement->NextSiblingElement("transition")) {
                                                    int targetX = 0;
                                                    int targetY = 0;
                                                    int targetZ = 0;
                                                    success     = transitionElement->QueryIntAttribute("x", &targetX);
                                                    success &= transitionElement->QueryIntAttribute("y", &targetY);
                                                    transitionElement->QueryIntAttribute("z", &targetZ);
                                                    if (success == XML::SUCCESS) {
                                                        ModelCoordinate const mc_target(targetX, targetY, targetZ);
                                                        Layer* targetLayer = nullptr;
                                                        char const * targetLayerId =
                                                            XML::Attribute(transitionElement, "id");
                                                        if (targetLayerId != nullptr) {
                                                            targetLayer = map->getLayer(targetLayerId);
                                                        }
                                                        if (targetLayer == nullptr) {
                                                            targetLayer = layer;
                                                        }

                                                        int immediate = 0;
                                                        transitionElement->QueryIntAttribute("immediate", &immediate);
                                                        cell->createTransition(targetLayer, mc_target, immediate != 0);
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    for (XML::Element const * triggerElements = root->FirstChildElement("triggers");
                         triggerElements != nullptr;
                         triggerElements = triggerElements->NextSiblingElement("triggers")) {
                        int triggerVersion = 0; // missing = original schema
                        triggerElements->QueryIntAttribute("version", &triggerVersion);
                        if (triggerVersion > kTriggerSchemaVersion) {
                            FL_WARN(
                                _log(),
                                std::format(
                                    "MapLoader: trigger schema version {} is newer than supported version {}; "
                                    "unknown fields will be ignored",
                                    triggerVersion,
                                    kTriggerSchemaVersion));
                        }
                        TriggerController* triggerController = map->getTriggerController();
                        for (XML::Element const * triggerElement = triggerElements->FirstChildElement("trigger");
                             triggerElement != nullptr;
                             triggerElement = triggerElement->NextSiblingElement("trigger")) {
                            char const * triggerName = XML::Attribute(triggerElement, "name");
                            int triggered            = 0;
                            int allInstances         = 0;
                            triggerElement->QueryIntAttribute("triggered", &triggered);
                            triggerElement->QueryIntAttribute("all_instances", &allInstances);

                            Trigger* trigger = triggerController->createTrigger(triggerName);
                            if (triggered > 0) {
                                trigger->setTriggered();
                            }
                            if (allInstances > 0) {
                                trigger->enableForAllInstances();
                            }

                            char const * instanceId = XML::Attribute(triggerElement, "attached_instance");
                            char const * layerId    = XML::Attribute(triggerElement, "attached_layer");
                            if ((instanceId != nullptr) && (layerId != nullptr)) {
                                Layer* layer = map->getLayer(layerId);
                                if (layer != nullptr) {
                                    Instance* instance = layer->getInstance(instanceId);
                                    if (instance != nullptr) {
                                        trigger->attach(instance);
                                    }
                                }
                            }
                            for (XML::Element const * assignElement = triggerElement->FirstChildElement("assign");
                                 assignElement != nullptr;
                                 assignElement = assignElement->NextSiblingElement("assign")) {
                                layerId = XML::Attribute(assignElement, "layer_id");
                                if (layerId == nullptr) {
                                    continue;
                                }
                                int x = 0;
                                int y = 0;
                                assignElement->QueryIntAttribute("x", &x);
                                assignElement->QueryIntAttribute("y", &y);
                                Layer* layer = map->getLayer(layerId);
                                if (layer != nullptr) {
                                    trigger->assign(layer, ModelCoordinate(x, y));
                                }
                            }
                            for (XML::Element const * enabledElement = triggerElement->FirstChildElement("enabled");
                                 enabledElement != nullptr;
                                 enabledElement = enabledElement->NextSiblingElement("enabled")) {
                                layerId    = XML::Attribute(enabledElement, "layer_id");
                                instanceId = XML::Attribute(enabledElement, "instance_id");
                                if ((instanceId == nullptr) || (layerId == nullptr)) {
                                    continue;
                                }
                                Layer* layer = map->getLayer(layerId);
                                if (layer != nullptr) {
                                    Instance* instance = layer->getInstance(instanceId);
                                    if (instance != nullptr) {
                                        trigger->enableForInstance(instance);
                                    }
                                }
                            }
                            auto& definition = trigger->getDefinition();
                            int enabled      = 1;
                            triggerElement->QueryIntAttribute("enabled", &enabled);
                            definition.startEnabled = enabled != 0;
                            int resetOnMapLoad      = 0;
                            triggerElement->QueryIntAttribute("reset_on_map_load", &resetOnMapLoad);
                            definition.resetOnMapLoad = resetOnMapLoad != 0;

                            int once   = 1;
                            int repeat = 0;
                            triggerElement->QueryIntAttribute("once", &once);
                            triggerElement->QueryIntAttribute("repeat", &repeat);
                            definition.policy.firePolicy =
                                (once == 0 || repeat != 0) ? TriggerFirePolicy::REPEAT : TriggerFirePolicy::ONCE;
                            unsigned int delay    = 0;
                            unsigned int cooldown = 0;
                            unsigned int maxFires = 0;
                            triggerElement->QueryUnsignedAttribute("delay", &delay);
                            triggerElement->QueryUnsignedAttribute("cooldown", &cooldown);
                            triggerElement->QueryUnsignedAttribute("max_fires", &maxFires);
                            definition.policy.delayMs    = delay;
                            definition.policy.cooldownMs = cooldown;
                            if (maxFires > 0) {
                                definition.policy.maxFires   = maxFires;
                                definition.policy.firePolicy = TriggerFirePolicy::REPEAT;
                            }

                            for (XML::Element const * conditionElement = triggerElement->FirstChildElement("condition");
                                 conditionElement != nullptr;
                                 conditionElement = conditionElement->NextSiblingElement("condition")) {
                                char const * type = XML::Attribute(conditionElement, "type");
                                int conditionId   = -1;
                                conditionElement->QueryIntAttribute("id", &conditionId);
                                if (type == nullptr && conditionId == -1) {
                                    FL_WARN(_log(), "MapLoader: trigger condition has neither type nor id; skipping");
                                    continue;
                                }
                                if (type == nullptr) {
                                    if (conditionId >= 0 && conditionId <= INSTANCE_TRIGGER_DELETE) {
                                        trigger->addTriggerCondition(static_cast<TriggerCondition>(conditionId));
                                    } else {
                                        FL_WARN(_log(), "MapLoader: unknown legacy trigger condition id; skipping");
                                    }
                                    continue;
                                }

                                TriggerConditionSpec spec;
                                std::string const typeName(type);
                                if (typeName == "cell_enter") {
                                    spec.type = TriggerConditionType::CELL_ENTER;
                                } else if (typeName == "cell_exit") {
                                    spec.type = TriggerConditionType::CELL_EXIT;
                                } else if (typeName == "blocking_change") {
                                    spec.type = TriggerConditionType::CELL_BLOCKING_CHANGE;
                                } else if (typeName == "instance_change") {
                                    spec.type = TriggerConditionType::INSTANCE_CHANGE;
                                } else if (typeName == "instance_delete") {
                                    spec.type = TriggerConditionType::INSTANCE_DELETE;
                                } else if (typeName == "distance") {
                                    spec.type = TriggerConditionType::DISTANCE;
                                } else if (typeName == "timer") {
                                    spec.type = TriggerConditionType::TIMER;
                                } else if (typeName == "script") {
                                    spec.type = TriggerConditionType::SCRIPT;
                                } else {
                                    FL_WARN(
                                        _log(),
                                        std::format(
                                            "MapLoader: unknown trigger condition type '{}'; skipping", typeName));
                                    continue;
                                }

                                char const * subject  = XML::Attribute(conditionElement, "subject");
                                char const * instance = XML::Attribute(conditionElement, "instance");
                                char const * target   = XML::Attribute(conditionElement, "target");
                                if (subject == nullptr) {
                                    subject = instance != nullptr ? instance : "";
                                }
                                spec.subjectName = subject;
                                spec.targetName  = target != nullptr ? target : "";
                                if (XML::Attribute(conditionElement, "radius") != nullptr) {
                                    conditionElement->QueryDoubleAttribute("radius", &spec.radius);
                                }
                                unsigned int mask = 0;
                                if (conditionElement->QueryUnsignedAttribute("mask", &mask) == XML::SUCCESS) {
                                    spec.changeMask = mask;
                                }
                                unsigned int interval = 0;
                                if (conditionElement->QueryUnsignedAttribute("interval", &interval) == XML::SUCCESS) {
                                    spec.intervalMs = interval;
                                }
                                int timerRepeat = 0;
                                conditionElement->QueryIntAttribute("repeat", &timerRepeat);
                                spec.timerRepeat     = timerRepeat != 0;
                                char const * handler = XML::Attribute(conditionElement, "handler");
                                spec.scriptHandler   = handler != nullptr ? handler : "";
                                char const * layer   = XML::Attribute(conditionElement, "layer");
                                spec.layerName       = layer != nullptr ? layer : "";
                                double x             = 0.0;
                                double y             = 0.0;
                                double z             = 0.0;
                                conditionElement->QueryDoubleAttribute("x", &x);
                                conditionElement->QueryDoubleAttribute("y", &y);
                                conditionElement->QueryDoubleAttribute("z", &z);
                                spec.point    = ExactModelCoordinate(x, y, z);
                                spec.usePoint = spec.type == TriggerConditionType::DISTANCE && spec.targetName.empty();
                                trigger->addConditionSpec(spec);
                            }

                            for (XML::Element const * actionElement = triggerElement->FirstChildElement("action");
                                 actionElement != nullptr;
                                 actionElement = actionElement->NextSiblingElement("action")) {
                                char const * handler = XML::Attribute(actionElement, "handler");
                                if (handler == nullptr) {
                                    FL_WARN(_log(), "MapLoader: trigger action has no handler; skipping");
                                    continue;
                                }
                                TriggerActionSpec action;
                                action.type    = TriggerActionType::SCRIPT;
                                action.handler = handler;
                                trigger->addActionSpec(action);
                            }
                        }
                    }

                    for (XML::Element const * cameraElement = root->FirstChildElement("camera");
                         cameraElement != nullptr;
                         cameraElement = cameraElement->NextSiblingElement("camera")) {
                        char const * cameraId = XML::Attribute(cameraElement, "id");

                        int refCellWidth  = 0;
                        int refCellHeight = 0;
                        int success       = cameraElement->QueryIntAttribute("ref_cell_width", &refCellWidth);
                        success &= cameraElement->QueryIntAttribute("ref_cell_height", &refCellHeight);

                        if ((cameraId != nullptr) && success == XML::SUCCESS) {
                            double tilt     = 0.0;
                            double zoom     = 1.0;
                            double rotation = 0.0;
                            double zToY     = 0.0;
                            cameraElement->QueryDoubleAttribute("tilt", &tilt);
                            cameraElement->QueryDoubleAttribute("zoom", &zoom);
                            cameraElement->QueryDoubleAttribute("rotation", &rotation);
                            success = cameraElement->QueryDoubleAttribute("ztoy", &zToY);

                            char const * viewport = XML::Attribute(cameraElement, "viewport");

                            Camera* cam = nullptr;

                            if (viewport != nullptr) {
                                // parse out the viewport parameters
                                IntVector viewportParameters = tokenize(viewport, ',');

                                // make sure the right number of viewport parameters were parsed
                                if (viewportParameters.size() == 4) {
                                    Rect const rect(
                                        viewportParameters.at(0),
                                        viewportParameters.at(1),
                                        viewportParameters.at(2),
                                        viewportParameters.at(3));

                                    try {
                                        cam = map->addCamera(cameraId, rect);
                                    } catch (NameClash&) {
                                        // TODO - handle exception
                                        assert(false);
                                    }
                                }
                            } else {
                                uint32_t const screenWidth  = m_renderBackend->getScreenWidth();
                                uint32_t const screenHeight = m_renderBackend->getScreenHeight();
                                assert(screenWidth <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()));
                                assert(screenHeight <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()));
                                Rect const rect(
                                    0, 0, static_cast<int32_t>(screenWidth), static_cast<int32_t>(screenHeight));

                                try {
                                    cam = map->addCamera(cameraId, rect);
                                } catch (NameClash&) {
                                    // TODO - handle exception
                                    assert(false);
                                }
                            }

                            if (cam != nullptr) {
                                assert(refCellWidth >= 0);
                                assert(refCellHeight >= 0);
                                cam->setCellImageDimensions(
                                    static_cast<uint32_t>(refCellWidth), static_cast<uint32_t>(refCellHeight));
                                cam->setRotation(rotation);
                                cam->setTilt(tilt);
                                cam->setZoom(zoom);
                                if (success == XML::SUCCESS) {
                                    cam->setZToY(zToY);
                                }

                                // active instance renderer for camera
                                InstanceRenderer* instanceRenderer = InstanceRenderer::getInstance(cam);
                                if (instanceRenderer != nullptr) {
                                    instanceRenderer->activateAllLayers(map);
                                }
                            }
                        }

                        // increment % done counter
                        m_percentDoneListener.incrementCount();
                    }
                }
            }
        }

        createLightNodes(map);

        return map;
    }

    void MapLoader::parseLights(XML::Element const * layerElement, Layer* layer)
    {
        assert("layerElement required" && layerElement);
        assert("layer required" && layer);

        XML::Element const * lightsElement = layerElement->FirstChildElement("lights");
        if (lightsElement == nullptr) {
            return;
        }

        for (XML::Element const * lightElement = lightsElement->FirstChildElement("l"); lightElement != nullptr;
             lightElement                      = lightElement->NextSiblingElement("l")) {
            LightData ld;
            ld.layerName = layer->getName();

            char const * groupStr = XML::Attribute(lightElement, "group");
            if (groupStr == nullptr) {
                continue;
            }
            ld.group = groupStr;

            char const * type = XML::Attribute(lightElement, "type");
            if (type == nullptr) {
                continue;
            }
            ld.type = type;

            char const * instanceName = XML::Attribute(lightElement, "instance");
            if (instanceName != nullptr) {
                ld.instanceName = instanceName;
            }

            XML::QueryAttribute(lightElement, "x", &ld.x);
            XML::QueryAttribute(lightElement, "y", &ld.y);

            int src = -1;
            int dst = -1;
            XML::QueryAttribute(lightElement, "src", &src);
            XML::QueryAttribute(lightElement, "dst", &dst);
            ld.srcBlend = src;
            ld.dstBlend = dst;

            XML::QueryAttribute(lightElement, "s_ref", &ld.sRef);
            XML::QueryAttribute(lightElement, "a_ref", &ld.aRef);

            char const * camId = XML::Attribute(lightElement, "camera_id");
            if (camId != nullptr) {
                ld.cameraId = camId;
            }

            if (ld.type == "simple") {
                XML::QueryAttribute(lightElement, "radius", &ld.radius);
                XML::QueryAttribute(lightElement, "subdivisions", &ld.subdivisions);
                XML::QueryAttribute(lightElement, "intensity", &ld.intensity);
                XML::QueryAttribute(lightElement, "xstretch", &ld.xstretch);
                XML::QueryAttribute(lightElement, "ystretch", &ld.ystretch);

                char const * colorStr = XML::Attribute(lightElement, "color");
                if (colorStr != nullptr) {
                    IntVector const color = tokenize(colorStr, ',');
                    if (color.size() >= 3) {
                        ld.colorR = color.at(0);
                        ld.colorG = color.at(1);
                        ld.colorB = color.at(2);
                    }
                }
            } else if (ld.type == "image") {
                char const * imagePath = XML::Attribute(lightElement, "image");
                if (imagePath == nullptr) {
                    continue;
                }
                fs::path fullPath(m_mapDirectory);
                fullPath /= imagePath;
                ld.imagePath = fullPath.string();
            } else if (ld.type == "animation") {
                char const * animationPath = XML::Attribute(lightElement, "animation");
                if (animationPath == nullptr) {
                    continue;
                }
                fs::path fullPath(m_mapDirectory);
                fullPath /= animationPath;
                ld.animationPath = fullPath.string();
            } else {
                continue;
            }

            m_lightData.push_back(ld);
        }
    }

    void MapLoader::parseSounds(XML::Element const * layerElement, Layer* layer)
    {
        assert("layerElement required" && layerElement);
        assert("layer required" && layer);

        XML::Element const * soundsElement = layerElement->FirstChildElement("sounds");
        if (soundsElement == nullptr) {
            return;
        }

        for (XML::Element const * soundElement = soundsElement->FirstChildElement("sound"); soundElement != nullptr;
             soundElement                      = soundElement->NextSiblingElement("sound")) {
            char const * file = XML::Attribute(soundElement, "file");
            if (file == nullptr) {
                continue;
            }
            FL_LOG(
                _log(),
                "Sound file '" + std::string(file) + "' found on layer '" + layer->getName() +
                    "' - sound emitters not yet implemented in loader");
        }
    }

    void MapLoader::createLightNodes(Map* map)
    {
        assert("map required" && map);

        if (m_lightData.empty()) {
            return;
        }

        auto const & cameras = map->getCameras();
        if (cameras.empty()) {
            return;
        }

        std::map<std::string, Camera*> cameraMap;
        for (auto const & cam : cameras) {
            cameraMap[cam->getName()] = cam.get();
        }

        Camera* defaultCamera = cameras.at(0).get();

        for (LightData const & ld : m_lightData) {
            Layer* layer = map->getLayer(ld.layerName);
            if (layer == nullptr) {
                FL_WARN(_log(), "Light references unknown layer '" + ld.layerName + "'");
                continue;
            }

            Instance* instance = nullptr;
            if (!ld.instanceName.empty()) {
                instance = layer->getInstance(ld.instanceName);
                if (instance == nullptr) {
                    FL_WARN(
                        _log(),
                        "Light references unknown instance '" + ld.instanceName + "' on layer '" + ld.layerName + "'");
                }
            }

            RendererNode const node(
                instance != nullptr ? RendererNode(instance, layer, Point(ld.x, ld.y)) :
                                      RendererNode(layer, Point(ld.x, ld.y)));

            Camera* cam = defaultCamera;
            if (!ld.cameraId.empty()) {
                auto it = cameraMap.find(ld.cameraId);
                if (it != cameraMap.end()) {
                    cam = it->second;
                }
            }

            LightRenderer* renderer = LightRenderer::getInstance(cam);
            if (renderer == nullptr) {
                continue;
            }

            if (ld.type == "simple") {
                renderer->addSimpleLight(
                    ld.group,
                    node,
                    static_cast<uint8_t>(ld.intensity),
                    ld.radius,
                    ld.subdivisions,
                    ld.xstretch,
                    ld.ystretch,
                    static_cast<uint8_t>(ld.colorR),
                    static_cast<uint8_t>(ld.colorG),
                    static_cast<uint8_t>(ld.colorB),
                    ld.srcBlend,
                    ld.dstBlend);
            } else if (ld.type == "image") {
                ImagePtr const image = m_imageManager->create(ld.imagePath);
                renderer->addImage(ld.group, node, image, ld.srcBlend, ld.dstBlend);
            } else if (ld.type == "animation") {
                if (m_objectLoader) {
                    AnimationLoaderPtr const animLoader = m_objectLoader->getAnimationLoader();
                    if (animLoader) {
                        std::vector<AnimationPtr> const anims = animLoader->loadMultiple(ld.animationPath);
                        if (!anims.empty()) {
                            renderer->addAnimation(ld.group, node, anims.at(0), ld.srcBlend, ld.dstBlend);
                        }
                    }
                }
            }

            if (ld.sRef != -1) {
                renderer->addStencilTest(ld.group, static_cast<uint8_t>(ld.sRef));
            }
        }

        m_lightData.clear();
    }

    void MapLoader::setObjectLoader(FIFE::ObjectLoaderPtr const & objectLoader)
    {
        assert(objectLoader);

        m_objectLoader = objectLoader;
    }

    FIFE::ObjectLoaderPtr MapLoader::getObjectLoader()
    {
        return m_objectLoader;
    }

    void MapLoader::setAnimationLoader(FIFE::AnimationLoaderPtr const & animationLoader)
    {
        assert(animationLoader);

        m_objectLoader->setAnimationLoader(animationLoader);
    }

    FIFE::AnimationLoaderPtr MapLoader::getAnimationLoader()
    {
        if (m_objectLoader) {
            return m_objectLoader->getAnimationLoader();
        }
        return {};
    }

    void MapLoader::setAtlasLoader(FIFE::AtlasLoaderPtr const & atlasLoader)
    {
        assert(atlasLoader);

        m_objectLoader->setAtlasLoader(atlasLoader);
    }

    FIFE::AtlasLoaderPtr MapLoader::getAtlasLoader()
    {
        if (m_objectLoader) {
            return m_objectLoader->getAtlasLoader();
        }
        return {};
    }

    bool MapLoader::isLoadable(std::string const & filename) const
    {
        fs::path const mapPath(filename);

        XML::Document mapFile;

        std::string const mapFilename = mapPath.string();

        try {
            auto data = m_vfs->open(mapFilename);

            if (data != nullptr) {
                if (data->getDataLength() != 0) {
                    std::string const xml = data->readString(data->getDataLength());

                    if (!XML::Parse(mapFile, xml)) {
                        return false;
                    }

                    XML::Element const * root = mapFile.RootElement();

                    if (root != nullptr) {
                        char const * loaderName = XML::Attribute(root, "loader");

                        // if the file does not specify a loader but was opened and parsed
                        // correctly then we know we have a compatible extension so we will
                        // attempt to load it, if it does specify a loader then the loader
                        // name will be checked
                        if ((loaderName == nullptr) || (std::string(loaderName) == getLoaderName())) {
                            return true;
                        }
                    }
                }
            }
        } catch (NotFound& e) {
            FL_ERR(_log(), e.what());

            return false;
        }

        return false;
    }

    void MapLoader::loadImportFile(std::string const & file, std::string const & directory)
    {
        if (!file.empty()) {
            fs::path importFilePath(directory);
            importFilePath /= file;

            std::string const importFileString = importFilePath.string();
            if (m_objectLoader && m_objectLoader->getAtlasLoader() &&
                m_objectLoader->getAtlasLoader()->isLoadable(importFileString)) {
                m_objectLoader->getAtlasLoader()->loadMultiple(importFileString);
            }
            if (m_objectLoader && m_objectLoader->getAnimationLoader() &&
                m_objectLoader->getAnimationLoader()->isLoadable(importFileString)) {
                m_objectLoader->getAnimationLoader()->loadMultiple(importFileString);
            }
            if (m_objectLoader && m_objectLoader->isLoadable(importFileString)) {
                m_objectLoader->load(importFileString);
            }
        }
    }

    void MapLoader::loadImportDirectory(std::string const & directory)
    {
        if (!directory.empty()) {
            fs::path const importDirectory(directory);
            std::string const importDirectoryString = importDirectory.string();

            std::set<std::string> const files = m_vfs->listFiles(importDirectoryString);

            // load all xml files in the directory
            std::set<std::string>::iterator iter;
            for (iter = files.begin(); iter != files.end(); ++iter) {
                // TODO - vtchill - may need a way to allow clients to load things other
                // than .xml and .zip files
                std::string const ext = GetExtension(*iter);
                if (ext == ".xml" || ext == ".zip") {
                    loadImportFile(*iter, importDirectoryString);
                }
            }

            std::set<std::string> const nestedDirectories = m_vfs->listDirectories(importDirectoryString);
            for (iter = nestedDirectories.begin(); iter != nestedDirectories.end(); ++iter) {
                // do not attempt to load anything from a .svn directory
                if (!iter->contains(".svn")) {
                    loadImportDirectory(importDirectoryString + "/" + *iter);
                }
            }
        }
    }

    void MapLoader::addPercentDoneListener(PercentDoneListener* listener)
    {
        m_percentDoneListener.addListener(listener);
    }

    std::string const & MapLoader::getLoaderName() const
    {
        return m_loaderName;
    }

    MapLoader* createDefaultMapLoader(Model* model, VFS* vfs, ImageManager* imageManager, RenderBackend* renderBackend)
    {
        return std::make_unique<MapLoader>(model, vfs, imageManager, renderBackend).release();
    }
} // namespace FIFE
