// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "instance.h"

// Standard C++ library includes
#include <algorithm>
#include <format>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

// 3rd party library includes
// #include <SDL.h>

// FIFE includes
#include "audio/soundsource.h"
#include "model/metamodel/action.h"
#include "model/metamodel/grids/cellgrid.h"
#include "model/metamodel/ipather.h"
#include "model/metamodel/timeprovider.h"
#include "model/structures/cellcache.h"
#include "model/structures/instancetree.h"
#include "model/structures/layer.h"
#include "model/structures/map.h"
#include "pathfinder/route.h"
#include "util/base/exception.h"
#include "util/log/logger.h"
#include "util/math/fife_math.h"
#include "util/time/sdltimecompat.h"
#include "util/time/timemanager.h"
#include "view/visual.h"

namespace FIFE
{
    namespace
    {
        Logger& _log()
        {
            static Logger log(LM_INSTANCE);
            return log;
        }
    } // namespace

    class ActionInfo
    {
        public:
            ActionInfo(IPather* pather, std::weak_ptr<void> patherLifetime, [[maybe_unused]] Location const & curloc) :
                m_pather(pather), m_patherLifetime(std::move(patherLifetime))
            {
            }

            ~ActionInfo()
            {
                if ((m_route != nullptr) && m_delete_route) {
                    int32_t const sessionId = m_route->getSessionId();
                    // The pather is not owned by the action. Its proxy may have
                    // been released before this action was finalized; only
                    // cancel the session while the pather is still alive.
                    if ((sessionId != -1) && !m_patherLifetime.expired()) {
                        m_pather->cancelSession(sessionId);
                    }
                    delete m_route;
                }
            }
            ActionInfo(ActionInfo const &)            = delete;
            ActionInfo& operator=(ActionInfo const &) = delete;
            ActionInfo(ActionInfo&&)                  = delete;
            ActionInfo& operator=(ActionInfo&&)       = delete;

            // Current action, owned by object
            Action* m_action{nullptr};
            // expires when the non-owning action is destroyed
            std::weak_ptr<void> m_actionLifetime;
            // target location for ongoing movement
            std::unique_ptr<Location> m_target;
            // current movement speed
            double m_speed{0};
            // should action be repeated? used only for non-moving actions, moving ones repeat until movement is
            // finished
            bool m_repeating{false};
            // action start time (ticks)
            uint64_t m_action_start_time{0};
            // action offset time (ticks) for resuming an action
            uint64_t m_action_offset_time{0};
            // ticks since last call
            uint64_t m_prev_call_time{0};
            // pather (non-owning)
            IPather* m_pather;
            // expires when the non-owning pather is destroyed
            std::weak_ptr<void> m_patherLifetime;
            // leader for follow activity
            Instance* m_leader{nullptr};
            // pointer to route that contain path and additional information
            Route* m_route{nullptr};
            bool m_delete_route{true};
    };

    class SayInfo
    {
        public:
            SayInfo(std::string txt, uint64_t duration) : m_txt(std::move(txt)), m_duration(duration)
            {
            }

            std::string m_txt;
            uint64_t m_duration;
            uint64_t m_start_time{0};
    };

    Instance::InstanceActivity::InstanceActivity(Instance& source) :
        m_location(source.m_location),
        m_oldLocation(source.m_location),
        m_action(nullptr),
        m_speed(0),
        m_rotation(source.m_rotation),
        m_oldRotation(source.m_rotation),
        m_timeMultiplier(1.0),
        m_additional(ICHANGE_NO_CHANGES),
        m_blocking(source.m_blocking)
    {
    }

    Instance::InstanceActivity::~InstanceActivity() = default;

    void Instance::InstanceActivity::update(Instance& source)
    {
        source.m_changeInfo = ICHANGE_NO_CHANGES;
        if (m_additional != ICHANGE_NO_CHANGES) {
            source.m_changeInfo = m_additional;
            m_additional        = ICHANGE_NO_CHANGES;
        }
        if (m_location != source.m_location) {
            source.m_changeInfo |= ICHANGE_LOC;
            if (m_location.getLayerCoordinates() != source.m_location.getLayerCoordinates()) {
                m_oldLocation.setLayer(m_location.getLayer());
                m_oldLocation.setLayerCoordinates(m_location.getLayerCoordinates());
                source.m_changeInfo |= ICHANGE_CELL;
            }
            m_location = source.m_location;
        }
        if (m_rotation != source.m_rotation) {
            m_oldRotation = m_rotation;
            source.m_changeInfo |= ICHANGE_ROTATION;
            m_rotation = source.m_rotation;
        }
        if ((m_actionInfo != nullptr) && (m_speed != m_actionInfo->m_speed)) {
            source.m_changeInfo |= ICHANGE_SPEED;
            m_speed = m_actionInfo->m_speed;
        }
        if ((m_actionInfo != nullptr) && (m_action != m_actionInfo->m_action)) {
            source.m_changeInfo |= ICHANGE_ACTION;
            m_action = m_actionInfo->m_action;
        }
        if ((m_timeProvider != nullptr) && (m_timeMultiplier != m_timeProvider->getMultiplier())) {
            source.m_changeInfo |= ICHANGE_TIME_MULTIPLIER;
            m_timeMultiplier = m_timeProvider->getMultiplier();
        }
        if ((m_sayInfo != nullptr) && (m_sayText != m_sayInfo->m_txt)) {
            source.m_changeInfo |= ICHANGE_SAYTEXT;
            m_sayText = m_sayInfo->m_txt;
        }
        if (m_blocking != source.m_blocking) {
            source.m_changeInfo |= ICHANGE_BLOCK;
            m_blocking = source.m_blocking;
        }

        if (source.m_changeInfo != ICHANGE_NO_CHANGES) {
            auto i = m_changeListeners.begin();
            while (i != m_changeListeners.end()) {
                if (nullptr != *i) {
                    (*i)->onInstanceChanged(&source, source.m_changeInfo);
                }
                ++i;
            }
            // Really remove "removed" listeners.
            auto [first, last] = std::ranges::remove(m_changeListeners, nullptr);
            m_changeListeners.erase(first, last);
        }
    }

    Instance::Instance(Object* object, Location const & location, std::string const & identifier) :
        m_name(identifier),
        m_rotation(0),
        m_location(location),
        m_costId(object->getCostId()),

