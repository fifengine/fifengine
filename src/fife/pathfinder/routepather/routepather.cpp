// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "routepather.h"

// Standard C++ library includes
#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "model/metamodel/grids/cellgrid.h"
#include "model/structures/cell.h"
#include "model/structures/cellcache.h"
#include "model/structures/instance.h"
#include "model/structures/layer.h"
#include "multilayersearch.h"
#include "pathfinder/route.h"
#include "routepathersearch.h"
#include "singlelayersearch.h"
#include "util/math/angles.h"

namespace FIFE
{
    constexpr double MAX_COST_INCREASE_RATIO = 1.5;

    RoutePather::~RoutePather() = default;

    int32_t RoutePather::makeSessionId()
    {
        return m_nextFreeSessionId++;
    }

    bool RoutePather::locationsEqual(Location const & a, Location const & b)
    {
        bool const sameLayer          = a.getLayer() == b.getLayer();
        ModelCoordinate const a_coord = a.getLayerCoordinates();
        ModelCoordinate const b_coord = b.getLayerCoordinates();

        return (a_coord.x == b_coord.x) && (a_coord.y == b_coord.y) && sameLayer;
    }

    void RoutePather::advancePastCurrentNode(Location const & current, Route* route)
    {
        while (route->getWalkedLength() < route->getPathLength()) {
            Location const node           = route->getCurrentNode();
            Location const prev           = route->getPreviousNode();
            Location const next           = route->getNextNode();
            ExactModelCoordinate const n  = node.getMapCoordinates();
            ExactModelCoordinate const c  = current.getMapCoordinates();
            ExactModelCoordinate const p  = prev.getMapCoordinates();
            ExactModelCoordinate const nx = next.getMapCoordinates();
            // Use the incoming segment when there is one: at a corner the
            // outgoing segment is perpendicular and would not advance.
            double const dirX = locationsEqual(prev, node) ? (nx.x - n.x) : (n.x - p.x);
            double const dirY = locationsEqual(prev, node) ? (nx.y - n.y) : (n.y - p.y);
            double const dot  = ((c.x - n.x) * dirX) + ((c.y - n.y) * dirY);
            if (dot <= 0.0) {
                break;
            }
            if (!route->walkToNextNode()) {
                break;
            }
        }
    }

    void RoutePather::update()
    {
        int32_t ticksleft = m_maxTicks;
        while (ticksleft > 0) {
            if (m_sessions.empty()) {
                break;
            }
            RoutePatherSearch* prioritySession = m_sessions.getPriorityElement().first;
            if (!sessionIdValid(prioritySession->getSessionId())) {
                m_searchStore.erase(prioritySession->getSessionId());
                m_sessions.popElement();
                continue;
            }
            prioritySession->updateSearch();
            if (prioritySession->getSearchStatus() == RoutePatherSearch::search_status_complete) {
                int32_t const sessionId = prioritySession->getSessionId();
                prioritySession->calcPath();
                Route const * route = prioritySession->getRoute();
                if (route->getRouteStatus() == ROUTE_SOLVED) {
                    invalidateSessionId(sessionId);
                    m_searchStore.erase(sessionId);
                    m_sessions.popElement();
                }
            } else if (prioritySession->getSearchStatus() == RoutePatherSearch::search_status_failed) {
                int32_t const sessionId = prioritySession->getSessionId();
                invalidateSessionId(sessionId);
                m_searchStore.erase(sessionId);
                m_sessions.popElement();
            }
            --ticksleft;
        }
    }

    bool RoutePather::cancelSession(int32_t const sessionId)
    {
        if (sessionId >= 0) {
            return invalidateSessionId(sessionId);
        }
        return false;
    }

    void RoutePather::addSessionId(int32_t const sessionId)
    {
        m_registeredSessionIds.push_back(sessionId);
    }

    bool RoutePather::sessionIdValid(int32_t const sessionId)
    {
        return std::ranges::any_of(m_registeredSessionIds, [sessionId](int id) {
            return id == sessionId;
        });
    }

    bool RoutePather::invalidateSessionId(int32_t const sessionId)
    {
        auto it = std::ranges::find(m_registeredSessionIds, sessionId);
        if (it != m_registeredSessionIds.end()) {
            m_registeredSessionIds.erase(it);
            return true;
        }
        return false;
    }

