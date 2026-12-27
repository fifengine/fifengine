// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_UTIL_RESOURCE_RESOURCE_I
#define SWIG_FIFE_UTIL_RESOURCE_RESOURCE_I
%module fife

%{
#include "util/resource/resource.h"
#include "util/resource/resourcemanager.h"
%}

%shared_ptr(FIFE::IResource);

namespace FIFE {

//	%warnfilter(473) ResourceLoader; // filter out "returning a pointer or reference in a director method is not recommended"
//	%feature("director") ResourceLoader;
//	class ResourceLoader {
//	public:
//		virtual ~ResourceLoader() { };
//		virtual IResource* loadResource(const ResourceLocation& location) = 0;
//	};

	typedef std::size_t ResourceHandle;

	class IResource;

	class IResourceLoader {
	public:
		virtual ~IResourceLoader() { }

		virtual void load(IResource* resource) = 0;
	};

	class IResource {
	public:
		enum ResourceState {
			RES_NOT_LOADED,
			RES_LOADED
		};

		virtual ~IResource();

		virtual const std::string& getName();

		ResourceHandle getHandle();

		virtual ResourceState getState();
		virtual void setState(const ResourceState& state);

		virtual size_t getSize() = 0;

		virtual void load() = 0;
		virtual void free() = 0;
	};

    typedef std::shared_ptr<IResource> ResourcePtr;
	
	class IResourceManager {
	public:
		virtual size_t getMemoryUsed() const = 0;
		virtual size_t getTotalResourcesCreated() const = 0;
		virtual size_t getTotalResourcesLoaded() const = 0;
		virtual size_t getTotalResources() const = 0;
	};
}
#endif /* SWIG_FIFE_UTIL_RESOURCE_RESOURCE_I */