        m_activity(nullptr),
        m_object(object),
        m_visual(nullptr),
        m_mainMultiInstance(nullptr),
        m_cost(object->getCost()),
        m_changeInfo(ICHANGE_NO_CHANGES),
        m_ownObject(false),
        m_blocking(object->isBlocking()),
        m_overrideBlocking(false),
        m_cellStackPos(object->getCellStackPosition()),
        m_specialCost(object->isSpecialCost())
    {
        // create multi object instances
        if (object->isMultiObject()) {
            m_mainMultiInstance              = this;
            uint32_t count                   = 0;
            Layer* layer                     = m_location.getLayer();
            ExactModelCoordinate const & emc = m_location.getExactLayerCoordinatesRef();

            // W6-T5: Validate no overlap with existing blocking instances on sub-cells
            if (layer != nullptr) {
                CellCache* cache      = layer->getCellCache();
                CellGrid const * grid = layer->getCellGrid();
                if (cache != nullptr && grid != nullptr) {
                    std::set<Object*> const & overlapCheck = object->getMultiParts();
                    for (auto const * part : overlapCheck) {
                        if (part == m_object) {
                            continue;
                        }
                        std::vector<ModelCoordinate> const partcoords = part->getMultiPartCoordinates(m_rotation);
                        for (auto const & coord : partcoords) {
                            ModelCoordinate const absMc(
                                static_cast<int32_t>(emc.x) + coord.x,
                                static_cast<int32_t>(emc.y) + coord.y,
                                static_cast<int32_t>(emc.z) + coord.z);
                            Cell const * cell = cache->getCell(absMc);
                            if (cell != nullptr && (cell->getCellType() == CTYPE_STATIC_BLOCKER ||
                                                    cell->getCellType() == CTYPE_DYNAMIC_BLOCKER ||
                                                    cell->getCellType() == CTYPE_CELL_BLOCKER)) {
                                // Cell blocked by existing instance — reject placement
                                return;
                            }
                        }
                    }
                }
            }

            std::set<Object*> const & multis = object->getMultiParts();
            auto it                          = multis.begin();
            for (; it != multis.end(); ++it, ++count) {
                if (*it == m_object) {
                    continue;
                }
                // temporarily sync part properties from main object so sub-instances
                // inherit the correct blocking state from the part's Object template
                bool const origPartBlocking = (*it)->isBlocking();
                bool const origPartStatic   = (*it)->isStatic();
                if (origPartBlocking != m_blocking) {
                    (*it)->setBlocking(m_blocking);
                }
                if (origPartStatic != m_object->isStatic()) {
                    (*it)->setStatic(m_object->isStatic());
                }
                std::vector<ModelCoordinate> partcoords = (*it)->getMultiPartCoordinates(m_rotation);
                auto coordit                            = partcoords.begin();
                for (; coordit != partcoords.end(); ++coordit) {
                    ExactModelCoordinate const tmp_emc(
                        emc.x + (*coordit).x, emc.y + (*coordit).y, emc.z + (*coordit).z);
                    std::ostringstream counter;
                    counter << count;
                    Instance* instance = layer->createInstance(*it, tmp_emc, identifier + counter.str());
                    InstanceVisual::create(instance);
                    m_multiInstances.push_back(instance);
                    instance->addDeleteListener(this);
                    instance->setMainMultiInstance(this);
                }
                // restore original part properties
                if (origPartBlocking != m_blocking) {
                    (*it)->setBlocking(origPartBlocking);
                }
                if (origPartStatic != m_object->isStatic()) {
                    (*it)->setStatic(origPartStatic);
                }
            }
        }
    }

    Instance::~Instance()
    {
        std::vector<InstanceDeleteListener*>::iterator itor;
        for (itor = m_deleteListeners.begin(); itor != m_deleteListeners.end(); ++itor) {
            if (*itor != nullptr) {
                (*itor)->onInstanceDeleted(this);
            }
        }

        if ((m_activity != nullptr) && (m_activity->m_actionInfo != nullptr)) {
            // Don't ditribute onActionFinished in case we're already
            // deleting.
            m_activity->m_actionListeners.clear();
            finalizeAction();
        }

        if (!m_multiInstances.empty()) {
            auto it = m_multiInstances.begin();
            for (; it != m_multiInstances.end(); ++it) {
                (*it)->removeDeleteListener(this);
                (*it)->setMainMultiInstance(nullptr);
            }
        }

        delete m_visual;
    }

    void Instance::initializeChanges()
    {
        if (m_activity == nullptr) {
            m_activity = std::make_unique<InstanceActivity>(*this);
        }
        if (m_location.getLayer() != nullptr) {
            m_location.getLayer()->setInstanceActivityStatus(this, true);
        }
    }

    void Instance::prepareForUpdate()
    {
        if (isActive()) {
            refresh();
        } else {
            initializeChanges();
        }
    }

    bool Instance::isActive() const
    {
        return (m_activity != nullptr);
    }

    Object* Instance::getObject()
    {
        return m_object;
    }

    void Instance::setLocation(Location const & loc)
    {
        // ToDo: Handle the case when the layers are different
        if (m_location != loc) {
            // Reject moves that would push multi-cell sub-instances off-grid (W6-T4)
            if (isMultiObject() && loc.getLayer() != nullptr) {
                CellGrid const * grid   = loc.getLayer()->getCellGrid();
                CellCache const * cache = loc.getLayer()->getCellCache();
                if (grid != nullptr && cache != nullptr) {
                    auto const & parts = m_object->getMultiParts();
                    for (auto const * part : parts) {
                        if (part == m_object) {
                            continue;
                        }
                        auto coords = part->getMultiPartCoordinates(m_rotation);
                        for (auto const & c : coords) {
                            ModelCoordinate abs(loc.getLayerCoordinates());
                            abs.x += c.x;
                            abs.y += c.y;
                            abs.z += c.z;
                            Location tmp(loc.getLayer());
                            tmp.setLayerCoordinates(abs);
                            if (!cache->isInCellCache(tmp)) {
                                return; // reject — sub-instance would be off-grid
                            }
                        }
                    }
                }
            }

            prepareForUpdate();

            if (m_location.getLayerCoordinates() != loc.getLayerCoordinates()) {
                m_location.getLayer()->getInstanceTree()->removeInstance(this);
                m_location = loc;
                m_location.getLayer()->getInstanceTree()->addInstance(this);
            } else {
                m_location = loc;
            }
        }
    }

    Location const & Instance::getLocation() const
    {
        return m_location;
    }

    Location& Instance::getLocationRef()
    {
        return m_location;
    }

