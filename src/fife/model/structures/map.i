// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_MODEL_STRUCTURES_MAP_I
#define SWIG_FIFE_MODEL_STRUCTURES_MAP_I
%module fife
%{
#include "model/structures/map.h"
%}

%include "util/base/utilbase.i"

namespace FIFE {
  class Layer;
  class Camera;
}

%template(LayerList) std::list<FIFE::Layer*>;
%template(LayerVector) std::vector<FIFE::Layer*>;
%template(CameraVector) std::vector<FIFE::Camera*>;

namespace FIFE {

	class Map;
	class Rect;
	class TriggerManager;

	%feature("director") MapChangeListener;
	class MapChangeListener {
	public:
		virtual ~MapChangeListener() {};
		virtual void onMapChanged(Map* map, std::vector<Layer*>& changedLayers) = 0;
		virtual void onLayerCreate(Map* map, Layer* layer) = 0;
		virtual void onLayerDelete(Map* map, Layer* layer) = 0;
	};

	%ignore Map::getCameras;

	class Map : public FifeClass {
		public:

			Map(const std::string& identifier, RenderBackend* renderbackend, const std::vector<RendererBase*>& renderers, TimeProvider* tp_master=NULL);
			~Map();

            const std::string& getName() const;
            void setName(const std::string& name);

			Layer* createLayer(const std::string& identifier, CellGrid* grid);
			void deleteLayer(Layer* index);

			std::list<Layer*> getLayers() const;
			Layer* getLayer(const std::string& id);

			uint32_t getLayerCount() const;
			void deleteLayers();

			void getMinMaxCoordinates(ExactModelCoordinate& min, ExactModelCoordinate& max);

			void setTimeMultiplier(float multip);
			float getTimeMultiplier() const;

			void addChangeListener(MapChangeListener* listener);
			void removeChangeListener(MapChangeListener* listener);
			bool isChanged();
			std::vector<Layer*>& getChangedLayers();
			Camera* addCamera(const std::string& id, const Rect& viewport);
			void removeCamera(const std::string& id);
			Camera* getCamera(const std::string& id);

			void setFilename(const std::string& file);
			const std::string& getFilename() const;

			void initializeCellCaches();
			void finalizeCellCaches();

			bool update();
			void updateTriggers();
			void render();

			TriggerManager* getTriggerManager() const;
			TriggerManager* getTriggerController() const;
	};

	%extend Map {
		std::vector<FIFE::Camera*> getCameraPtrs() {
			auto const & cameras = $self->getCameras();
			std::vector<FIFE::Camera*> result;
			result.reserve(cameras.size());
			for (auto const& cam : cameras) {
				result.push_back(cam.get());
			}
			return result;
		}
	}

	%pythoncode %{
	def Map_getCameras(self):
		return self.getCameraPtrs()
	Map.getCameras = Map_getCameras
	%}

	// Invalidate the Python proxy of a destroyed Layer.
	%pythoncode %{
def Map_deleteLayer_py(self, obj):
    """Delete `obj` layer; then invalidate its Python proxy."""
    _fife_swig.Map_deleteLayer(self, obj)
    fife_invalidate_proxy(obj)
Map.deleteLayer = Map_deleteLayer_py
%}
}
#endif /* SWIG_FIFE_MODEL_STRUCTURES_MAP_I */
