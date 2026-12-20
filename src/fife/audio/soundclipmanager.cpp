// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "soundclipmanager.h"

// Standard C++ library includes
#include <cstring>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "audio/memorysounddecoder.h"
#include "loaders/native/audio/sounddecoder_ogg.h"
#include "util/base/exception.h"
#include "util/log/logger.h"
#include "util/resource/resource.h"
#include "util/resource/resourcemanager.h"
#include "vfs/raw/rawdata.h"
#include "vfs/raw/rawdatamemsource.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_RESMGR);
            return log;
        }
    } // namespace

    SoundClipManager::~SoundClipManager() = default;

    size_t SoundClipManager::getMemoryUsed() const
    {
        size_t totalSize = 0;

        auto it    = m_sclipHandleMap.begin();
        auto itend = m_sclipHandleMap.end();

        for (; it != itend; ++it) {
            totalSize += it->second->getSize();
        }

        return totalSize;
    }

    size_t SoundClipManager::getTotalResourcesCreated() const
    {
        auto it      = m_sclipHandleMap.begin();
        auto itend   = m_sclipHandleMap.end();
        size_t count = 0;

        for (; it != itend; ++it) {
            if (it->second->getState() == IResource::RES_NOT_LOADED) {
                count++;
            }
        }

        return count;
    }

    size_t SoundClipManager::getTotalResourcesLoaded() const
    {
        auto it      = m_sclipHandleMap.begin();
        auto itend   = m_sclipHandleMap.end();
        size_t count = 0;

        for (; it != itend; ++it) {
            if (it->second->getState() == IResource::RES_LOADED) {
                count++;
            }
        }

        return count;
    }

    size_t SoundClipManager::getTotalResources() const
    {
        return m_sclipHandleMap.size();
    }

    SoundClipPtr SoundClipManager::create(IResourceLoader* loader)
    {
        auto ptr = std::make_unique<SoundClip>(loader);
        return add(ptr.release());
    }

    SoundClipPtr SoundClipManager::create(std::string const & name, IResourceLoader* loader)
    {
        if (exists(name)) {
            {
                // FL_WARN(
                // _log(),
                // std::format(
                // "SoundClipManager::create(std::string, IResourceLoader* loader) - Resource name {} was "
                // "previously created.  Returning original SoundClip...",
                // name));
            }
            return get(name);
        }

        auto ptr = std::make_unique<SoundClip>(name, loader);
        return add(ptr.release());
    }

    SoundClipPtr SoundClipManager::load(std::string const & name, IResourceLoader* loader)
    {
        auto nit = m_sclipNameMap.find(name);

        if (nit != m_sclipNameMap.end()) {
            if (nit->second->getState() == IResource::RES_NOT_LOADED) {
                nit->second->load();
            }

            return nit->second;
        }

        // was not found so create and load resource
        SoundClipPtr const ptr = create(name, loader);
        try {
            ptr->load();
        } catch (...) {
            // Do not leave a half-created resource in the manager.
            remove(name);
            throw;
        }

        if (ptr->getState() == IResource::RES_NOT_LOADED) {
            {
                // FL_WARN(
                // _log(),
                // std::format(
                // "SoundClipManager::load(std::string) - Resource name {} was not found and could not be loaded.",
                // name));
            }
            remove(name);
        }

        return ptr;
    }

    SoundClipPtr SoundClipManager::add(SoundClip* res)
    {
        assert(res);
        assert(!(exists(res->getHandle()) || exists(res->getName())));

        SoundClipPtr const resptr(res);

        std::pair<SoundClipHandleMapIterator, bool> returnValue;
        returnValue = m_sclipHandleMap.insert(SoundClipHandleMapPair(res->getHandle(), resptr));

        if (returnValue.second) {
            m_sclipNameMap.insert(
                SoundClipNameMapPair(returnValue.first->second->getName(), returnValue.first->second));
        } else {
            {
                // FL_WARN(
                // _log(),
                // std::format(
                // "SoundClipManager::add(IResource*) - Resource {} already exists.... ignoring.",
                // res->getName()));
            }
        }

        return returnValue.first->second;
    }

    bool SoundClipManager::exists(std::string const & name)
    {
        auto it = m_sclipNameMap.find(name);
        return it != m_sclipNameMap.end();
    }

    bool SoundClipManager::exists(ResourceHandle handle)
    {
        auto it = m_sclipHandleMap.find(handle);
        return it != m_sclipHandleMap.end();
    }

    void SoundClipManager::reload(std::string const & name)
    {
        auto nit = m_sclipNameMap.find(name);

        if (nit != m_sclipNameMap.end()) {
            if (nit->second->getState() == IResource::RES_LOADED) {
                nit->second->free();
            }
            nit->second->load();
            return;
        }

        {
            // FL_WARN(_log(), std::format("SoundClipManager::reload(std::string) - Resource name {} not found.",
            // name));
        }
    }

    void SoundClipManager::reload(ResourceHandle handle)
    {
        auto it = m_sclipHandleMap.find(handle);

        if (it != m_sclipHandleMap.end()) {
            if (it->second->getState() == IResource::RES_LOADED) {
                it->second->free();
            }
            it->second->load();
            return;
        }

        {
            // FL_WARN(
            // _log(),
            // std::format("SoundClipManager::reload(ResourceHandle) - Resource handle {} not found.", handle));
        }
    }

    void SoundClipManager::reloadAll()
    {
        auto it    = m_sclipHandleMap.begin();
        auto itend = m_sclipHandleMap.end();

        for (; it != itend; ++it) {
            if (it->second->getState() == IResource::RES_LOADED) {
                it->second->free();
            }
            it->second->load();
        }
    }

    void SoundClipManager::loadUnreferenced()
    {
        auto it    = m_sclipHandleMap.begin();
        auto itend = m_sclipHandleMap.end();

        int32_t count = 0;
        for (; it != itend; ++it) {
            if (it->second.use_count() == 2 && it->second->getState() != IResource::RES_LOADED) {
                it->second->load();
                count++;
            }
        }
        {
            FL_DBG(
                _log(), std::format("SoundClipManager::loadUnreferenced() - Loaded {} unreferenced resources.", count));
        }
    }

    void SoundClipManager::free(std::string const & name)
    {
        auto nit = m_sclipNameMap.find(name);

        if (nit != m_sclipNameMap.end()) {
            if (nit->second->getState() == IResource::RES_LOADED) {
                nit->second->free();
            }
            return;
        }

        {
            // FL_WARN(_log(), std::format("SoundClipManager::free(std::string) - Resource name {} not found.", name));
        }
    }

    void SoundClipManager::free(ResourceHandle handle)
    {
        auto it = m_sclipHandleMap.find(handle);
        if (it != m_sclipHandleMap.end()) {
            if (it->second->getState() == IResource::RES_LOADED) {
                it->second->free();
            }
            return;
        }

        {
            // FL_WARN(
            // _log(), std::format("SoundClipManager::free(ResourceHandle) - Resource handle {} not found.", handle));
        }
    }

    void SoundClipManager::freeAll()
    {
        auto it    = m_sclipHandleMap.begin();
        auto itend = m_sclipHandleMap.end();

        int32_t count = 0;

        for (; it != itend; ++it) {
            if (it->second->getState() == IResource::RES_LOADED) {
                it->second->free();
                count++;
            }
        }

        {
            FL_DBG(_log(), std::format("SoundClipManager::freeAll() - Freed all {} resources.", count));
        }
    }

    void SoundClipManager::freeUnreferenced()
    {
        auto it    = m_sclipHandleMap.begin();
        auto itend = m_sclipHandleMap.end();

        int32_t count = 0;
        for (; it != itend; ++it) {
            if (it->second.use_count() == 2 && it->second->getState() == IResource::RES_LOADED) {
                it->second->free();
                count++;
            }
        }

        {
            FL_DBG(
                _log(), std::format("SoundClipManager::freeUnreferenced() - Freed {} unreferenced resources.", count));
        }
    }

    void SoundClipManager::remove(SoundClipPtr& resource)
    {
        auto it  = m_sclipHandleMap.find(resource->getHandle());
        auto nit = m_sclipNameMap.find(resource->getName());

        if (it != m_sclipHandleMap.end()) {
            m_sclipHandleMap.erase(it);

            if (nit != m_sclipNameMap.end()) {
                m_sclipNameMap.erase(nit);
                return;
            }
            assert(false); // should never get here
        }

        {
            // FL_WARN(
            // _log(),
            // std::format(
            // "SoundClipManager::remove(ResourcePtr&) - Resource {} was not found.", resource->getName()));
        }
    }

    void SoundClipManager::remove(std::string const & name)
    {
        std::size_t handle = 0;

        auto nit = m_sclipNameMap.find(name);
        if (nit != m_sclipNameMap.end()) {
            handle = nit->second->getHandle();
            m_sclipNameMap.erase(nit);
        } else {
            {
                // FL_WARN(
                // _log(), std::format("SoundClipManager::remove(std::string) - Resource {} was not found.", name));
            }
            return;
        }

        auto it = m_sclipHandleMap.find(handle);
        if (it != m_sclipHandleMap.end()) {
            m_sclipHandleMap.erase(it);
            return;
        }

        assert(false); // should never get here
    }

    void SoundClipManager::remove(ResourceHandle handle)
    {
        std::string name;

        auto it = m_sclipHandleMap.find(handle);

        if (it != m_sclipHandleMap.end()) {
            name = it->second->getName();
            m_sclipHandleMap.erase(it);
        } else {
            {
                // FL_WARN(
                // _log(),
                // std::format(
                // "SoundClipManager::remove(ResourceHandle) - Resource handle {} was not found.", handle));
            }
            return;
        }

        auto nit = m_sclipNameMap.find(name);
        if (nit != m_sclipNameMap.end()) {
            m_sclipNameMap.erase(nit);
            return;
        }

        assert(false); // should never get here
    }

    void SoundClipManager::removeAll()
    {
        // should always be equal
        assert(m_sclipHandleMap.size() == m_sclipNameMap.size());

        size_t const count = m_sclipHandleMap.size();

        m_sclipHandleMap.clear();
        m_sclipNameMap.clear();

        {
            FL_DBG(_log(), std::format("SoundClipManager::removeAll() - Removed all {} resources.", count));
        }
    }

    void SoundClipManager::removeUnreferenced()
    {
        // Collect first: remove() erases from the map we iterate over.
        std::vector<ResourceHandle> handles;
        handles.reserve(m_sclipHandleMap.size());
        for (auto const& [handle, resource] : m_sclipHandleMap) {
            if (resource.use_count() == 2) {
                handles.push_back(handle);
            }
        }

        for (ResourceHandle const handle : handles) {
            remove(handle);
        }

        {
            FL_DBG(
                _log(),
                std::format(
                    "SoundClipManager::removeUnreferenced() - Removed {} unreferenced resources.",
                    handles.size()));
        }
    }

    SoundClipPtr SoundClipManager::get(std::string const & name)
    {
        auto nit = m_sclipNameMap.find(name);

        if (nit != m_sclipNameMap.end()) {
            if (nit->second->getState() != IResource::RES_LOADED) {
                // resource is not loaded so load it
                nit->second->load();
            }
            return nit->second;
        }

        // not found so attempt to create and load the resource
        SoundClipPtr const ptr = load(name);
        return ptr;
    }

    SoundClipPtr SoundClipManager::get(ResourceHandle handle)
    {
        auto it = m_sclipHandleMap.find(handle);
        if (it != m_sclipHandleMap.end()) {
            if (it->second->getState() != IResource::RES_LOADED) {
                // resource is not loaded so load it
                it->second->load();
            }
            return it->second;
        }

        {
            // FL_WARN(
            // _log(),
            // std::format("SoundClipManager::get(ResourceHandle) - Resource handle {} is undefined.", handle));
        }

        return {};
    }

    ResourceHandle SoundClipManager::getResourceHandle(std::string const & name)
    {
        auto nit = m_sclipNameMap.find(name);
        if (nit != m_sclipNameMap.end()) {
            return nit->second->getHandle();
        }

        {
            // FL_WARN(
            // _log(),
            // std::format("SoundClipManager::getResourceHandle(std::string) - Resource {} is undefined.", name));
        }

        return 0;
    }

    SoundClipPtr SoundClipManager::loadFromMemory(
        std::string const & name,
        void const * data,
        size_t size,
        MemoryAudioFormat format,
        uint64_t sampleRate,
        bool stereo)
    {
        if (exists(name)) {
            return get(name);
        }
        if ((data == nullptr) || (size == 0)) {
            throw InvalidArgument("SoundClipManager::loadFromMemory: empty audio data");
        }

        std::unique_ptr<SoundDecoder> decoder;
        switch (format) {
        case MemoryAudioFormat::MEMORY_AUDIO_OGG: {
            if (size > std::numeric_limits<uint32_t>::max()) {
                throw InvalidArgument("SoundClipManager::loadFromMemory: OGG data too large");
            }
            auto source = std::make_unique<RawDataMemSource>(static_cast<uint32_t>(size));
            std::memcpy(source->getRawData(), data, size);
            auto raw = std::make_unique<RawData>(source.release());
            decoder  = std::make_unique<SoundDecoderOgg>(raw.release());
            break;
        }
        case MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE:
        case MemoryAudioFormat::MEMORY_AUDIO_PCM_U8: {
            if (sampleRate == 0) {
                throw InvalidArgument("SoundClipManager::loadFromMemory: PCM sample rate is required");
            }
            auto const * bytes = static_cast<uint8_t const *>(data);
            decoder            = std::make_unique<MemorySoundDecoder>(
                std::span<uint8_t const>(bytes, size),
                sampleRate,
                stereo,
                format == MemoryAudioFormat::MEMORY_AUDIO_PCM_U8);
            break;
        }
        default:
            throw InvalidArgument("SoundClipManager::loadFromMemory: unknown audio format");
        }

        auto clip = std::make_unique<SoundClip>(name);
        clip->loadFromDecoder(std::move(decoder));
        return add(clip.release());
    }

} // namespace FIFE