    void Instance::setRotation(int32_t rotation)
    {
        while (rotation < 0) {
            rotation += 360;
        }
        rotation %= 360;
        if (m_rotation != rotation) {
            prepareForUpdate();
            m_rotation = rotation;
        }
    }

    int32_t Instance::getRotation() const
    {
        return m_rotation;
    }

    void Instance::setName(std::string const & identifier)
    {
        m_name = identifier;
    }

    std::string const & Instance::getName()
    {
        return m_name;
    }

    void Instance::setBlocking(bool blocking)
    {
        if (m_overrideBlocking) {
            prepareForUpdate();
            m_blocking = blocking;
            propagateBlockingToSubInstances();
        }
    }

    bool Instance::isBlocking() const
    {
        return m_blocking;
    }

    void Instance::setOverrideBlocking(bool overblock)
    {
        m_overrideBlocking = overblock;
    }

    bool Instance::isOverrideBlocking() const
    {
        return m_overrideBlocking;
    }

    void Instance::addActionListener(InstanceActionListener* listener)
    {
        initializeChanges();
        m_activity->m_actionListeners.push_back(listener);
    }

    void Instance::removeActionListener(InstanceActionListener* listener)
    {
        if (m_activity == nullptr) {
            return;
        }
        auto i = m_activity->m_actionListeners.begin();
        while (i != m_activity->m_actionListeners.end()) {
            if ((*i) == listener) {
                *i = nullptr;
                return;
            }
            ++i;
        }
        // FL_WARN(_log, "Cannot remove unknown listener");
    }

    void Instance::addChangeListener(InstanceChangeListener* listener)
    {
        initializeChanges();
        m_activity->m_changeListeners.push_back(listener);
    }

    void Instance::callOnActionFrame(Action* action, int32_t frame)
    {
        if (m_activity == nullptr) {
            return;
        }

        auto i = m_activity->m_actionListeners.begin();
        while (i != m_activity->m_actionListeners.end()) {
            if (*i != nullptr) {
                (*i)->onInstanceActionFrame(this, action, frame);
            }
            ++i;
        }
    }

    void Instance::removeChangeListener(InstanceChangeListener* listener)
    {
        if (m_activity == nullptr) {
            return;
        }
        auto i = m_activity->m_changeListeners.begin();
        while (i != m_activity->m_changeListeners.end()) {
            if ((*i) == listener) {
                *i = nullptr;
                return;
            }
            ++i;
        }
        // FL_WARN(_log, "Cannot remove unknown listener");
    }

    void Instance::initializeAction(std::string const & actionName)
    {
        assert(m_object);

        initializeChanges();
        Action const * old_action =
            (m_activity->m_actionInfo != nullptr) ? m_activity->m_actionInfo->m_action : nullptr;
        if (m_activity->m_actionInfo != nullptr) {
            cancelAction();
        }
        IPather* pather          = m_object->getPather();
        m_activity->m_actionInfo = std::make_unique<ActionInfo>(
            pather, (pather != nullptr) ? pather->lifetimeToken() : std::weak_ptr<void>{}, m_location);
        Action* action                     = m_object->getAction(actionName);
        m_activity->m_actionInfo->m_action = action;
        m_activity->m_actionInfo->m_actionLifetime =
            (action != nullptr) ? action->lifetimeToken() : std::weak_ptr<void>{};
        if (action == nullptr) {
            m_activity->m_actionInfo = nullptr;
            throw NotFound(std::string("action ") + actionName + " not found");
        }
        m_activity->m_actionInfo->m_prev_call_time = getRuntime64();
        if (m_activity->m_actionInfo->m_action != old_action) {
            m_activity->m_actionInfo->m_action_start_time = m_activity->m_actionInfo->m_prev_call_time;
        }
        // start sound
        if (m_activity->m_actionInfo->m_action->getAudio() != nullptr) {
            if (m_activity->m_soundSource == nullptr) {
                m_activity->m_soundSource = std::make_unique<SoundSource>(this);
            }
            m_activity->m_soundSource->setActionAudio(m_activity->m_actionInfo->m_action->getAudio());
        } else if ((old_action != nullptr) && (old_action->getAudio() != nullptr)) {
            m_activity->m_soundSource->setActionAudio(nullptr);
        }

        if (isMultiObject()) {
            auto multi_it = m_multiInstances.begin();
            for (; multi_it != m_multiInstances.end(); ++multi_it) {
                (*multi_it)->initializeAction(actionName);
            }
        }
    }

    void Instance::move(
        std::string const & actionName, Location const & target, double const speed, std::string const & costId)
    {
        // if new move is identical with the old then return
        if (m_activity != nullptr) {
            if (m_activity->m_actionInfo != nullptr) {
                if (m_activity->m_actionInfo->m_target != nullptr) {
                    if (m_activity->m_actionInfo->m_target->getLayerCoordinates() == target.getLayerCoordinates() &&
                        Mathd::Equal(speed, m_activity->m_actionInfo->m_speed) &&
                        m_activity->m_actionInfo->m_action == m_object->getAction(actionName) &&
                        costId == m_activity->m_actionInfo->m_route->getCostId()) {

                        return;
                    }
                }
            }
        }
        initializeAction(actionName);
        m_activity->m_actionInfo->m_target = std::make_unique<Location>(target);
        m_activity->m_actionInfo->m_speed  = speed;
        FL_DBG(
            _log(),
            std::format(
                "starting action {} fromx={}, y={} to x={}, y={} with speed {}",
                actionName,
                m_location.getExactLayerCoordinates().x,
                m_location.getExactLayerCoordinates().y,
                target.getExactLayerCoordinates().x,
                target.getExactLayerCoordinates().y,
                speed));

        Route* route = m_activity->m_actionInfo->m_route;
        if (route == nullptr) {
            auto newRoute = std::make_unique<Route>(m_location, *m_activity->m_actionInfo->m_target);
            newRoute->setRotation(getRotation());
            if (!costId.empty()) {
                newRoute->setCostId(costId);
            }
            if (isMultiCell()) {
                newRoute->setObject(m_object);
                newRoute->setOccupiedArea(m_location.getLayer()->getCellGrid()->toMultiCoordinates(
                    m_location.getLayerCoordinates(), m_object->getMultiObjectCoordinates(m_rotation)));
            } else if (m_object->getZStepRange() != -1 || !m_object->getWalkableAreas().empty()) {
                newRoute->setObject(m_object);
            }
            m_activity->m_actionInfo->m_route = newRoute.release();
            route                             = m_activity->m_actionInfo->m_route;
            if (!m_activity->m_actionInfo->m_pather->solveRoute(route)) {
                setFacingLocation(target);
                finalizeAction();
            }
        }
    }

