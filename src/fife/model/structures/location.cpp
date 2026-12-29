// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "location.h"

// Standard C++ library includes
#include <string>

// 3rd party library includes

// FIFE includes
#include "layer.h"
#include "model/metamodel/grids/cellgrid.h"
#include "util/base/exception.h"

namespace FIFE
{
    namespace
    {
        // The string is built in a function-local static inside the lambda, so no exception
        // escapes during static initialization; the check cannot see through the lambda.
        // NOLINTNEXTLINE(bugprone-throwing-static-initialization)
        std::string& INVALID_LAYER_SET = []() -> std::string& {
            static std::string s = "Cannot set layer coordinates, given layer is not initialized properly";
            return s;
        }();
        // The string is built in a function-local static inside the lambda, so no exception
        // escapes during static initialization; the check cannot see through the lambda.
        // NOLINTNEXTLINE(bugprone-throwing-static-initialization)
        std::string& INVALID_LAYER_GET = []() -> std::string& {
            static std::string s = "Cannot get layer coordinates, layer is not initialized properly";
            return s;
        }();
    } // namespace

    Location::Location() : m_layer(nullptr)
    {
        reset();
    }

    Location::Location(Location const & loc) = default;

    Location::Location(Layer* layer) : m_layer(layer)
    {
        m_exact_layer_coords.x = 0;
        m_exact_layer_coords.y = 0;
        m_exact_layer_coords.z = 0;
    }

    void Location::reset()
    {
        m_exact_layer_coords.x = 0;
        m_exact_layer_coords.y = 0;
        m_exact_layer_coords.z = 0;
        m_layer                = nullptr;
    }

    Location& Location::operator=(Location const & rhs)
    {
        if (this == &rhs) {
            return *this;
        }
        m_layer                = rhs.m_layer;
        m_exact_layer_coords.x = rhs.m_exact_layer_coords.x;
        m_exact_layer_coords.y = rhs.m_exact_layer_coords.y;
        m_exact_layer_coords.z = rhs.m_exact_layer_coords.z;
        return *this;
    }

    Map* Location::getMap() const
    {
        if (m_layer == nullptr) {
            return nullptr;
        }
        return m_layer->getMap();
    }

    void Location::setLayer(Layer* layer)
    {
        m_layer = layer;
    }

    Layer* Location::getLayer() const
    {
        return m_layer;
    }

    void Location::setExactLayerCoordinates(ExactModelCoordinate const & coordinates)
    {
        if (!isValid()) {
            throw NotSet(INVALID_LAYER_SET);
        }
        m_exact_layer_coords = coordinates;
    }

    void Location::setLayerCoordinates(ModelCoordinate const & coordinates)
    {
        setExactLayerCoordinates(intPt2doublePt(coordinates));
    }

    void Location::setMapCoordinates(ExactModelCoordinate const & coordinates)
    {
        if (!isValid()) {
            throw NotSet(INVALID_LAYER_SET);
        }
        m_exact_layer_coords = m_layer->getCellGrid()->toExactLayerCoordinates(coordinates);
    }

    ExactModelCoordinate& Location::getExactLayerCoordinatesRef()
    {
        return m_exact_layer_coords;
    }

    ExactModelCoordinate const & Location::getExactLayerCoordinates() const
    {
        return m_exact_layer_coords;
    }

    ModelCoordinate Location::getLayerCoordinates() const
    {
        return m_layer->getCellGrid()->toLayerCoordinatesFromExactLayerCoordinates(m_exact_layer_coords);
    }

    ExactModelCoordinate Location::getMapCoordinates() const
    {
        return m_layer->getCellGrid()->toMapCoordinates(m_exact_layer_coords);
    }

    bool Location::isValid() const
    {
        return isValid(m_layer);
    }

    /* static */ bool Location::isValid(Layer const * layer)
    {
        return ((layer != nullptr) && (layer->getCellGrid() != nullptr));
    }

    ExactModelCoordinate Location::getExactLayerCoordinates(Layer const * layer) const
    {
        if (!isValid(layer)) {
            throw NotSet(INVALID_LAYER_GET);
        }

        if (layer == m_layer) {
            return m_exact_layer_coords;
        }

        CellGrid* cg1 = m_layer->getCellGrid();
        CellGrid* cg2 = layer->getCellGrid();
        return cg2->toExactLayerCoordinates(cg1->toMapCoordinates(m_exact_layer_coords));
    }

    ModelCoordinate Location::getLayerCoordinates(Layer const * layer) const
    {
        if (!isValid(layer)) {
            throw NotSet(INVALID_LAYER_GET);
        }

        if (layer == m_layer) {
            return getLayerCoordinates();
        }

        CellGrid* cg1 = m_layer->getCellGrid();
        CellGrid* cg2 = layer->getCellGrid();
        return cg2->toLayerCoordinates(cg1->toMapCoordinates(m_exact_layer_coords));
    }

    double Location::getCellOffsetDistance() const
    {
        ExactModelCoordinate const & pt = m_exact_layer_coords;
        double const dx                 = pt.x - static_cast<double>(static_cast<int32_t>(pt.x));
        double const dy                 = pt.y - static_cast<double>(static_cast<int32_t>(pt.y));
        return Mathd::Sqrt((dx * dx) + (dy * dy));
    }

    std::ostream& operator<<(std::ostream& os, Location const & l)
    {
        ExactModelCoordinate const & p = l.getExactLayerCoordinates();
        return os << "x=" << p.x << ", y=" << p.y;
    }

    double Location::getMapDistanceTo(Location const & location) const
    {
        ExactModelCoordinate const current = getMapCoordinates();
        ExactModelCoordinate const target  = location.getMapCoordinates();

        double const rx = current.x - target.x;
        double const ry = current.y - target.y;
        double const rz = current.z - target.z;

        return Mathd::Sqrt((rx * rx) + (ry * ry) + (rz * rz));
    }

    double Location::getLayerDistanceTo(Location const & location) const
    {
        ModelCoordinate const current = getLayerCoordinates();
        ModelCoordinate const target  = location.getLayerCoordinates(m_layer);

        double const rx = current.x - target.x;
        double const ry = current.y - target.y;
        double const rz = current.z - target.z;

        return Mathd::Sqrt((rx * rx) + (ry * ry) + (rz * rz));
    }
} // namespace FIFE