    Route* RoutePather::createRoute(
        Location const & start, Location const & end, bool immediate, std::string const & costId)
    {
        auto route = std::make_unique<Route>(start, end);
        if (!costId.empty()) {
            route->setCostId(costId);
        }
        if (immediate) {
            if (!solveRoute(route.get(), MEDIUM_PRIORITY, true)) {
                route->setRouteStatus(ROUTE_FAILED);
            }
        }
        return route.release();
    }

    bool RoutePather::solveRoute(Route* route, int32_t priority, bool immediate)
    {
        if (sessionIdValid(route->getSessionId())) {
            return false;
        }

        Location const & start = route->getStartNode();
        Location const & end   = route->getEndNode();

        if (locationsEqual(start, end)) {
            return false;
        }

        CellCache* startCache = start.getLayer()->getCellCache();
        CellCache* endCache   = end.getLayer()->getCellCache();

        if ((startCache == nullptr) || (endCache == nullptr)) {
            return false;
        }

        if (!startCache->isInCellCache(start) || !endCache->isInCellCache(end)) {
            return false;
        }

        Cell* startCell = startCache->getCell(start.getLayerCoordinates());
        Cell* endCell   = endCache->getCell(end.getLayerCoordinates());

        // NOTE: Pathfinder requires start cells to belong to a zone for valid SingleLayerSearch.
        // Blocked cells (STATIC_BLOCKER) are excluded from zone generation during CellCache::createCells().
        // If a start cell has no zone (blocked by the searcher's own instance), the pathfinder
        // falls through to MultiLayerSearch which requires between-zone transitions.
        // Prefer starting from an unblocked cell adjacent to the searcher.
        assert("start cell must exist in cache" && startCell != nullptr);

        bool multilayer = startCache != endCache;
        if (!multilayer) {
            Zone const * startZone = startCell->getZone();
            Zone const * endZone   = endCell->getZone();
            if (startZone != endZone) {
                // look for special cases (start is zone border or end is static blocker)
                if ((endZone == nullptr) || startCell->isZoneProtected()) {
                    bool found                           = false;
                    std::vector<Cell*> const & neighbors = endCell->getNeighbors();
                    for (auto* neighbor : neighbors) {
                        Zone const * tmpZone = neighbor->getZone();
                        if (tmpZone != nullptr) {
                            endZone = tmpZone;
                            if (tmpZone == startZone) {
                                found = true;
                                break;
                            }
                        }
                    }
                    if (!found && startCell->isZoneProtected()) {
                        std::vector<Cell*> const & startNeighbors = startCell->getNeighbors();
                        for (auto* neighbor : startNeighbors) {
                            Zone const * tmpZone = neighbor->getZone();
                            if (tmpZone != nullptr) {
                                if (tmpZone == startZone) {
                                    endZone = tmpZone;
                                    break;
                                }
                            }
                        }
                    }
                }
                // target and all neighbors are static blockers
                if (endZone == nullptr) {
                    return false;
                }
                // same CellCache but different zones
                if (startZone != endZone) {
                    multilayer = true;
                }
            }
        }

        if (route->isAreaLimited()) {
            // check if target or neighbors are on one of the areas
            bool sameAreas                     = false;
            std::list<std::string> const areas = route->getLimitedAreas();
            auto area_it                       = areas.begin();
            for (; area_it != areas.end(); ++area_it) {
                if (endCache->isCellInArea(*area_it, endCell)) {
                    sameAreas = true;
                    break;
                }
            }
            if (!sameAreas) {
                std::vector<Cell*> const & neighbors = endCell->getNeighbors();
                if (neighbors.empty()) {
                    return false;
                }
                area_it = areas.begin();
                for (; area_it != areas.end(); ++area_it) {
                    auto neigh_it = neighbors.begin();
                    for (; neigh_it != neighbors.end(); ++neigh_it) {
                        if (endCache->isCellInArea(*area_it, *neigh_it)) {
                            sameAreas = true;
                            break;
                        }
                    }
                }
            }
            if (!sameAreas) {
                return false;
            }
        }

        // Validate destination footprint cells exist in the cell cache for multi-cell
        if (route->isMultiCell()) {
            if (route->getObject() != nullptr) {
                CellGrid* destGrid = endCache->getLayer()->getCellGrid();
                if (destGrid != nullptr) {
                    std::vector<ModelCoordinate> const destFootprint = destGrid->toMultiCoordinates(
                        end.getLayerCoordinates(), route->getOccupiedCells(route->getRotation()));
                    for (auto const & fc : destFootprint) {
                        Location fcLoc(endCache->getLayer());
                        fcLoc.setLayerCoordinates(fc);
                        if (!endCache->isInCellCache(fcLoc)) {
                            return false;
                        }
                    }
                }
            }
        }

        int32_t sessionId = route->getSessionId();
        if (sessionId == -1) {
            sessionId = makeSessionId();
            route->setSessionId(sessionId);
        }

        std::unique_ptr<RoutePatherSearch> newSearch;
        if (multilayer) {
            newSearch = std::make_unique<MultiLayerSearch>(route, sessionId);
        } else {
            newSearch = std::make_unique<SingleLayerSearch>(route, sessionId);
        }
        if (immediate) {
            while (newSearch->getSearchStatus() != RoutePatherSearch::search_status_complete) {
                newSearch->updateSearch();
                if (newSearch->getSearchStatus() == RoutePatherSearch::search_status_failed) {
                    route->setRouteStatus(ROUTE_FAILED);
                    break;
                }
            }

            if (newSearch->getSearchStatus() == RoutePatherSearch::search_status_complete) {
                newSearch->calcPath();
                route->setRouteStatus(ROUTE_SOLVED);
            }
            return true;
        }
        m_searchStore[sessionId] = std::move(newSearch);
        m_sessions.pushElement(SessionQueue::value_type(m_searchStore[sessionId].get(), priority));
        addSessionId(sessionId);
        return true;
    }