    void Instance::follow(std::string const & actionName, Instance* leader, double const speed)
    {
        initializeAction(actionName);
        m_activity->m_actionInfo->m_target = std::make_unique<Location>(leader->getLocationRef());
        m_activity->m_actionInfo->m_speed  = speed;
        m_activity->m_actionInfo->m_leader = leader;
        leader->addDeleteListener(this);
        FL_DBG(
            _log(),
            std::format(
                "starting action {} fromx={}, y={} to x={}, y={} with speed {}",
                actionName,
                m_location.getExactLayerCoordinates().x,
                m_location.getExactLayerCoordinates().y,
                m_activity->m_actionInfo->m_target->getExactLayerCoordinates().x,
                m_activity->m_actionInfo->m_target->getExactLayerCoordinates().y,
                speed));
    }

    void Instance::follow(std::string const & actionName, Route* route, double const speed)
    {
        initializeAction(actionName);
        m_activity->m_actionInfo->m_target       = std::make_unique<Location>(route->getEndNode());
        m_activity->m_actionInfo->m_speed        = speed;
        m_activity->m_actionInfo->m_route        = route;
        m_activity->m_actionInfo->m_delete_route = false;
        if (isMultiCell()) {
            route->setObject(m_object);
            route->setOccupiedArea(m_location.getLayer()->getCellGrid()->toMultiCoordinates(
                m_location.getLayerCoordinates(), m_object->getMultiObjectCoordinates(m_rotation)));
        } else if (m_object->getZStepRange() != -1 || !m_object->getWalkableAreas().empty()) {
            route->setObject(m_object);
        }
        FL_DBG(
            _log(),
            std::format(
                "starting action {} fromx={}, y={} to x={}, y={} with speed {}",
                actionName,
                m_location.getExactLayerCoordinates().x,
                m_location.getExactLayerCoordinates().y,
                m_activity->m_actionInfo->m_target->getExactLayerCoordinates().x,
                m_activity->m_actionInfo->m_target->getExactLayerCoordinates().y,
                speed));
    }

    void Instance::cancelMovement(uint32_t length)
    {
        if (m_activity != nullptr) {
            ActionInfo const * info = m_activity->m_actionInfo.get();
            if (info != nullptr) {
                Route* route = info->m_route;
                if (route != nullptr) {
                    route->cutPath(length);
                }
            }
        }
    }

    Route* Instance::getRoute()
    {
        if (m_activity != nullptr) {
            ActionInfo const * info = m_activity->m_actionInfo.get();
            if (info != nullptr) {
                return info->m_route;
            }
        }
        return nullptr;
    }

    void Instance::setCellStackPosition(uint8_t stack)
    {
        m_cellStackPos = stack;
    }

    uint8_t Instance::getCellStackPosition() const
    {
        return m_cellStackPos;
    }

    bool Instance::isSpecialCost() const
    {
        return m_specialCost;
    }

    std::vector<Instance*> const & Instance::getMultiInstances()
    {
        return m_multiInstances;
    }

    void Instance::setMainMultiInstance(Instance* main)
    {
        m_mainMultiInstance = main;
    }

    Instance* Instance::getMainMultiInstance()
    {
        return m_mainMultiInstance;
    }

    std::vector<ModelCoordinate> Instance::getOccupiedCells() const
    {
        std::vector<ModelCoordinate> cells;
        // Always include the main instance cell
        cells.push_back(m_location.getLayerCoordinates());
        // For multi-cell, compute footprint from cached offsets using main rotation
        if (isMultiCell() && m_location.getLayer() != nullptr) {
            CellGrid const * grid = m_location.getLayer()->getCellGrid();
            if (grid != nullptr) {
                std::vector<ModelCoordinate> const offsets = m_object->getCachedFootprint(m_rotation);
                for (auto const & off : offsets) {
                    ModelCoordinate abs = m_location.getLayerCoordinates();
                    abs.x += off.x;
                    abs.y += off.y;
                    // Avoid adding the main cell duplicate
                    if (abs.x == m_location.getLayerCoordinates().x && abs.y == m_location.getLayerCoordinates().y) {
                        continue;
                    }
                    cells.push_back(abs);
                }
            }
        }
        return cells;
    }

    void Instance::actOnce(std::string const & actionName, Location const & direction)
    {
        initializeAction(actionName);
        m_activity->m_actionInfo->m_repeating = false;
        setFacingLocation(direction);
    }

    void Instance::actOnce(std::string const & actionName, int32_t rotation)
    {
        initializeAction(actionName);
        m_activity->m_actionInfo->m_repeating = false;
        setRotation(rotation);
    }

    void Instance::actOnce(std::string const & actionName)
    {
        initializeAction(actionName);
        m_activity->m_actionInfo->m_repeating = false;
    }

    void Instance::actRepeat(std::string const & actionName, Location const & direction)
    {
        initializeAction(actionName);
        m_activity->m_actionInfo->m_repeating = true;
        setFacingLocation(direction);
    }

    void Instance::actRepeat(std::string const & actionName, int32_t rotation)
    {
        initializeAction(actionName);
        m_activity->m_actionInfo->m_repeating = true;
        setRotation(rotation);
    }

    void Instance::actRepeat(std::string const & actionName)
    {
        initializeAction(actionName);
        m_activity->m_actionInfo->m_repeating = true;
    }

    void Instance::say(std::string const & text, uint32_t duration)
    {
        initializeChanges();
        m_activity->m_sayInfo = nullptr;

        if (!text.empty()) {
            m_activity->m_sayInfo               = std::make_unique<SayInfo>(text, duration);
            m_activity->m_sayInfo->m_start_time = getRuntime64();
        }
    }

    std::string const * Instance::getSayText() const
    {
        if ((m_activity != nullptr) && (m_activity->m_sayInfo != nullptr)) {
            return &m_activity->m_sayInfo->m_txt;
        }
        return nullptr;
    }

