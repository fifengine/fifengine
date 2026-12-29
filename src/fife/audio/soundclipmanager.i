// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_AUDIO_SOUNDCLIPMANAGER_I
#define SWIG_FIFE_AUDIO_SOUNDCLIPMANAGER_I
%module fife
%{
#include "audio/soundclip.h"
#include "audio/soundclipmanager.h"
%}

%typemap(in) (const void *data, size_t size) {
	char *buffer = nullptr;
	Py_ssize_t length = 0;
	if (PyBytes_AsStringAndSize($input, &buffer, &length) == -1) {
		SWIG_fail;
	}
	$1 = buffer;
	$2 = static_cast<size_t>(length);
}

namespace FIFE {
	class SoundClip;

	enum MemoryAudioFormat {
		MEMORY_AUDIO_OGG,
		MEMORY_AUDIO_PCM_S16LE,
		MEMORY_AUDIO_PCM_U8
	};

	class SoundClipManager : public IResourceManager {
	public:
		virtual ~SoundClipManager();
		
		virtual size_t getMemoryUsed() const;
		virtual size_t getTotalResourcesCreated() const;
		virtual size_t getTotalResourcesLoaded() const;
		virtual size_t getTotalResources() const;

		virtual SoundClipPtr create(const std::string& name, IResourceLoader* loader = 0);
		virtual SoundClipPtr load(const std::string& name, IResourceLoader* loader = 0);		
		virtual SoundClipPtr loadFromMemory(const std::string& name, const void* data, size_t size,
		                                    MemoryAudioFormat format, uint64_t sampleRate = 0,
		                                    bool stereo = false);
		virtual SoundClipPtr add(SoundClip* res);

		virtual bool exists(const std::string& name);
		virtual bool exists(ResourceHandle handle);

		virtual void reload(const std::string& name);
		virtual void reload(ResourceHandle handle);
		virtual void reloadAll();
		virtual void loadUnreferenced();

		virtual void free(const std::string& name);
		virtual void free(ResourceHandle handle);
		virtual void freeAll();
		virtual void freeUnreferenced();

		virtual void remove(SoundClipPtr& resource);
		virtual void remove(const std::string& name);
		virtual void remove(ResourceHandle handle);
		virtual void removeAll();
		virtual void removeUnreferenced();

		virtual SoundClipPtr get(const std::string& name);
		virtual SoundClipPtr get(ResourceHandle handle);

		virtual ResourceHandle getResourceHandle(const std::string& name);
	};
}
#endif /* SWIG_FIFE_AUDIO_SOUNDCLIPMANAGER_I */