    bool RoutePather::followRoute(Location const & current, Route* route, double speed, Location& nextLocation)
    {
        if (route->getPath().empty()) {
            return false;
        }
        if (Mathd::Equal(speed, 0.0)) {
            return true;
        }

        Location currentPos = current;
        double remaining    = speed;

        while (true) {
            bool nextBlocker = false;
            bool replanned   = false;
            advancePastCurrentNode(currentPos, route);
            Location const currentNode = route->getCurrentNode();
            bool const multiCell       = route->isMultiCell();

            if (!locationsEqual(currentPos, currentNode)) {
                // special blocker check for multicell
                if (multiCell) {
                    int32_t const oldRotation = route->getRotation();
                    // old coordinates
                    std::vector<ModelCoordinate> oldCoords = currentPos.getLayer()->getCellGrid()->toMultiCoordinates(
                        currentPos.getLayerCoordinates(), route->getOccupiedCells(route->getRotation()));
                    oldCoords.push_back(currentPos.getLayerCoordinates());
                    route->setRotation(getAngleBetween(currentPos, currentNode));
                    // new coordinates
                    std::vector<ModelCoordinate> newCoords = currentNode.getLayer()->getCellGrid()->toMultiCoordinates(
                        currentNode.getLayerCoordinates(), route->getOccupiedCells(route->getRotation()));
                    newCoords.push_back(currentNode.getLayerCoordinates());

                    auto nco_it = newCoords.begin();
                    for (; nco_it != newCoords.end(); ++nco_it) {
                        if (currentNode.getLayer()->cellContainsBlockingInstance(*nco_it)) {
                            bool found  = false;
                            auto oco_it = oldCoords.begin();
                            for (; oco_it != oldCoords.end(); ++oco_it) {
                                if (*oco_it == *nco_it) {
                                    found = true;
                                    break;
                                }
                            }
                            // if we have a blocker that is not part of the object
                            if (!found) {
                                // Attempt dynamic replan before giving up
                                Cell* blockerCell = currentNode.getLayer()->getCellCache()->getCell(*nco_it);
                                if (blockerCell != nullptr && shouldAttemptReplan(route, blockerCell)) {
                                    if (replanRoute(route, currentPos)) {
                                        // Replan replaced the path: leave this call and
                                        // let the next update work on the new nodes.
                                        replanned   = true;
                                        nextBlocker = false;
                                        route->setRotation(oldRotation);
                                        break;
                                    }
                                }
                                nextBlocker = true;
                            }
                        }
                        if (nextBlocker) {
                            route->setRotation(oldRotation);
                            break;
                        }
                    }
                } else {
                    route->setRotation(getAngleBetween(currentPos, currentNode));
                    if (currentNode.getLayer()->cellContainsBlockingInstance(currentNode.getLayerCoordinates())) {
                        nextBlocker = true;
                    }
                }
            } else if (!multiCell) {
                Location const prev = route->getPreviousNode();
                if (!locationsEqual(prev, currentNode)) {
                    route->setRotation(getAngleBetween(prev, currentNode));
                } else {
                    Location const nextNode = route->getNextNode();
                    if (!locationsEqual(nextNode, currentNode)) {
                        route->setRotation(getAngleBetween(currentNode, nextNode));
                    }
                }
            }
            if (replanned) {
                nextLocation = currentPos;
                return true;
            }
            // set facinglocation
            ExactModelCoordinate instancePos = currentPos.getMapCoordinates();
            // if next node is blocker
            if (nextBlocker) {
                nextLocation.setLayerCoordinates(FIFE::doublePt2intPt(currentPos.getExactLayerCoordinates()));
                return false;
            }
            // calculate distance
            CellCache* nodeCache           = currentNode.getLayer()->getCellCache();
            CellGrid const * nodeGrid      = currentNode.getLayer()->getCellGrid();
            ExactModelCoordinate targetPos = currentNode.getMapCoordinates();
            Cell const * tmpCell           = nodeCache->getCell(currentNode.getLayerCoordinates());
            if (tmpCell != nullptr) {
                targetPos.z = tmpCell->getLayerCoordinates().z + nodeGrid->getZShift();
            }
            double const dx       = (targetPos.x - instancePos.x) * nodeGrid->getXScale();
            double const dy       = (targetPos.y - instancePos.y) * nodeGrid->getYScale();
            double const distance = Mathd::Sqrt((dx * dx) + (dy * dy));
            // cell speed multi
            double multi     = 1.0;
            double nodeSpeed = remaining;
            if (nodeCache->getCellSpeedMultiplier(currentPos.getLayerCoordinates(), multi)) {
                nodeSpeed *= multi;
            } else {
                multi = nodeCache->getDefaultSpeedMultiplier();
                nodeSpeed *= multi;
            }
            bool pop = false;
            if (nodeSpeed > distance) {
                nodeSpeed = distance;
                pop       = true;
            }
            if (!Mathd::Equal(distance, 0.0) && !pop) {
                Location const prevNode      = route->getPreviousNode();
                CellCache* prevCache         = prevNode.getLayer()->getCellCache();
                ExactModelCoordinate prevPos = route->getPreviousNode().getMapCoordinates();
                tmpCell                      = prevCache->getCell(prevNode.getLayerCoordinates());
                if (tmpCell != nullptr) {
                    CellGrid const * prevGrid = prevNode.getLayer()->getCellGrid();
                    prevPos.z                 = tmpCell->getLayerCoordinates().z + prevGrid->getZShift();
                }
                double const cell_dz = (targetPos.z - prevPos.z);
                if (!Mathd::Equal(cell_dz, 0.0)) {
                    double const cell_dx       = (targetPos.x - prevPos.x);
                    double const cell_dy       = (targetPos.y - prevPos.y);
                    double const cell_distance = Mathd::Sqrt((cell_dx * cell_dx) + (cell_dy * cell_dy));
                    if (cell_dz > 0) {
                        if (locationsEqual(currentPos, currentNode)) {
                            instancePos.z = targetPos.z;
                        } else {
                            instancePos.z =
                                prevPos.z + cell_dz -
                                (4 * (0.5 - (distance / cell_distance)) * (0.5 - (distance / cell_distance)) * cell_dz);
                        }
                    } else if (cell_dz < 0) {
                        if (locationsEqual(currentPos, currentNode)) {
                            instancePos.z = prevPos.z + (4 * (0.5 - (distance / cell_distance)) *
                                                         (0.5 - (distance / cell_distance)) * cell_dz);
                        }
                    }
                }
                instancePos.x += (dx / distance) * nodeSpeed;
                instancePos.y += (dy / distance) * nodeSpeed;
            } else {
                pop = true;
            }
            // pop to next node
            if (pop) {
                nextLocation.setMapCoordinates(targetPos);
                // if cw is false we have reached the end
                bool const cw = route->walkToNextNode();
                // check transistion
                CellCache* cache = nextLocation.getLayer()->getCellCache();
                if (cache != nullptr) {
                    Cell* cell = cache->getCell(nextLocation.getLayerCoordinates());
                    if (cell != nullptr) {
                        TransitionInfo const * ti = cell->getTransition();
                        if (ti != nullptr) {
                            // "beam" if it is a part of path
                            if (cw && !cell->getLayer()->getCellGrid()->isAccessible(
                                          nextLocation.getLayerCoordinates(),
                                          route->getCurrentNode().getLayerCoordinates())) {
                                if (ti->m_difflayer) {
                                    nextLocation.setLayer(ti->m_layer);
                                }
                                nextLocation.setLayerCoordinates(ti->m_mc);
                                return cw;
                            }
                            // immediate "beam"
                            if (ti->m_immediate) {
                                if (ti->m_difflayer) {
                                    nextLocation.setLayer(ti->m_layer);
                                }
                                nextLocation.setLayerCoordinates(ti->m_mc);
                                route->setEndNode(nextLocation);
                                return false;
                            }
                        }
                    }
                }
                if (cw && currentNode.getLayer()->cellContainsBlockingInstance(
                              route->getCurrentNode().getLayerCoordinates())) {
                    if (multiCell) {
                        // For multi-cell, verify the blocker at the next node is not part of self
                        bool selfOwned = false;
                        std::vector<ModelCoordinate> nextFootprint =
                            route->getCurrentNode().getLayer()->getCellGrid()->toMultiCoordinates(
                                route->getCurrentNode().getLayerCoordinates(),
                                route->getOccupiedCells(route->getRotation()));
                        nextFootprint.push_back(route->getCurrentNode().getLayerCoordinates());
                        selfOwned = std::ranges::any_of(nextFootprint, [&](auto const & footprintCell) {
                            return footprintCell == currentNode.getLayerCoordinates();
                        });
                        if (selfOwned) {
                            return cw; // the blocker is part of the multi-cell itself, continue
                        }
                    }
                    // set facing to end blocker
                    Location const facing = route->getCurrentNode();
                    route->setRotation(getAngleBetween(nextLocation, facing));

                    return false;
                }
                if (!cw) {
                    return false;
                }
                if (multi > 0.0) {
                    remaining -= nodeSpeed / multi;
                } else {
                    remaining = 0.0;
                }
                if (remaining <= 0.0) {
                    return true;
                }
                currentPos = nextLocation;
                continue;
            }
            nextLocation.setMapCoordinates(instancePos);

            return true;
        }
    }