    bool Instance::processMovement()
    {
        ActionInfo* info = m_activity->m_actionInfo.get();
        Route* route     = info->m_route;
        Location target;
        if (info->m_leader != nullptr) {
            target = info->m_leader->getLocationRef();
        } else {
            target = *info->m_target;
        }
        if (route == nullptr) {
            auto newRoute = std::make_unique<Route>(m_location, *info->m_target);
            newRoute->setRotation(getRotation());
            info->m_route = newRoute.release();
            route         = info->m_route;
            if (isMultiCell()) {
                route->setObject(m_object);
                route->setOccupiedArea(m_location.getLayer()->getCellGrid()->toMultiCoordinates(
                    m_location.getLayerCoordinates(), m_object->getMultiObjectCoordinates(m_rotation)));
            } else if (m_object->getZStepRange() != -1 || !m_object->getWalkableAreas().empty()) {
                route->setObject(m_object);
            }
            if (!info->m_pather->solveRoute(route)) {
                setFacingLocation(target);
                return true;
            }
            // update target if needed
        } else if (route->getEndNode().getLayerCoordinates() != target.getLayerCoordinates()) {
            if (route->isReplanned() || isMultiCell()) {
                *info->m_target = route->getEndNode();
                route->setReplanned(false);
                if (isMultiCell()) {
                    route->setOccupiedArea(m_location.getLayer()->getCellGrid()->toMultiCoordinates(
                        m_location.getLayerCoordinates(), m_object->getMultiObjectCoordinates(m_rotation)));
                }
            } else {
                if (route->getPathLength() == 0) {
                    route->setStartNode(m_location);
                } else {
                    route->setStartNode(route->getCurrentNode());
                }
                route->setEndNode(target);
                if (!info->m_pather->solveRoute(route)) {
                    setFacingLocation(target);
                    return true;
                }
            }
        }

        if (route->getRouteStatus() == ROUTE_SOLVED) {
            // timeslice for this movement
            uint64_t const timedelta = m_activity->m_timeProvider->getGameTime64() - info->m_prev_call_time;
            // how far we can travel
            double const distance_to_travel = (static_cast<double>(timedelta) / 1000.0) * info->m_speed;
            // location for this movement
            Location nextLocation = m_location;
            bool const can_follow = info->m_pather->followRoute(m_location, route, distance_to_travel, nextLocation);
            if (can_follow) {
                setRotation(route->getRotation());
                // move to another layer
                if (m_location.getLayer() != nextLocation.getLayer()) {
                    m_location.getLayer()->getMap()->addInstanceForTransfer(this, nextLocation);
                    if (!m_multiInstances.empty()) {
                        auto it = m_multiInstances.begin();
                        for (; it != m_multiInstances.end(); ++it) {
                            Location newloc = nextLocation;
                            std::vector<ModelCoordinate> tmpcoords =
                                m_location.getLayer()->getCellGrid()->toMultiCoordinates(
                                    nextLocation.getLayerCoordinates(),
                                    (*it)->getObject()->getMultiPartCoordinates(m_rotation));
                            newloc.setLayerCoordinates(tmpcoords.front());
                            m_location.getLayer()->getMap()->addInstanceForTransfer(*it, newloc);
                        }
                    }
                    return false;
                }
                setLocation(nextLocation);
                return false;
            }
            // move to another layer
            if (m_location.getLayer() != nextLocation.getLayer()) {
                m_location.getLayer()->getMap()->addInstanceForTransfer(this, nextLocation);
                if (!m_multiInstances.empty()) {
                    auto it = m_multiInstances.begin();
                    for (; it != m_multiInstances.end(); ++it) {
                        Location newloc = nextLocation;
                        std::vector<ModelCoordinate> tmpcoords =
                            m_location.getLayer()->getCellGrid()->toMultiCoordinates(
                                nextLocation.getLayerCoordinates(),
                                (*it)->getObject()->getMultiPartCoordinates(m_rotation));
                        newloc.setLayerCoordinates(tmpcoords.front());
                        m_location.getLayer()->getMap()->addInstanceForTransfer(*it, newloc);
                    }
                }
                return true;
            }
            setLocation(nextLocation);
            // need new route?
            if (route->getEndNode().getLayerCoordinates() != m_location.getLayerCoordinates()) {
                if (m_location.getLayerDistanceTo(target) > 1.5) {
                    if (route->getPathLength() == 0) {
                        route->setStartNode(m_location);
                    } else {
                        route->setStartNode(route->getPreviousNode());
                    }
                    route->setEndNode(target);
                    route->setOccupiedArea(m_location.getLayer()->getCellGrid()->toMultiCoordinates(
                        m_location.getLayerCoordinates(), m_object->getMultiObjectCoordinates(m_rotation)));
                    return !info->m_pather->solveRoute(route);
                }
                // Close to the target but not there yet: keep following the
                // existing route instead of finalizing the action short of it.
                return false;
            }
            return true;
        }
        if (route->getRouteStatus() == ROUTE_FAILED) {
            return true;
        }
        return false;
    }

    InstanceChangeInfo Instance::update()
    {
        if (m_activity == nullptr) {
            return ICHANGE_NO_CHANGES;
        }
        // remove DeleteListeners
        auto [first, last] = std::ranges::remove(m_deleteListeners, nullptr);
        m_deleteListeners.erase(first, last);

        if (m_activity->m_timeProvider == nullptr) {
            bindTimeProvider();
        }
        ActionInfo* info = m_activity->m_actionInfo.get();
        if (info != nullptr) {
            //			FL_DBG(_log, "updating instance");

            if (info->m_target != nullptr) {
                //				FL_DBG(_log, "action contains target for movement");
                bool const movement_finished = processMovement();
                if (movement_finished) {
                    //					FL_DBG(_log, "movement finished");
                    finalizeAction();
                }
            } else {
                //				FL_DBG(_log, "action does not contain target for movement");
                if (m_activity->m_timeProvider->getGameTime64() - info->m_action_start_time +
                        info->m_action_offset_time >=
                    SDLTimeCompat::fromLegacy32Ticks(info->m_action->getDuration())) {
                    if (info->m_repeating) {
                        info->m_action_start_time = m_activity->m_timeProvider->getGameTime64();
                        // prock: offset no longer needed
                        info->m_action_offset_time = 0;
                    } else if (!m_object->isMultiPart()) {
                        finalizeAction();
                    }
                }
            }

            // previous code may invalidate actioninfo.
            if (m_activity->m_actionInfo != nullptr) {
                m_activity->m_actionInfo->m_prev_call_time = m_activity->m_timeProvider->getGameTime64();
            }
        }
        m_activity->update(*this);
        if (m_activity->m_sayInfo != nullptr) {
            if (m_activity->m_sayInfo->m_duration > 0) {
                if (m_activity->m_timeProvider->getGameTime64() >=
                    m_activity->m_sayInfo->m_start_time + m_activity->m_sayInfo->m_duration) {
                    say("");
                }
            }
        } else if (
            (m_activity->m_actionInfo == nullptr) && m_changeInfo == ICHANGE_NO_CHANGES &&
            m_activity->m_actionListeners.empty() && m_activity->m_changeListeners.empty()) {
            // delete superfluous activity
            m_activity = nullptr;
            return ICHANGE_NO_CHANGES;
        }
        return m_changeInfo;
    }

