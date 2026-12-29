// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_MODEL_STRUCTURES_LAYER_I
#define SWIG_FIFE_MODEL_STRUCTURES_LAYER_I
%module fife
%{
#include "model/structures/layer.h"
%}

%include "model/metamodel/modelcoords.i"
%include "model/metamodel/grids/cellgrids.i"
%include "util/structures/utilstructures.i"
%include "util/base/utilbase.i"

// --- Ownership contract for instance transfer ------------------------------
// `Layer::addInstance` (and its explicit-ownership alias `adoptInstance`)
// *adopts* ownership of `instance` into this Layer; the Layer destroys it in
// ~Layer / deleteInstance. The caller must NOT also delete it. SWIG applies
// `DISOWN` so a Python proxy passed in has `thisown` cleared to False.
// (Mirrors Model::adoptPather.) Symmetric removal is `removeInstance`
// (non-owning; caller regains ownership); `deleteInstance` removes + destroys.
%apply SWIGTYPE *DISOWN { FIFE::Instance *instance };
%apply SWIGTYPE *DISOWN { FIFE::Layer::adoptInstance::instance };

namespace FIFE {

	class Map;
	class Instance;
	class Object;
	class CellGrid;
	class CellCache;
	
	enum PathingStrategy {
		CELL_EDGES_ONLY,
		CELL_EDGES_AND_DIAGONALS
	};	

	enum SortingStrategy {
		SORTING_CAMERA,
		SORTING_LOCATION,
		SORTING_CAMERA_AND_LOCATION
	};

	%feature("director") LayerChangeListener;
	class LayerChangeListener {
	public:
		virtual ~LayerChangeListener() {};
		virtual void onLayerChanged(Layer* layer, std::vector<Instance*>& changedInstances) = 0;
		virtual void onInstanceCreate(Layer* layer, Instance* instance) = 0;
		virtual void onInstanceDelete(Layer* layer, Instance* instance) = 0;
	};
	

	class Layer : public FifeClass {
		public:
			Layer(const std::string& identifier, Map* map, CellGrid* geometry);
			~Layer();

			const std::string& getName() const;
			void setName(const std::string& name);

			CellGrid* getCellGrid() const;
			void setCellGrid(CellGrid* grid);

			Map* getMap();
			bool hasInstances() const;
			Instance* createInstance(Object* object, const ModelCoordinate& p, const std::string& id="");
			Instance* createInstance(Object* object, const ExactModelCoordinate& p, const std::string& id="");
			// Adopt `instance` into this layer (ownership transfers to the layer).
			bool addInstance(Instance* instance, const ExactModelCoordinate& p);
			// Remove `instance` from this layer; NON-owning, caller regains ownership. No delete.
			// (SWIG `removeInstance` restores `thisown` on the proxy; see %pythoncode below.)
			void removeInstance(Instance* object);
			// Remove `instance` from this layer AND delete it (notify onInstanceDelete + onInstanceDeleted).
			void deleteInstance(Instance* object);

			const std::vector<Instance*>& getInstances() const;
			std::vector<Instance*> getInstances(const std::string& identifier);
			std::vector<Instance*> getInstancesAt(Location& loc, bool use_exactcoordinates=false);
			std::list<Instance*> getInstancesIn(Rect& rec);
			std::vector<Instance*> getInstancesInLine(const ModelCoordinate& pt1, const ModelCoordinate& pt2);
			std::vector<Instance*> getInstancesInCircle(const ModelCoordinate& center, uint16_t radius);
			std::vector<Instance*> getInstancesInCircleSegment(const ModelCoordinate& center, uint16_t radius, int32_t sangle, int32_t eangle);
			Instance* getInstance(const std::string& id);

			void setInstancesVisible(bool vis);
			void setLayerTransparency(uint8_t transparency);
			uint8_t getLayerTransparency();
			void getMinMaxCoordinates(ModelCoordinate& min, ModelCoordinate& max, const Layer* layer = 0) const;
			bool cellContainsBlockingInstance(const ModelCoordinate& cellCoordinate);
			std::vector<Instance*> getBlockingInstances(const ModelCoordinate& cellCoordinate);
			void toggleInstancesVisible();
			bool areInstancesVisible() const;

			void setPathingStrategy(PathingStrategy strategy);
			PathingStrategy getPathingStrategy();
			
			void setSortingStrategy(SortingStrategy strategy);
			SortingStrategy getSortingStrategy() const;

			void setWalkable(bool walkable);
			bool isWalkable();
			
			void setInteract(bool interact, const std::string& id);
			bool isInteract();
			const std::string& getWalkableId();
			
			void addInteractLayer(Layer* layer);
			const std::vector<Layer*>& getInteractLayers();
			void removeInteractLayer(Layer* layer);

			void createCellCache();
			CellCache* getCellCache();
			void destroyCellCache();
			
			void addChangeListener(LayerChangeListener* listener);
			void removeChangeListener(LayerChangeListener* listener);
			bool isChanged();
			std::vector<Instance*>& getChangedInstances();

			void setStatic(bool stati);
			bool isStatic();
	};

	// Explicit-ownership alias for addInstance: adopts `instance` into this
	// layer. SWIG applies DISOWN to `instance` (thisown=false on the proxy).
	%extend Layer {
		bool adoptInstance(FIFE::Instance* instance, const FIFE::ExactModelCoordinate& p) {
			return $self->addInstance(instance, p);
		}
	}

	// Symmetric removal: `removeInstance` is NON-owning; caller regains ownership.
	// This shim calls the generated `_fife_swig.Layer_removeInstance` and then
	// restores `thisown` on the proxy when removing an engine-owned instance.
	%pythoncode %{
def Layer_removeInstance_py(self, obj):
    """Remove `obj` from this layer; NON-owning. Caller regains ownership.

    Symmetric with `addInstance`/`adoptInstance`: if `obj` was engine-owned
    (`thisown == False`, e.g. adopted or created via `createInstance`), it is
    restored to `thisown == True`. No delete happens here; use `deleteInstance`
    to remove and destroy.
    """
    was_engine_owned = (not getattr(obj, "thisown", True))
    _fife_swig.Layer_removeInstance(self, obj)
    if was_engine_owned:
        obj.thisown = True
Layer.removeInstance = Layer_removeInstance_py
%}

	// Proxy invalidation: after destroying `obj`,
	// invalidate the Python proxy via shared `fife_invalidate_proxy` (utilbase.i).
	%pythoncode %{
def Layer_deleteInstance_py(self, obj):
    """Remove `obj` from this layer AND destroy it; then invalidate `obj`."""
    _fife_swig.Layer_deleteInstance(self, obj)
    fife_invalidate_proxy(obj)
Layer.deleteInstance = Layer_deleteInstance_py
%}
}
#endif /* SWIG_FIFE_MODEL_STRUCTURES_LAYER_I */