    void RoutePather::setMaxTicks(int32_t ticks)
    {
        m_maxTicks = ticks;
    }

    int32_t RoutePather::getMaxTicks()
    {
        return m_maxTicks;
    }

    std::string RoutePather::getName() const
    {
        return "RoutePather";
    }

    bool RoutePather::shouldAttemptReplan(Route* route, Cell* blockerCell)
    {
        assert("blocker cell must be valid" && blockerCell != nullptr);
        assert("route must be valid" && route != nullptr);

        // If the blocker is the destination cell, replanning is futile
        if (route->isMultiCell()) {
            // For multi-cell, check the destination footprint
            Layer const * endLayer = route->getEndNode().getLayer();
            CellGrid* grid         = (endLayer != nullptr) ? endLayer->getCellGrid() : nullptr;
            if (grid != nullptr) {
                std::vector<ModelCoordinate> const destFootprint = grid->toMultiCoordinates(
                    route->getEndNode().getLayerCoordinates(), route->getOccupiedCells(route->getRotation()));
                ModelCoordinate const blockerMc = blockerCell->getLayerCoordinates();
                if (std::ranges::any_of(destFootprint, [&](auto const & fc) {
                        return fc == blockerMc;
                    })) {
                    return false;
                }
            }
        } else {
            if (blockerCell->getLayerCoordinates() == route->getEndNode().getLayerCoordinates() &&
                blockerCell->getLayer() == route->getEndNode().getLayer()) {
                return false;
            }
        }
        return true;
    }