    void Instance::finalizeAction()
    {
        FL_DBG(_log(), "finalizing action");
        assert(m_activity);
        assert(m_activity->m_actionInfo);

        if (m_activity->m_actionInfo->m_leader != nullptr) {
            m_activity->m_actionInfo->m_leader->removeDeleteListener(this);
        }

        Action* action           = m_activity->m_actionInfo->m_action;
        bool const actionAlive   = !m_activity->m_actionInfo->m_actionLifetime.expired();
        m_activity->m_actionInfo = nullptr;
        // this is needed in case the new action is set on the same pump and
        // it is the same action as the finalized action
        m_activity->m_action = nullptr;

        // stop audio, but only while the non-owning action is still alive
        if (actionAlive && (action->getAudio() != nullptr) && (m_activity->m_soundSource != nullptr)) {
            m_activity->m_soundSource->setActionAudio(nullptr);
        }

        if (isMultiObject()) {
            auto multi_it = m_multiInstances.begin();
            for (; multi_it != m_multiInstances.end(); ++multi_it) {
                (*multi_it)->finalizeAction();
            }
        }
        auto i = m_activity->m_actionListeners.begin();
        while (i != m_activity->m_actionListeners.end()) {
            if (*i != nullptr) {
                (*i)->onInstanceActionFinished(this, actionAlive ? action : nullptr);
            }
            ++i;
        }
        auto [first, last] = std::ranges::remove(m_activity->m_actionListeners, nullptr);
        m_activity->m_actionListeners.erase(first, last);
    }

    void Instance::cancelAction()
    {
        FL_DBG(_log(), "cancel action");
        assert(m_activity);
        assert(m_activity->m_actionInfo);

        if (m_activity->m_actionInfo->m_leader != nullptr) {
            m_activity->m_actionInfo->m_leader->removeDeleteListener(this);
        }

        Action* action           = m_activity->m_actionInfo->m_action;
        bool const actionAlive   = !m_activity->m_actionInfo->m_actionLifetime.expired();
        m_activity->m_actionInfo = nullptr;
        // this is needed in case the new action is set on the same pump and
        // it is the same action as the canceled action
        m_activity->m_action = nullptr;

        if (isMultiObject()) {
            auto multi_it = m_multiInstances.begin();
            for (; multi_it != m_multiInstances.end(); ++multi_it) {
                (*multi_it)->cancelAction();
            }
        }
        auto i = m_activity->m_actionListeners.begin();
        while (i != m_activity->m_actionListeners.end()) {
            if (*i != nullptr) {
                (*i)->onInstanceActionCancelled(this, actionAlive ? action : nullptr);
            }
            ++i;
        }
        auto [first, last] = std::ranges::remove(m_activity->m_actionListeners, nullptr);
        m_activity->m_actionListeners.erase(first, last);
    }

    Action* Instance::getCurrentAction() const
    {
        if ((m_activity != nullptr) && (m_activity->m_actionInfo != nullptr) &&
            !m_activity->m_actionInfo->m_actionLifetime.expired()) {
            return m_activity->m_actionInfo->m_action;
        }
        return nullptr;
    }

    Location Instance::getTargetLocation() const
    {
        if ((m_activity != nullptr) && (m_activity->m_actionInfo != nullptr) &&
            (m_activity->m_actionInfo->m_target != nullptr)) {
            return *m_activity->m_actionInfo->m_target;
        }
        return m_location;
    }

    double Instance::getMovementSpeed() const
    {
        if ((m_activity != nullptr) && (m_activity->m_actionInfo != nullptr)) {
            return m_activity->m_actionInfo->m_speed;
        }
        return 0;
    }

    void Instance::setFacingLocation(Location const & loc)
    {
        setRotation(getAngleBetween(m_location, loc));
    }

    Location Instance::getFacingLocation()
    {
        return getFacing(m_location, m_rotation);
    }

    Location& Instance::getOldLocationRef()
    {
        if (m_activity != nullptr) {
            return m_activity->m_oldLocation;
        }
        return m_location;
    }

    int32_t Instance::getOldRotation() const
    {
        if (m_activity != nullptr) {
            return m_activity->m_oldRotation;
        }
        return m_rotation;
    }

    uint32_t Instance::getActionRuntime()
    {
        return SDLTimeCompat::toUint32Ticks(getActionRuntime64());
    }

    uint64_t Instance::getActionRuntime64()
    {
        if ((m_activity != nullptr) && (m_activity->m_actionInfo != nullptr)) {
            if (m_activity->m_timeProvider == nullptr) {
                bindTimeProvider();
            }
            return m_activity->m_timeProvider->getGameTime64() - m_activity->m_actionInfo->m_action_start_time +
                   m_activity->m_actionInfo->m_action_offset_time;
        }
        return getRuntime64();
    }

    void Instance::setActionRuntime(uint32_t time_offset)
    {
        setActionRuntime64(SDLTimeCompat::fromLegacy32Ticks(time_offset));
    }

    void Instance::setActionRuntime64(uint64_t time_offset)
    {
        m_activity->m_actionInfo->m_action_offset_time = time_offset;
    }

    void Instance::bindTimeProvider()
    {
        float multiplier = 1.0;
        if (m_activity->m_timeProvider != nullptr) {
            multiplier = m_activity->m_timeProvider->getMultiplier();
        }
        m_activity->m_timeProvider = nullptr;

        if (m_location.getLayer() != nullptr) {
            Map* map = m_location.getLayer()->getMap();
            if (map != nullptr) {
                m_activity->m_timeProvider = std::make_unique<TimeProvider>(map->getTimeProvider());
            }
        }
        if (m_activity->m_timeProvider == nullptr) {
            m_activity->m_timeProvider = std::make_unique<TimeProvider>(nullptr);
        }
        m_activity->m_timeProvider->setMultiplier(multiplier);
    }

    void Instance::refresh()
    {
        initializeChanges();
        bindTimeProvider();
    }

    InstanceChangeInfo Instance::getChangeInfo()
    {
        if (m_activity != nullptr) {
            return m_changeInfo;
        }
        return ICHANGE_NO_CHANGES;
    }

