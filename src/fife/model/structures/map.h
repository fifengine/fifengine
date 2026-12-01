// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_MAP_MAP_H
#define FIFE_MAP_MAP_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <list>
#include <map>
#include <memory>
#include <string>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "location.h"
#include "model/metamodel/timeprovider.h"
#include "util/base/fifeclass.h"
#include "util/resource/resource.h"
#include "util/structures/rect.h"

namespace FIFE
{

    class RendererBase;
    class RenderBackend;
    class Layer;
    class CellGrid;
    class Map;
    class Camera;
    class Instance;
    class TriggerManager;

    /** Listener interface for changes happening on map
     */
    class FIFE_API MapChangeListener
    {
        public:
            virtual ~MapChangeListener() = default;

            /** Called when some layer is changed on map. @see LayerChangeListener
             * Layer is effectively changed, in case some of its instances
             * is created, deleted or changed during latest update cycle
             * @param map where change occurred
             * @param changedLayers list of layers containing some changes
             * @note Does not report layer creations and deletions
             */
            virtual void onMapChanged(Map* map, std::vector<Layer*>& changedLayers) = 0;

            /** Called when some layer gets created on the map
             * @param map where change occurred
             * @param layer which got created
             */
            virtual void onLayerCreate(Map* map, Layer* layer) = 0;

            /** Called when some layer gets deleted on map
             * @param map where change occurred
             * @param layer which will be deleted
             * @note right after this call, layer actually gets deleted!
             */
            virtual void onLayerDelete(Map* map, Layer* layer) = 0;
    };

    /** A container of \c Layer(s).
     *
     * The actual data is contained in \c Layer objects
     * @see Layer
     */
    class FIFE_API Map : public FifeClass
    {
        public:
            /** Construct a map
             * To add map to model, one should call Model::addMap (otherwise
             * map is not registered with the engine properly)
             */
            Map(std::string identifier,
                RenderBackend* renderbackend,
                std::vector<RendererBase*> const & renderers,
                TimeProvider* tp_master = nullptr);

            /** Destructor
             */
            ~Map() override;

            /** Get the name for this map.
             */
            std::string const & getName() const
            {
                return m_name;
            }

            /** Sets the name for this map.
             */
            void setName(std::string const & name)
            {
                m_name = name;
            }

            /** Add a Layer to this Map. Map owns the returned pointer to the new Layer, so don't delete it!
             */
            Layer* createLayer(std::string const & identifier, CellGrid* grid);

            /** Delete a layer from the map
             */
            void deleteLayer(Layer*);

            /** Get the layers on this map.
             */
            std::list<Layer*> getLayers() const;

            /** Get the layer with the given id.
             */
            Layer* getLayer(std::string const & identifier);

            /** Get the overall number of layers
             */
            uint32_t getLayerCount() const;

            /** Delete all layers from the map
             */
            void deleteLayers();

            /** Retrieves the minimum/maximum coordinates of instances on the map.
             * @param min A reference to a ExactModelCoordinate that will hold the minimum coordinate.
             * @param max A reference to a ExactModelCoordinate that will hold the maximum coordinate.
             */
            void getMinMaxCoordinates(ExactModelCoordinate& min, ExactModelCoordinate& max);

            /** Called once per simulation step to update gameplay state on the map
             *  (instance transfers, layers, cell caches and change notifications).
             *  This does not depend on any camera being active.
             * @returns true, if map was changed
             */
            bool update();

            /** Evaluates and dispatches this map's triggers. Called once per
             *  simulation step after update(), independently of rendering.
             */
            void updateTriggers();

            /** Updates and renders enabled cameras. Camera-dependent; called only
             *  from the rendering part of the frame.
             */
            void render();

            /** Sets speed for the map. See Model::setTimeMultiplier.
             */
            void setTimeMultiplier(float multip)
            {
                m_timeProvider.setMultiplier(multip);
            }

            /** Gets model speed. @see setTimeMultiplier.
             */
            float getTimeMultiplier() const
            {
                return m_timeProvider.getMultiplier();
            }

            /** Gets timeprovider used in the map
             */
            TimeProvider* getTimeProvider()
            {
                return &m_timeProvider;
            }

            /** Adds new change listener
             * @param listener to add
             */
            void addChangeListener(MapChangeListener* listener);

            /** Removes associated change listener
             * @param listener to remove
             */
            void removeChangeListener(MapChangeListener const * listener);

            /** Returns true, if map information was changed during previous update round
             */
            bool isChanged()
            {
                return !m_changedLayers.empty();
            }

            /** Returns layers that were changed during previous update round
             */
            std::vector<Layer*>& getChangedLayers()
            {
                return m_changedLayers;
            }

            /** Adds camera to the map. The Map takes ownership of the camera
                    so don't delete it.
            */
            Camera* addCamera(std::string const & id, Rect const & viewport);

            /** Removes a camera from the map
             */
            void removeCamera(std::string const & id);

            /** Get a camera by its identifier.
             */
            Camera* getCamera(std::string const & id);

            /** Get a list containing all cameras.
             */
            std::vector<std::unique_ptr<Camera>> const & getCameras() const;

            /** Return the number of enabled cameras in this map.
             */
            uint32_t getActiveCameraCount() const;

            void setFilename(std::string const & file)
            {
                m_filename = file;
            }
            std::string const & getFilename() const
            {
                return m_filename;
            }

            /** Adds instance that is to be transferred to another layer.
             * @param instance A pointer to the instance that is to be transferred.
             * @param target A const reference to the target location.
             */
            void addInstanceForTransfer(Instance* instance, Location const & target);

            /** Removes instance that should be transferred to another layer.
             * @param instance A pointer to the instance that should be transferred.
             */
            void removeInstanceForTransfer(Instance* instance);

            /** Creates cellcaches for this map. Called from maploader.
             */
            void initializeCellCaches();

            /** Creates cellcaches for this map. Called from maploader.
             */
            void finalizeCellCaches();

            /** Returns the map's trigger manager.
             */
            TriggerManager* getTriggerManager() const
            {
                return m_triggerManager.get();
            };

            /** Legacy accessor; returns the same object as getTriggerManager().
             */
            TriggerManager* getTriggerController() const
            {
                return getTriggerManager();
            };

        private:
            std::string m_name;
            std::string m_filename;

            std::list<std::unique_ptr<Layer>> m_layers;
            TimeProvider m_timeProvider;

            Map(Map const & map);
            Map& operator=(Map const & map);

            //! listeners for map changes
            std::vector<MapChangeListener*> m_changeListeners;

            //! holds changed layers after each update
            std::vector<Layer*> m_changedLayers;

            //! holds the cameras attached to this map
            std::vector<std::unique_ptr<Camera>> m_cameras;

            //! pointer to renderbackend
            RenderBackend* m_renderBackend;

            //! holds handles to all created renderers
            std::vector<RendererBase*> m_renderers;

            //! true, if something was changed on map during previous update (layer change, creation, deletion)
            bool m_changed;

            //! holds instances which should be transferred on the next update
            std::map<Instance*, Location> m_transferInstances;

            std::unique_ptr<TriggerManager> m_triggerManager;
    };

} // namespace FIFE

#endif