    bool RoutePather::replanRoute(Route* route, Location const & currentPos)
    {
        assert("route must be valid and active" && route != nullptr);
        assert(
            "route must have an active solved path" &&
            (route->getRouteStatus() == ROUTE_SOLVED || route->getRouteStatus() == ROUTE_CREATED));
        static_assert(MAX_COST_INCREASE_RATIO >= 1.0, "cost ratio threshold must be >= 1.0");

        // Solve new route from current position to original destination
        auto newRoute = std::unique_ptr<Route>(createRoute(currentPos, route->getEndNode(), true, route->getCostId()));

        if (newRoute == nullptr || newRoute->getRouteStatus() != ROUTE_SOLVED) {
            return false;
        }

        // Cost threshold: only accept if the new path is not drastically worse
        double const originalRemainingCost = route->getRemainingCostFrom(currentPos);
        double const newCost               = newRoute->getTotalCost();

        assert("new route cost must be finite" && std::isfinite(newCost));
        assert("original remaining cost must be non-negative" && originalRemainingCost >= 0.0);

        if (newCost > originalRemainingCost * MAX_COST_INCREASE_RATIO) {
            // New path is too expensive; consider waiting instead
            return false;
        }

        // Accept the new path while preserving movement progress
        bool const success = route->replacePathKeepingProgress(newRoute->getPath(), currentPos);

        return success;
    }

} // namespace FIFE