    void Instance::addChangeInfo(InstanceChangeInfo flag)
    {
        if (m_activity != nullptr) {
            m_changeInfo |= flag;
            // Re-fire change listeners with updated info
            auto i = m_activity->m_changeListeners.begin();
            while (i != m_activity->m_changeListeners.end()) {
                if (nullptr != *i) {
                    (*i)->onInstanceChanged(this, m_changeInfo);
                }
                ++i;
            }
        }
    }

    void Instance::callOnTransparencyChange()
    {
        prepareForUpdate();
        m_activity->m_additional |= ICHANGE_TRANSPARENCY;
    }

    void Instance::callOnVisibleChange()
    {
        prepareForUpdate();
        m_activity->m_additional |= ICHANGE_VISIBLE;
    }

    void Instance::callOnStackPositionChange()
    {
        prepareForUpdate();
        m_activity->m_additional |= ICHANGE_STACKPOS;
    }

    void Instance::setTimeMultiplier(float multip)
    {
        initializeChanges();
        if (m_activity->m_timeProvider == nullptr) {
            bindTimeProvider();
        }
        m_activity->m_timeProvider->setMultiplier(multip);
    }

    float Instance::getTimeMultiplier()
    {
        if ((m_activity != nullptr) && (m_activity->m_timeProvider != nullptr)) {
            return m_activity->m_timeProvider->getMultiplier();
        }
        return 1.0;
    }

    float Instance::getTotalTimeMultiplier()
    {
        if ((m_activity != nullptr) && (m_activity->m_timeProvider != nullptr)) {
            return m_activity->m_timeProvider->getTotalMultiplier();
        }
        if (m_location.getLayer() != nullptr) {
            Map* map = m_location.getLayer()->getMap();
            if (map != nullptr) {
                return map->getTimeProvider()->getTotalMultiplier();
            }
        }
        return 1.0;
    }

    uint64_t Instance::getRuntime64()
    {
        if (m_activity != nullptr) {
            if (m_activity->m_timeProvider == nullptr) {
                bindTimeProvider();
            }
            return m_activity->m_timeProvider->getGameTime64();
        }
        if (m_location.getLayer() != nullptr) {
            Map* map = m_location.getLayer()->getMap();
            if (map != nullptr) {
                return map->getTimeProvider()->getGameTime64();
            }
        }
        return TimeManager::instance()->now64();
    }

    void Instance::setCost(std::string const & id, double cost)
    {
        m_specialCost = true;
        m_costId      = id;
        m_cost        = cost;
    }

    void Instance::resetCost()
    {
        m_specialCost = false;
    }

    double Instance::getCost()
    {
        if (m_specialCost) {
            return m_cost;
        }
        return m_object->getCost();
    }

    std::string Instance::getCostId()
    {
        if (m_specialCost) {
            return m_costId;
        }
        return m_object->getCostId();
    }

    double Instance::getSpeed()
    {
        return m_object->getSpeed();
    }

    bool Instance::isSpecialSpeed()
    {
        return m_object->isSpecialSpeed();
    }

    void Instance::propagateBlockingToSubInstances()
    {
        // multi-cell main instance must have blocking state

        if (!m_multiInstances.empty()) {
            for (auto* sub : m_multiInstances) {
                assert("sub-instance must not be null during blocking propagation" && sub != nullptr);
                sub->m_blocking = m_blocking;
            }
        }
    }

    bool Instance::isMultiCell() const
    {
        return m_object->isMultiObject();
    }

    bool Instance::isMultiObject()
    {
        return !m_multiInstances.empty();
    }

    void Instance::updateMultiInstances()
    {
        if (!m_multiInstances.empty()) {
            // use map coords for rotation and movement
            // instances are changed on InstanceTree but not on CellCache
            Location loc                        = m_location;
            ExactModelCoordinate const anchor   = m_location.getMapCoordinates();
            ExactModelCoordinate const & offset = m_object->getRotationAnchor();
            loc.setExactLayerCoordinates(offset);
            ExactModelCoordinate const anchor_offset = loc.getMapCoordinates();
            int32_t rot                              = m_rotation;
            if (m_object->isRestrictedRotation()) {
                rot = m_object->getRestrictedRotation(m_rotation);
            }
            double const mcos = Mathd::Cos(static_cast<double>(rot) * (Mathd::pi() / 180.0));
            double const msin = Mathd::Sin(static_cast<double>(rot) * (Mathd::pi() / 180.0));
            auto it           = m_multiInstances.begin();
            for (; it != m_multiInstances.end(); ++it) {
                // use rotation 0 to get the "default" coordinate
                std::vector<ModelCoordinate> mcv = (*it)->getObject()->getMultiPartCoordinates(0);
                loc.setLayerCoordinates(mcv.front());
                ExactModelCoordinate emc = loc.getMapCoordinates();
                ExactModelCoordinate const nemc(emc.x - anchor_offset.x, emc.y - anchor_offset.y);
                emc.x = (((nemc.x * mcos) + (nemc.y * msin)) + anchor_offset.x) + anchor.x;
                emc.y = (((-nemc.x * msin) + (nemc.y * mcos)) + anchor_offset.y) + anchor.y;
                loc.setMapCoordinates(emc);
                (*it)->setLocation(loc);
                (*it)->setRotation(rot);
            }
        }
    }

    void Instance::addStaticColorOverlay(uint32_t angle, OverlayColors const & colors)
    {
        if (!m_ownObject) {
            createOwnObject();
        }
        auto* objVis = m_object->getVisual<ObjectVisual>();
        objVis->addStaticColorOverlay(angle, colors);
        prepareForUpdate();
        m_activity->m_additional |= ICHANGE_VISUAL;
    }

    OverlayColors* Instance::getStaticColorOverlay(int32_t angle)
    {
        if (!m_ownObject) {
            return nullptr;
        }
        auto* objVis = m_object->getVisual<ObjectVisual>();
        return objVis->getStaticColorOverlay(angle);
    }

    void Instance::removeStaticColorOverlay(int32_t angle)
    {
        if (m_ownObject) {
            auto* objVis = m_object->getVisual<ObjectVisual>();
            objVis->removeStaticColorOverlay(angle);
            prepareForUpdate();
            m_activity->m_additional |= ICHANGE_VISUAL;
        }
    }

    bool Instance::isStaticColorOverlay()
    {
        if (!m_ownObject) {
            return false;
        }
        auto* objVis = m_object->getVisual<ObjectVisual>();
        return objVis->isColorOverlay();
    }

    void Instance::addColorOverlay(std::string const & actionName, uint32_t angle, OverlayColors const & colors)
    {
        ActionVisual* visual = getActionVisual(actionName, true);
        if (visual != nullptr) {
            visual->addColorOverlay(angle, colors);
            prepareForUpdate();
            m_activity->m_additional |= ICHANGE_VISUAL;
        }
    }

    OverlayColors* Instance::getColorOverlay(std::string const & actionName, uint32_t angle)
    {
        ActionVisual* visual = getActionVisual(actionName, false);
        if (visual != nullptr) {
            return visual->getColorOverlay(static_cast<int32_t>(angle));
        }
        return nullptr;
    }

    void Instance::removeColorOverlay(std::string const & actionName, int32_t angle)
    {
        ActionVisual* visual = getActionVisual(actionName, false);
        if (visual != nullptr) {
            visual->removeColorOverlay(angle);
            prepareForUpdate();
            m_activity->m_additional |= ICHANGE_VISUAL;
        }
    }

    void Instance::addAnimationOverlay(
        std::string const & actionName, uint32_t angle, int32_t order, AnimationPtr const & animationptr)
    {
        ActionVisual* visual = getActionVisual(actionName, true);
        if (visual != nullptr) {
            visual->addAnimationOverlay(angle, order, animationptr);
            prepareForUpdate();
            m_activity->m_additional |= ICHANGE_VISUAL;
        }
    }

    std::map<int32_t, AnimationPtr> Instance::getAnimationOverlay(std::string const & actionName, int32_t angle)
    {
        ActionVisual* visual = getActionVisual(actionName, false);
        if (visual != nullptr) {
            return visual->getAnimationOverlay(angle);
        }
        return {};
    }

    void Instance::removeAnimationOverlay(std::string const & actionName, uint32_t angle, int32_t order)
    {
        ActionVisual* visual = getActionVisual(actionName, false);
        if (visual != nullptr) {
            visual->removeAnimationOverlay(angle, order);
            prepareForUpdate();
            m_activity->m_additional |= ICHANGE_VISUAL;
        }
    }

    void Instance::addColorOverlay(
        std::string const & actionName, uint32_t angle, int32_t order, OverlayColors const & colors)
    {
        ActionVisual* visual = getActionVisual(actionName, true);
        if (visual != nullptr) {
            visual->addColorOverlay(angle, order, colors);
            prepareForUpdate();
            m_activity->m_additional |= ICHANGE_VISUAL;
        }
    }

    OverlayColors* Instance::getColorOverlay(std::string const & actionName, uint32_t angle, int32_t order)
    {
        ActionVisual* visual = getActionVisual(actionName, false);
        if (visual != nullptr) {
            return visual->getColorOverlay(static_cast<int32_t>(angle), order);
        }
        return nullptr;
    }

    void Instance::removeColorOverlay(std::string const & actionName, int32_t angle, int32_t order)
    {
        ActionVisual* visual = getActionVisual(actionName, false);
        if (visual != nullptr) {
            visual->removeColorOverlay(angle, order);
            prepareForUpdate();
            m_activity->m_additional |= ICHANGE_VISUAL;
        }
    }

    bool Instance::isAnimationOverlay(std::string const & actionName)
    {
        ActionVisual* visual = getActionVisual(actionName, false);
        if (visual != nullptr) {
            return visual->isAnimationOverlay();
        }
        return false;
    }

    bool Instance::isColorOverlay(std::string const & actionName)
    {
        ActionVisual* visual = getActionVisual(actionName, false);
        if (visual != nullptr) {
            return visual->isColorOverlay();
        }
        return false;
    }

    void Instance::convertToOverlays(std::string const & actionName, bool color)
    {
        ActionVisual* visual = getActionVisual(actionName, true);
        visual->convertToOverlays(color);
    }

    void Instance::createOwnObject()
    {
        if (!m_ownObject) {
            m_ownObject       = true;
            auto* ov          = m_object->getVisual<ObjectVisual>();
            ObjectVisual* nov = nullptr;
            m_ownedObject     = std::make_unique<Object>(m_object->getName(), m_object->getNamespace(), m_object);
            m_object          = m_ownedObject.get();
            if (ov == nullptr) {
                ObjectVisual::create(m_object);
            } else {
                nov = ov->clone();
                m_object->adoptVisual(nov);
            }
        }
    }

    ActionVisual* Instance::getActionVisual(std::string const & actionName, bool create)
    {
        ActionVisual* nav = nullptr;
        if (!m_ownObject) {
            createOwnObject();
        }
        Action* action = m_object->getAction(actionName, false);
        if (action == nullptr) {
            action = m_object->getAction(actionName);
            if (action == nullptr) {
                throw NotFound(std::string("action ") + actionName + " not found");
            }
            if (create) {
                // if we change the current action then we have to replace the pointer
                bool const replace = getCurrentAction() == action;
                // check if its the default action
                bool const defaultAction = m_object->getDefaultAction() == action;
                auto* av                 = action->getVisual<ActionVisual>();
                action                   = m_object->createAction(actionName, defaultAction);
                nav                      = av->clone();
                action->adoptVisual(nav);
                if (replace) {
                    m_activity->m_actionInfo->m_action = action;
                }
            }
        } else {
            nav = action->getVisual<ActionVisual>();
        }
        return nav;
    }

    void Instance::addDeleteListener(InstanceDeleteListener* listener)
    {
        m_deleteListeners.push_back(listener);
    }

    void Instance::removeDeleteListener(InstanceDeleteListener* listener)
    {
        if (!m_deleteListeners.empty()) {
            std::vector<InstanceDeleteListener*>::iterator itor;
            itor = std::ranges::find(m_deleteListeners, listener);
            if (itor != m_deleteListeners.end()) {
                if ((*itor) == listener) {
                    *itor = nullptr;
                    return;
                }
            } else {
                // FL_WARN(_log, "Cannot remove unknown listener");
            }
        }
    }

    void Instance::onInstanceDeleted(Instance* instance)
    {
        if ((m_activity != nullptr) && (m_activity->m_actionInfo != nullptr) &&
            m_activity->m_actionInfo->m_leader == instance) {
            m_activity->m_actionInfo->m_leader = nullptr;
        }
        if (isMultiObject()) {
            auto multi_it = m_multiInstances.begin();
            for (; multi_it != m_multiInstances.end(); ++multi_it) {
                if (*multi_it == instance) {
                    m_multiInstances.erase(multi_it);
                    break;
                }
            }
        }
    }
} // namespace FIFE
