// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "soundeffectmanager.h"

// Standard C++ library includes
#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <utility>
#include <vector>

// Platform specific includes

// 3rd party library includes

// FIFE includes
#include "audio/soundemitter.h"
#include "soundeffect.h"
#include "soundfilter.h"
#include "util/base/exception.h"
#include "util/log/logger.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_AUDIO);
            return log;
        }

        template <typename T>
        T getALProc(char const * name) noexcept
        {
            void const * ptr = alGetProcAddress(name);
            static_assert(sizeof(T) == sizeof(void*));
            // OpenAL hands back procedure addresses as void* although they are function pointers;
            // bit_cast preserves the representation where reinterpret_cast would be non-portable.
            return std::bit_cast<T>(ptr); // NOLINT(bugprone-bitwise-pointer-cast)
        }

        // Effect Slots
        LPALGENAUXILIARYEFFECTSLOTS alGenAuxiliaryEffectSlots       = nullptr;
        LPALDELETEAUXILIARYEFFECTSLOTS alDeleteAuxiliaryEffectSlots = nullptr;
        LPALISAUXILIARYEFFECTSLOT alIsAuxiliaryEffectSlot           = nullptr;
        LPALAUXILIARYEFFECTSLOTI alAuxiliaryEffectSloti             = nullptr;
        LPALAUXILIARYEFFECTSLOTIV alAuxiliaryEffectSlotiv           = nullptr;
        LPALAUXILIARYEFFECTSLOTF alAuxiliaryEffectSlotf             = nullptr;
        LPALAUXILIARYEFFECTSLOTFV alAuxiliaryEffectSlotfv           = nullptr;
        LPALGETAUXILIARYEFFECTSLOTI alGetAuxiliaryEffectSloti       = nullptr;
        LPALGETAUXILIARYEFFECTSLOTIV alGetAuxiliaryEffectSlotiv     = nullptr;
        LPALGETAUXILIARYEFFECTSLOTF alGetAuxiliaryEffectSlotf       = nullptr;
        LPALGETAUXILIARYEFFECTSLOTFV alGetAuxiliaryEffectSlotfv     = nullptr;

        // Effects
        LPALGENEFFECTS alGenEffects       = nullptr;
        LPALDELETEEFFECTS alDeleteEffects = nullptr;
        LPALISEFFECT alIsEffect           = nullptr;
        LPALEFFECTI alEffecti             = nullptr;
        LPALEFFECTIV alEffectiv           = nullptr;
        LPALEFFECTF alEffectf             = nullptr;
        LPALEFFECTFV alEffectfv           = nullptr;
        LPALGETEFFECTI alGetEffecti       = nullptr;
        LPALGETEFFECTIV alGetEffectiv     = nullptr;
        LPALGETEFFECTF alGetEffectf       = nullptr;
        LPALGETEFFECTFV alGetEffectfv     = nullptr;

        // Filters
        LPALGENFILTERS alGenFilters       = nullptr;
        LPALDELETEFILTERS alDeleteFilters = nullptr;
        LPALISFILTER alIsFilter           = nullptr;
        LPALFILTERI alFilteri             = nullptr;
        LPALFILTERIV alFilteriv           = nullptr;
        LPALFILTERF alFilterf             = nullptr;
        LPALFILTERFV alFilterfv           = nullptr;
        LPALGETFILTERI alGetFilteri       = nullptr;
        LPALGETFILTERIV alGetFilteriv     = nullptr;
        LPALGETFILTERF alGetFilterf       = nullptr;
        LPALGETFILTERFV alGetFilterfv     = nullptr;
    } // namespace

    SoundEffectManager::SoundEffectManager() :
        m_device(nullptr), m_active(false), m_effectSlots{}, m_createdSlots(0), m_maxSlots(0)
    {
    }

    SoundEffectManager::~SoundEffectManager() = default;

    void SoundEffectManager::init(ALCdevice* device)
    {
        m_device = device;

        if (alcIsExtensionPresent(m_device, "ALC_EXT_EFX") == AL_FALSE) {
            // FL_WARN(_log(), "ALC_EXT_EFX not supported!\n");
            return;
        }

        // Slot functions
        alGenAuxiliaryEffectSlots    = getALProc<LPALGENAUXILIARYEFFECTSLOTS>("alGenAuxiliaryEffectSlots");
        alDeleteAuxiliaryEffectSlots = getALProc<LPALDELETEAUXILIARYEFFECTSLOTS>("alDeleteAuxiliaryEffectSlots");
        alIsAuxiliaryEffectSlot      = getALProc<LPALISAUXILIARYEFFECTSLOT>("alIsAuxiliaryEffectSlot");
        alAuxiliaryEffectSloti       = getALProc<LPALAUXILIARYEFFECTSLOTI>("alAuxiliaryEffectSloti");
        alAuxiliaryEffectSlotiv      = getALProc<LPALAUXILIARYEFFECTSLOTIV>("alAuxiliaryEffectSlotiv");
        alAuxiliaryEffectSlotf       = getALProc<LPALAUXILIARYEFFECTSLOTF>("alAuxiliaryEffectSlotf");
        alAuxiliaryEffectSlotfv      = getALProc<LPALAUXILIARYEFFECTSLOTFV>("alAuxiliaryEffectSlotfv");
        alGetAuxiliaryEffectSloti    = getALProc<LPALGETAUXILIARYEFFECTSLOTI>("alGetAuxiliaryEffectSloti");
        alGetAuxiliaryEffectSlotiv   = getALProc<LPALGETAUXILIARYEFFECTSLOTIV>("alGetAuxiliaryEffectSlotiv");
        alGetAuxiliaryEffectSlotf    = getALProc<LPALGETAUXILIARYEFFECTSLOTF>("alGetAuxiliaryEffectSlotf");
        alGetAuxiliaryEffectSlotfv   = getALProc<LPALGETAUXILIARYEFFECTSLOTFV>("alGetAuxiliaryEffectSlotfv");
        if (alGenAuxiliaryEffectSlots == nullptr || alDeleteAuxiliaryEffectSlots == nullptr ||
            alIsAuxiliaryEffectSlot == nullptr || alAuxiliaryEffectSloti == nullptr ||
            alAuxiliaryEffectSlotiv == nullptr || alAuxiliaryEffectSlotf == nullptr ||
            alAuxiliaryEffectSlotfv == nullptr || alGetAuxiliaryEffectSloti == nullptr ||
            alGetAuxiliaryEffectSlotiv == nullptr || alGetAuxiliaryEffectSlotf == nullptr ||
            alGetAuxiliaryEffectSlotfv == nullptr) {
            // FL_WARN(_log(), "Failed initializing slot function pointers\n");
            return;
        }

        // Effect functions
        alGenEffects    = getALProc<LPALGENEFFECTS>("alGenEffects");
        alDeleteEffects = getALProc<LPALDELETEEFFECTS>("alDeleteEffects");
        alIsEffect      = getALProc<LPALISEFFECT>("alIsEffect");
        alEffecti       = getALProc<LPALEFFECTI>("alEffecti");
        alEffectiv      = getALProc<LPALEFFECTIV>("alEffectiv");
        alEffectf       = getALProc<LPALEFFECTF>("alEffectf");
        alEffectfv      = getALProc<LPALEFFECTFV>("alEffectfv");
        alGetEffecti    = getALProc<LPALGETEFFECTI>("alGetEffecti");
        alGetEffectiv   = getALProc<LPALGETEFFECTIV>("alGetEffectiv");
        alGetEffectf    = getALProc<LPALGETEFFECTF>("alGetEffectf");
        alGetEffectfv   = getALProc<LPALGETEFFECTFV>("alGetEffectfv");
        if (alGenEffects == nullptr || alDeleteEffects == nullptr || alIsEffect == nullptr || alEffecti == nullptr ||
            alEffectiv == nullptr || alEffectf == nullptr || alEffectfv == nullptr || alGetEffecti == nullptr ||
            alGetEffectiv == nullptr || alGetEffectf == nullptr || alGetEffectfv == nullptr) {
            // FL_WARN(_log(), "Failed initializing effect function pointers\n");
            return;
        }

        // Filter functions
        alGenFilters    = getALProc<LPALGENFILTERS>("alGenFilters");
        alDeleteFilters = getALProc<LPALDELETEFILTERS>("alDeleteFilters");
        alIsFilter      = getALProc<LPALISFILTER>("alIsFilter");
        alFilteri       = getALProc<LPALFILTERI>("alFilteri");
        alFilteriv      = getALProc<LPALFILTERIV>("alFilteriv");
        alFilterf       = getALProc<LPALFILTERF>("alFilterf");
        alFilterfv      = getALProc<LPALFILTERFV>("alFilterfv");
        alGetFilteri    = getALProc<LPALGETFILTERI>("alGetFilteri");
        alGetFilteriv   = getALProc<LPALGETFILTERIV>("alGetFilteriv");
        alGetFilterf    = getALProc<LPALGETFILTERF>("alGetFilterf");
        alGetFilterfv   = getALProc<LPALGETFILTERFV>("alGetFilterfv");
        if (alGenFilters == nullptr || alDeleteFilters == nullptr || alIsFilter == nullptr || alFilteri == nullptr ||
            alFilteriv == nullptr || alFilterf == nullptr || alFilterfv == nullptr || alGetFilteri == nullptr ||
            alGetFilteriv == nullptr || alGetFilterf == nullptr || alGetFilterfv == nullptr) {
            // FL_WARN(_log(), "Failed initializing filter function pointers\n");
            return;
        }

        m_active = true;

        // create max effect slots
        for (unsigned int& m_effectSlot : m_effectSlots) {
            alGenAuxiliaryEffectSlots(1, &m_effectSlot);
            if (alGetError() != AL_NO_ERROR) {
                break;
            }

            m_freeSlots.push(m_effectSlot);
            m_createdSlots++;
        }
        // fetch maximal slots per source
        alcGetIntegerv(m_device, ALC_MAX_AUXILIARY_SENDS, 1, &m_maxSlots);
        // prepares the presets
        createPresets();
    }

    bool SoundEffectManager::isActive() const
    {
        return m_active;
    }

    SoundEffect* SoundEffectManager::createSoundEffect(SoundEffectType type)
    {
        std::unique_ptr<SoundEffect> effect;
        if (type == SE_EFFECT_REVERB) {
            effect = std::make_unique<Reverb>();
        } else if (type == SE_EFFECT_CHORUS) {
            effect = std::make_unique<Chorus>();
        } else if (type == SE_EFFECT_DISTORTION) {
            effect = std::make_unique<Distortion>();
        } else if (type == SE_EFFECT_ECHO) {
            effect = std::make_unique<Echo>();
        } else if (type == SE_EFFECT_FLANGER) {
            effect = std::make_unique<Flanger>();
        } else if (type == SE_EFFECT_FREQUENCY_SHIFTER) {
            effect = std::make_unique<FrequencyShifter>();
        } else if (type == SE_EFFECT_VOCAL_MORPHER) {
            effect = std::make_unique<VocalMorpher>();
        } else if (type == SE_EFFECT_PITCH_SHIFTER) {
            effect = std::make_unique<PitchShifter>();
        } else if (type == SE_EFFECT_RING_MODULATOR) {
            effect = std::make_unique<RingModulator>();
        } else if (type == SE_EFFECT_AUTOWAH) {
            effect = std::make_unique<Autowah>();
        } else if (type == SE_EFFECT_COMPRESSOR) {
            effect = std::make_unique<Compressor>();
        } else if (type == SE_EFFECT_EQUALIZER) {
            effect = std::make_unique<Equalizer>();
        } else if (type == SE_EFFECT_EAXREVERB) {
            effect = std::make_unique<EaxReverb>();
        }
        if (effect != nullptr) {
            m_effects.push_back(std::move(effect));
            return m_effects.back().get();
        }
        return nullptr;
    }

    SoundEffect* SoundEffectManager::createSoundEffectPreset(SoundEffectPreset type)
    {
        auto it = m_presets.find(type);
        if (it == m_presets.end()) {
            return nullptr;
        }
        auto effect  = std::make_unique<EaxReverb>();
        auto* reverb = effect.get();
        reverb->loadPreset(it->second);
        m_effects.push_back(std::move(effect));
        return m_effects.back().get();
    }

    void SoundEffectManager::deleteSoundEffect(SoundEffect* effect)
    {
        if (effect == nullptr) {
            return;
        }
        disableSoundEffect(effect);

        if (effect->getFilter() != nullptr) {
            removeSoundFilterFromSoundEffect(effect, effect->getFilter());
        }

        auto it = std::ranges::find_if(m_effects, [effect](auto& ptr) {
            return ptr.get() == effect;
        });
        if (it != m_effects.end()) {
            auto effectIt = m_effectEmitters.find(effect);
            if (effectIt != m_effectEmitters.end()) {
                for (auto* emitter : effectIt->second) {
                    emitter->removeEffect(effect);
                }
                m_effectEmitters.erase(effectIt);
            }

            m_effects.erase(it);
        }
    }

    void SoundEffectManager::enableSoundEffect(SoundEffect* effect)
    {
        if ((effect == nullptr) || !isActive()) {
            return;
        }
        if (m_freeSlots.empty() || effect->isEnabled()) {
            if (m_freeSlots.empty()) {
                // FL_WARN(_log(), "No free auxiliary slot available");
            }
            return;
        }

        ALuint const slot = m_freeSlots.front();
        m_freeSlots.pop();
        alAuxiliaryEffectSloti(slot, AL_EFFECTSLOT_EFFECT, static_cast<ALint>(effect->getEffectId()));
        effect->setSlotId(slot);
        effect->setEnabled(true);
        auto effectIt = m_effectEmitters.find(effect);
        if (effectIt != m_effectEmitters.end()) {
            auto emitterIt = effectIt->second.begin();
            for (; emitterIt != effectIt->second.end(); ++emitterIt) {
                if (!(*emitterIt)->isActive()) {
                    continue;
                }
                activateEffect(effect, *emitterIt);
            }
        }
    }

    void SoundEffectManager::disableSoundEffect(SoundEffect* effect)
    {
        if ((effect == nullptr) || !effect->isEnabled()) {
            return;
        }
        alAuxiliaryEffectSloti(effect->getSlotId(), AL_EFFECTSLOT_EFFECT, AL_EFFECT_NULL);
        m_freeSlots.push(effect->getSlotId());
        effect->setSlotId(0);

        auto effectIt = m_effectEmitters.find(effect);
        if (effectIt != m_effectEmitters.end()) {
            auto emitterIt = effectIt->second.begin();
            for (; emitterIt != effectIt->second.end(); ++emitterIt) {
                deactivateEffect(effect, *emitterIt);
            }
        }
        effect->setEnabled(false);
    }

    void SoundEffectManager::addEmitterToSoundEffect(SoundEffect* effect, SoundEmitter* emitter)
    {
        if ((effect == nullptr) || (emitter == nullptr)) {
            return;
        }
        if (std::cmp_equal(emitter->getEffectCount(), m_maxSlots)) {
            // FL_WARN(_log(), "Maximal effect number for SoundEmitter reached");
            return;
        }
        m_effectEmitters[effect].push_back(emitter);
        emitter->addEffect(effect);
        if (isActive()) {
            activateEffect(effect, emitter);
        }
    }

    void SoundEffectManager::removeEmitterFromSoundEffect(SoundEffect* effect, SoundEmitter* emitter)
    {
        if ((effect == nullptr) || (emitter == nullptr)) {
            return;
        }
        auto effectIt = m_effectEmitters.find(effect);
        if (effectIt == m_effectEmitters.end()) {
            // FL_WARN(_log(), "SoundEmitter can not removed from unknown effect");
            return;
        }
        bool found      = false;
        auto emitterIt  = effectIt->second.begin();
        auto emitterEnd = effectIt->second.end();
        while (emitterIt != emitterEnd) {
            if ((*emitterIt) == emitter) {
                if (emitter->isActive()) {
                    deactivateEffect(effect, emitter);
                }
                emitter->removeEffect(effect);
                effectIt->second.erase(emitterIt++);
                found = true;
            } else {
                ++emitterIt;
            }
        }
        if (!found) {
            // FL_WARN(_log(), "SoundEmitter could not be found for the given effect.");
            return;
        }
    }

    void SoundEffectManager::addSoundFilterToSoundEffect(SoundEffect* effect, SoundFilter* filter)
    {
        if ((effect == nullptr) || (filter == nullptr)) {
            return;
        }
        if (effect->getFilter() != nullptr) {
            // FL_WARN(_log(), "SoundEffect already has a filter");
            return;
        }
        effect->setFilter(filter);
        m_filterdEffects[filter].push_back(effect);
        if (effect->isEnabled()) {
            disableSoundEffect(effect);
            enableSoundEffect(effect);
        }
    }

    void SoundEffectManager::removeSoundFilterFromSoundEffect(SoundEffect* effect, SoundFilter* filter)
    {
        if ((effect == nullptr) || (filter == nullptr)) {
            return;
        }
        auto filterIt = m_filterdEffects.find(filter);
        if (filterIt == m_filterdEffects.end()) {
            // FL_WARN(_log(), "SoundEffect can not removed from unknown filter");
            return;
        }
        bool found     = false;
        auto effectIt  = filterIt->second.begin();
        auto effectEnd = filterIt->second.end();
        while (effectIt != effectEnd) {
            if ((*effectIt) == effect) {
                effect->setFilter(nullptr);
                if (effect->isEnabled()) {
                    disableSoundEffect(effect);
                    enableSoundEffect(effect);
                }
                filterIt->second.erase(effectIt++);
                found = true;
            } else {
                ++effectIt;
            }
        }
        if (!found) {
            // FL_WARN(_log(), "SoundEffect could not be found for the given filter.");
            return;
        }
    }

    void SoundEffectManager::activateEffect(SoundEffect* effect, SoundEmitter* emitter) const
    {
        if ((effect == nullptr) || (emitter == nullptr) || !isActive() || !effect->isEnabled()) {
            return;
        }
        auto number         = static_cast<ALuint>(emitter->getEffectNumber(effect));
        ALuint const filter = (effect->getFilter() != nullptr) ? effect->getFilter()->getFilterId() : AL_FILTER_NULL;
        alSource3i(
            emitter->getSource(),
            AL_AUXILIARY_SEND_FILTER,
            static_cast<ALint>(effect->getSlotId()),
            static_cast<ALint>(number),
            static_cast<ALint>(filter));
    }

    void SoundEffectManager::deactivateEffect(SoundEffect const * effect, SoundEmitter* emitter) const
    {
        if ((effect == nullptr) || (emitter == nullptr) || !isActive() || !effect->isEnabled()) {
            return;
        }
        auto number = static_cast<ALuint>(emitter->getEffectNumber(effect));
        alSource3i(
            emitter->getSource(),
            AL_AUXILIARY_SEND_FILTER,
            AL_EFFECTSLOT_NULL,
            static_cast<ALint>(number),
            AL_FILTER_NULL);
    }

    SoundFilter* SoundEffectManager::createSoundFilter(SoundFilterType type)
    {
        auto filter = std::make_unique<SoundFilter>(type);
        m_filters.push_back(std::move(filter));
        return m_filters.back().get();
    }

    void SoundEffectManager::deleteSoundFilter(SoundFilter* filter)
    {
        if (filter == nullptr) {
            return;
        }
        disableDirectSoundFilter(filter);

        auto it = std::ranges::find_if(m_filters, [filter](auto& ptr) {
            return ptr.get() == filter;
        });
        if (it != m_filters.end()) {
            auto filterIt = m_filterdEmitters.find(filter);
            if (filterIt != m_filterdEmitters.end()) {
                for (auto* emitter : filterIt->second) {
                    emitter->setDirectFilter(nullptr);
                }
                m_filterdEmitters.erase(filterIt);
            }

            auto filterItt = m_filterdEffects.find(filter);
            if (filterItt != m_filterdEffects.end()) {
                for (auto* effect : filterItt->second) {
                    effect->setFilter(nullptr);
                    if (effect->isEnabled()) {
                        disableSoundEffect(effect);
                        enableSoundEffect(effect);
                    }
                }
                m_filterdEffects.erase(filterItt);
            }

            m_filters.erase(it);
        }
    }

    void SoundEffectManager::enableDirectSoundFilter(SoundFilter* filter)
    {
        if ((filter == nullptr) || !isActive() || filter->isEnabled()) {
            return;
        }
        filter->setEnabled(true);
        auto filterIt = m_filterdEmitters.find(filter);
        if (filterIt != m_filterdEmitters.end()) {
            auto emitterIt = filterIt->second.begin();
            for (; emitterIt != filterIt->second.end(); ++emitterIt) {
                if ((*emitterIt)->isActive()) {
                    activateFilter(filter, *emitterIt);
                }
            }
        }
    }

    void SoundEffectManager::disableDirectSoundFilter(SoundFilter* filter)
    {
        if ((filter == nullptr) || !filter->isEnabled()) {
            return;
        }
        auto filterIt = m_filterdEmitters.find(filter);
        if (filterIt != m_filterdEmitters.end()) {
            auto emitterIt = filterIt->second.begin();
            for (; emitterIt != filterIt->second.end(); ++emitterIt) {
                if ((*emitterIt)->isActive()) {
                    deactivateFilter(filter, *emitterIt);
                }
            }
        }
        filter->setEnabled(false);
    }

    void SoundEffectManager::addEmitterToDirectSoundFilter(SoundFilter* filter, SoundEmitter* emitter)
    {
        if ((filter == nullptr) || (emitter == nullptr)) {
            return;
        }
        if (emitter->getDirectFilter() != nullptr) {
            // FL_WARN(_log(), "SoundEmitter already has a direct filter");
            return;
        }
        emitter->setDirectFilter(filter);
        m_filterdEmitters[filter].push_back(emitter);
        if (emitter->isActive()) {
            activateFilter(filter, emitter);
        }
    }

    void SoundEffectManager::removeEmitterFromDirectSoundFilter(SoundFilter* filter, SoundEmitter* emitter)
    {
        if ((filter == nullptr) || (emitter == nullptr)) {
            return;
        }
        auto filterIt = m_filterdEmitters.find(filter);
        if (filterIt == m_filterdEmitters.end()) {
            // FL_WARN(_log(), "SoundEmitter can not removed from unknown filter");
            return;
        }
        bool found      = false;
        auto emitterIt  = filterIt->second.begin();
        auto emitterEnd = filterIt->second.end();
        while (emitterIt != emitterEnd) {
            if ((*emitterIt) == emitter) {
                if (emitter->isActive()) {
                    deactivateFilter(filter, emitter);
                }
                emitter->setDirectFilter(nullptr);
                filterIt->second.erase(emitterIt++);
                found = true;
            } else {
                ++emitterIt;
            }
        }
        if (!found) {
            // FL_WARN(_log(), "SoundEmitter could not be found for the given filter.");
            return;
        }
    }

    /* static */ void SoundEffectManager::activateFilter(SoundFilter const * filter, SoundEmitter const * emitter)
    {
        if ((filter == nullptr) || (emitter == nullptr) || !filter->isEnabled()) {
            return;
        }
        alSourcei(emitter->getSource(), AL_DIRECT_FILTER, static_cast<ALint>(filter->getFilterId()));
    }

    /* static */ void SoundEffectManager::deactivateFilter(SoundFilter const * filter, SoundEmitter const * emitter)
    {
        if ((filter == nullptr) || (emitter == nullptr) || !filter->isEnabled()) {
            return;
        }
        alSourcei(emitter->getSource(), AL_DIRECT_FILTER, AL_FILTER_NULL);
    }

    void SoundEffectManager::createPresets()
    {
        EFXEAXREVERBPROPERTIES const prop1   = EFX_REVERB_PRESET_GENERIC;
        EFXEAXREVERBPROPERTIES const prop2   = EFX_REVERB_PRESET_PADDEDCELL;
        EFXEAXREVERBPROPERTIES const prop3   = EFX_REVERB_PRESET_ROOM;
        EFXEAXREVERBPROPERTIES const prop4   = EFX_REVERB_PRESET_BATHROOM;
        EFXEAXREVERBPROPERTIES const prop5   = EFX_REVERB_PRESET_LIVINGROOM;
        EFXEAXREVERBPROPERTIES const prop6   = EFX_REVERB_PRESET_STONEROOM;
        EFXEAXREVERBPROPERTIES const prop7   = EFX_REVERB_PRESET_AUDITORIUM;
        EFXEAXREVERBPROPERTIES const prop8   = EFX_REVERB_PRESET_CONCERTHALL;
        EFXEAXREVERBPROPERTIES const prop9   = EFX_REVERB_PRESET_CAVE;
        EFXEAXREVERBPROPERTIES const prop10  = EFX_REVERB_PRESET_ARENA;
        EFXEAXREVERBPROPERTIES const prop11  = EFX_REVERB_PRESET_HANGAR;
        EFXEAXREVERBPROPERTIES const prop12  = EFX_REVERB_PRESET_CARPETEDHALLWAY;
        EFXEAXREVERBPROPERTIES const prop13  = EFX_REVERB_PRESET_HALLWAY;
        EFXEAXREVERBPROPERTIES const prop14  = EFX_REVERB_PRESET_STONECORRIDOR;
        EFXEAXREVERBPROPERTIES const prop15  = EFX_REVERB_PRESET_ALLEY;
        EFXEAXREVERBPROPERTIES const prop16  = EFX_REVERB_PRESET_FOREST;
        EFXEAXREVERBPROPERTIES const prop17  = EFX_REVERB_PRESET_CITY;
        EFXEAXREVERBPROPERTIES const prop18  = EFX_REVERB_PRESET_MOUNTAINS;
        EFXEAXREVERBPROPERTIES const prop19  = EFX_REVERB_PRESET_QUARRY;
        EFXEAXREVERBPROPERTIES const prop20  = EFX_REVERB_PRESET_PLAIN;
        EFXEAXREVERBPROPERTIES const prop21  = EFX_REVERB_PRESET_PARKINGLOT;
        EFXEAXREVERBPROPERTIES const prop22  = EFX_REVERB_PRESET_SEWERPIPE;
        EFXEAXREVERBPROPERTIES const prop23  = EFX_REVERB_PRESET_UNDERWATER;
        EFXEAXREVERBPROPERTIES const prop24  = EFX_REVERB_PRESET_DRUGGED;
        EFXEAXREVERBPROPERTIES const prop25  = EFX_REVERB_PRESET_DIZZY;
        EFXEAXREVERBPROPERTIES const prop26  = EFX_REVERB_PRESET_PSYCHOTIC;
        EFXEAXREVERBPROPERTIES const prop27  = EFX_REVERB_PRESET_CASTLE_SMALLROOM;
        EFXEAXREVERBPROPERTIES const prop28  = EFX_REVERB_PRESET_CASTLE_SHORTPASSAGE;
        EFXEAXREVERBPROPERTIES const prop29  = EFX_REVERB_PRESET_CASTLE_MEDIUMROOM;
        EFXEAXREVERBPROPERTIES const prop30  = EFX_REVERB_PRESET_CASTLE_LARGEROOM;
        EFXEAXREVERBPROPERTIES const prop31  = EFX_REVERB_PRESET_CASTLE_LONGPASSAGE;
        EFXEAXREVERBPROPERTIES const prop32  = EFX_REVERB_PRESET_CASTLE_HALL;
        EFXEAXREVERBPROPERTIES const prop33  = EFX_REVERB_PRESET_CASTLE_CUPBOARD;
        EFXEAXREVERBPROPERTIES const prop34  = EFX_REVERB_PRESET_CASTLE_COURTYARD;
        EFXEAXREVERBPROPERTIES const prop35  = EFX_REVERB_PRESET_CASTLE_ALCOVE;
        EFXEAXREVERBPROPERTIES const prop36  = EFX_REVERB_PRESET_FACTORY_SMALLROOM;
        EFXEAXREVERBPROPERTIES const prop37  = EFX_REVERB_PRESET_FACTORY_SHORTPASSAGE;
        EFXEAXREVERBPROPERTIES const prop38  = EFX_REVERB_PRESET_FACTORY_MEDIUMROOM;
        EFXEAXREVERBPROPERTIES const prop39  = EFX_REVERB_PRESET_FACTORY_LARGEROOM;
        EFXEAXREVERBPROPERTIES const prop40  = EFX_REVERB_PRESET_FACTORY_LONGPASSAGE;
        EFXEAXREVERBPROPERTIES const prop41  = EFX_REVERB_PRESET_FACTORY_HALL;
        EFXEAXREVERBPROPERTIES const prop42  = EFX_REVERB_PRESET_FACTORY_CUPBOARD;
        EFXEAXREVERBPROPERTIES const prop43  = EFX_REVERB_PRESET_FACTORY_COURTYARD;
        EFXEAXREVERBPROPERTIES const prop44  = EFX_REVERB_PRESET_FACTORY_ALCOVE;
        EFXEAXREVERBPROPERTIES const prop45  = EFX_REVERB_PRESET_ICEPALACE_SMALLROOM;
        EFXEAXREVERBPROPERTIES const prop46  = EFX_REVERB_PRESET_ICEPALACE_SHORTPASSAGE;
        EFXEAXREVERBPROPERTIES const prop47  = EFX_REVERB_PRESET_ICEPALACE_MEDIUMROOM;
        EFXEAXREVERBPROPERTIES const prop48  = EFX_REVERB_PRESET_ICEPALACE_LARGEROOM;
        EFXEAXREVERBPROPERTIES const prop49  = EFX_REVERB_PRESET_ICEPALACE_LONGPASSAGE;
        EFXEAXREVERBPROPERTIES const prop50  = EFX_REVERB_PRESET_ICEPALACE_HALL;
        EFXEAXREVERBPROPERTIES const prop51  = EFX_REVERB_PRESET_ICEPALACE_CUPBOARD;
        EFXEAXREVERBPROPERTIES const prop52  = EFX_REVERB_PRESET_ICEPALACE_COURTYARD;
        EFXEAXREVERBPROPERTIES const prop53  = EFX_REVERB_PRESET_ICEPALACE_ALCOVE;
        EFXEAXREVERBPROPERTIES const prop54  = EFX_REVERB_PRESET_SPACESTATION_SMALLROOM;
        EFXEAXREVERBPROPERTIES const prop55  = EFX_REVERB_PRESET_SPACESTATION_SHORTPASSAGE;
        EFXEAXREVERBPROPERTIES const prop56  = EFX_REVERB_PRESET_SPACESTATION_MEDIUMROOM;
        EFXEAXREVERBPROPERTIES const prop57  = EFX_REVERB_PRESET_SPACESTATION_LARGEROOM;
        EFXEAXREVERBPROPERTIES const prop58  = EFX_REVERB_PRESET_SPACESTATION_LONGPASSAGE;
        EFXEAXREVERBPROPERTIES const prop59  = EFX_REVERB_PRESET_SPACESTATION_HALL;
        EFXEAXREVERBPROPERTIES const prop60  = EFX_REVERB_PRESET_SPACESTATION_CUPBOARD;
        EFXEAXREVERBPROPERTIES const prop61  = EFX_REVERB_PRESET_SPACESTATION_ALCOVE;
        EFXEAXREVERBPROPERTIES const prop62  = EFX_REVERB_PRESET_WOODEN_SMALLROOM;
        EFXEAXREVERBPROPERTIES const prop63  = EFX_REVERB_PRESET_WOODEN_SHORTPASSAGE;
        EFXEAXREVERBPROPERTIES const prop64  = EFX_REVERB_PRESET_WOODEN_MEDIUMROOM;
        EFXEAXREVERBPROPERTIES const prop65  = EFX_REVERB_PRESET_WOODEN_LARGEROOM;
        EFXEAXREVERBPROPERTIES const prop66  = EFX_REVERB_PRESET_WOODEN_LONGPASSAGE;
        EFXEAXREVERBPROPERTIES const prop67  = EFX_REVERB_PRESET_WOODEN_HALL;
        EFXEAXREVERBPROPERTIES const prop68  = EFX_REVERB_PRESET_WOODEN_CUPBOARD;
        EFXEAXREVERBPROPERTIES const prop69  = EFX_REVERB_PRESET_WOODEN_COURTYARD;
        EFXEAXREVERBPROPERTIES const prop70  = EFX_REVERB_PRESET_WOODEN_ALCOVE;
        EFXEAXREVERBPROPERTIES const prop71  = EFX_REVERB_PRESET_SPORT_EMPTYSTADIUM;
        EFXEAXREVERBPROPERTIES const prop72  = EFX_REVERB_PRESET_SPORT_SQUASHCOURT;
        EFXEAXREVERBPROPERTIES const prop73  = EFX_REVERB_PRESET_SPORT_SMALLSWIMMINGPOOL;
        EFXEAXREVERBPROPERTIES const prop74  = EFX_REVERB_PRESET_SPORT_LARGESWIMMINGPOOL;
        EFXEAXREVERBPROPERTIES const prop75  = EFX_REVERB_PRESET_SPORT_GYMNASIUM;
        EFXEAXREVERBPROPERTIES const prop76  = EFX_REVERB_PRESET_SPORT_FULLSTADIUM;
        EFXEAXREVERBPROPERTIES const prop77  = EFX_REVERB_PRESET_SPORT_STADIUMTANNOY;
        EFXEAXREVERBPROPERTIES const prop78  = EFX_REVERB_PRESET_PREFAB_WORKSHOP;
        EFXEAXREVERBPROPERTIES const prop79  = EFX_REVERB_PRESET_PREFAB_SCHOOLROOM;
        EFXEAXREVERBPROPERTIES const prop80  = EFX_REVERB_PRESET_PREFAB_PRACTISEROOM;
        EFXEAXREVERBPROPERTIES const prop81  = EFX_REVERB_PRESET_PREFAB_OUTHOUSE;
        EFXEAXREVERBPROPERTIES const prop82  = EFX_REVERB_PRESET_PREFAB_CARAVAN;
        EFXEAXREVERBPROPERTIES const prop83  = EFX_REVERB_PRESET_DOME_TOMB;
        EFXEAXREVERBPROPERTIES const prop84  = EFX_REVERB_PRESET_PIPE_SMALL;
        EFXEAXREVERBPROPERTIES const prop85  = EFX_REVERB_PRESET_DOME_SAINTPAULS;
        EFXEAXREVERBPROPERTIES const prop86  = EFX_REVERB_PRESET_PIPE_LONGTHIN;
        EFXEAXREVERBPROPERTIES const prop87  = EFX_REVERB_PRESET_PIPE_LARGE;
        EFXEAXREVERBPROPERTIES const prop88  = EFX_REVERB_PRESET_PIPE_RESONANT;
        EFXEAXREVERBPROPERTIES const prop89  = EFX_REVERB_PRESET_OUTDOORS_BACKYARD;
        EFXEAXREVERBPROPERTIES const prop90  = EFX_REVERB_PRESET_OUTDOORS_ROLLINGPLAINS;
        EFXEAXREVERBPROPERTIES const prop91  = EFX_REVERB_PRESET_OUTDOORS_DEEPCANYON;
        EFXEAXREVERBPROPERTIES const prop92  = EFX_REVERB_PRESET_OUTDOORS_CREEK;
        EFXEAXREVERBPROPERTIES const prop93  = EFX_REVERB_PRESET_OUTDOORS_VALLEY;
        EFXEAXREVERBPROPERTIES const prop94  = EFX_REVERB_PRESET_MOOD_HEAVEN;
        EFXEAXREVERBPROPERTIES const prop95  = EFX_REVERB_PRESET_MOOD_HELL;
        EFXEAXREVERBPROPERTIES const prop96  = EFX_REVERB_PRESET_MOOD_MEMORY;
        EFXEAXREVERBPROPERTIES const prop97  = EFX_REVERB_PRESET_DRIVING_COMMENTATOR;
        EFXEAXREVERBPROPERTIES const prop98  = EFX_REVERB_PRESET_DRIVING_PITGARAGE;
        EFXEAXREVERBPROPERTIES const prop99  = EFX_REVERB_PRESET_DRIVING_INCAR_RACER;
        EFXEAXREVERBPROPERTIES const prop100 = EFX_REVERB_PRESET_DRIVING_INCAR_SPORTS;
        EFXEAXREVERBPROPERTIES const prop101 = EFX_REVERB_PRESET_DRIVING_INCAR_LUXURY;
        EFXEAXREVERBPROPERTIES const prop102 = EFX_REVERB_PRESET_DRIVING_FULLGRANDSTAND;
        EFXEAXREVERBPROPERTIES const prop103 = EFX_REVERB_PRESET_DRIVING_EMPTYGRANDSTAND;
        EFXEAXREVERBPROPERTIES const prop104 = EFX_REVERB_PRESET_DRIVING_TUNNEL;
        EFXEAXREVERBPROPERTIES const prop105 = EFX_REVERB_PRESET_CITY_STREETS;
        EFXEAXREVERBPROPERTIES const prop106 = EFX_REVERB_PRESET_CITY_SUBWAY;
        EFXEAXREVERBPROPERTIES const prop107 = EFX_REVERB_PRESET_CITY_MUSEUM;
        EFXEAXREVERBPROPERTIES const prop108 = EFX_REVERB_PRESET_CITY_LIBRARY;
        EFXEAXREVERBPROPERTIES const prop109 = EFX_REVERB_PRESET_CITY_UNDERPASS;
        EFXEAXREVERBPROPERTIES const prop110 = EFX_REVERB_PRESET_CITY_ABANDONED;
        EFXEAXREVERBPROPERTIES const prop111 = EFX_REVERB_PRESET_DUSTYROOM;
        EFXEAXREVERBPROPERTIES const prop112 = EFX_REVERB_PRESET_CHAPEL;
        EFXEAXREVERBPROPERTIES const prop113 = EFX_REVERB_PRESET_SMALLWATERROOM;

        m_presets[SE_PRESET_GENERIC]                   = prop1;
        m_presets[SE_PRESET_PADDEDCELL]                = prop2;
        m_presets[SE_PRESET_ROOM]                      = prop3;
        m_presets[SE_PRESET_BATHROOM]                  = prop4;
        m_presets[SE_PRESET_LIVINGROOM]                = prop5;
        m_presets[SE_PRESET_STONEROOM]                 = prop6;
        m_presets[SE_PRESET_AUDITORIUM]                = prop7;
        m_presets[SE_PRESET_CONCERTHALL]               = prop8;
        m_presets[SE_PRESET_CAVE]                      = prop9;
        m_presets[SE_PRESET_ARENA]                     = prop10;
        m_presets[SE_PRESET_HANGAR]                    = prop11;
        m_presets[SE_PRESET_CARPETEDHALLWAY]           = prop12;
        m_presets[SE_PRESET_HALLWAY]                   = prop13;
        m_presets[SE_PRESET_STONECORRIDOR]             = prop14;
        m_presets[SE_PRESET_ALLEY]                     = prop15;
        m_presets[SE_PRESET_FOREST]                    = prop16;
        m_presets[SE_PRESET_CITY]                      = prop17;
        m_presets[SE_PRESET_MOUNTAINS]                 = prop18;
        m_presets[SE_PRESET_QUARRY]                    = prop19;
        m_presets[SE_PRESET_PLAIN]                     = prop20;
        m_presets[SE_PRESET_PARKINGLOT]                = prop21;
        m_presets[SE_PRESET_SEWERPIPE]                 = prop22;
        m_presets[SE_PRESET_UNDERWATER]                = prop23;
        m_presets[SE_PRESET_DRUGGED]                   = prop24;
        m_presets[SE_PRESET_DIZZY]                     = prop25;
        m_presets[SE_PRESET_PSYCHOTIC]                 = prop26;
        m_presets[SE_PRESET_CASTLE_SMALLROOM]          = prop27;
        m_presets[SE_PRESET_CASTLE_SHORTPASSAGE]       = prop28;
        m_presets[SE_PRESET_CASTLE_MEDIUMROOM]         = prop29;
        m_presets[SE_PRESET_CASTLE_LARGEROOM]          = prop30;
        m_presets[SE_PRESET_CASTLE_LONGPASSAGE]        = prop31;
        m_presets[SE_PRESET_CASTLE_HALL]               = prop32;
        m_presets[SE_PRESET_CASTLE_CUPBOARD]           = prop33;
        m_presets[SE_PRESET_CASTLE_COURTYARD]          = prop34;
        m_presets[SE_PRESET_CASTLE_ALCOVE]             = prop35;
        m_presets[SE_PRESET_FACTORY_SMALLROOM]         = prop36;
        m_presets[SE_PRESET_FACTORY_SHORTPASSAGE]      = prop37;
        m_presets[SE_PRESET_FACTORY_MEDIUMROOM]        = prop38;
        m_presets[SE_PRESET_FACTORY_LARGEROOM]         = prop39;
        m_presets[SE_PRESET_FACTORY_LONGPASSAGE]       = prop40;
        m_presets[SE_PRESET_FACTORY_HALL]              = prop41;
        m_presets[SE_PRESET_FACTORY_CUPBOARD]          = prop42;
        m_presets[SE_PRESET_FACTORY_COURTYARD]         = prop43;
        m_presets[SE_PRESET_FACTORY_ALCOVE]            = prop44;
        m_presets[SE_PRESET_ICEPALACE_SMALLROOM]       = prop45;
        m_presets[SE_PRESET_ICEPALACE_SHORTPASSAGE]    = prop46;
        m_presets[SE_PRESET_ICEPALACE_MEDIUMROOM]      = prop47;
        m_presets[SE_PRESET_ICEPALACE_LARGEROOM]       = prop48;
        m_presets[SE_PRESET_ICEPALACE_LONGPASSAGE]     = prop49;
        m_presets[SE_PRESET_ICEPALACE_HALL]            = prop50;
        m_presets[SE_PRESET_ICEPALACE_CUPBOARD]        = prop51;
        m_presets[SE_PRESET_ICEPALACE_COURTYARD]       = prop52;
        m_presets[SE_PRESET_ICEPALACE_ALCOVE]          = prop53;
        m_presets[SE_PRESET_SPACESTATION_SMALLROOM]    = prop54;
        m_presets[SE_PRESET_SPACESTATION_SHORTPASSAGE] = prop55;
        m_presets[SE_PRESET_SPACESTATION_MEDIUMROOM]   = prop56;
        m_presets[SE_PRESET_SPACESTATION_LARGEROOM]    = prop57;
        m_presets[SE_PRESET_SPACESTATION_LONGPASSAGE]  = prop58;
        m_presets[SE_PRESET_SPACESTATION_HALL]         = prop59;
        m_presets[SE_PRESET_SPACESTATION_CUPBOARD]     = prop60;
        m_presets[SE_PRESET_SPACESTATION_ALCOVE]       = prop61;
        m_presets[SE_PRESET_WOODEN_SMALLROOM]          = prop62;
        m_presets[SE_PRESET_WOODEN_SHORTPASSAGE]       = prop63;
        m_presets[SE_PRESET_WOODEN_MEDIUMROOM]         = prop64;
        m_presets[SE_PRESET_WOODEN_LARGEROOM]          = prop65;
        m_presets[SE_PRESET_WOODEN_LONGPASSAGE]        = prop66;
        m_presets[SE_PRESET_WOODEN_HALL]               = prop67;
        m_presets[SE_PRESET_WOODEN_CUPBOARD]           = prop68;
        m_presets[SE_PRESET_WOODEN_COURTYARD]          = prop69;
        m_presets[SE_PRESET_WOODEN_ALCOVE]             = prop70;
        m_presets[SE_PRESET_SPORT_EMPTYSTADIUM]        = prop71;
        m_presets[SE_PRESET_SPORT_SQUASHCOURT]         = prop72;
        m_presets[SE_PRESET_SPORT_SMALLSWIMMINGPOOL]   = prop73;
        m_presets[SE_PRESET_SPORT_LARGESWIMMINGPOOL]   = prop74;
        m_presets[SE_PRESET_SPORT_GYMNASIUM]           = prop75;
        m_presets[SE_PRESET_SPORT_FULLSTADIUM]         = prop76;
        m_presets[SE_PRESET_SPORT_STADIUMTANNOY]       = prop77;
        m_presets[SE_PRESET_PREFAB_WORKSHOP]           = prop78;
        m_presets[SE_PRESET_PREFAB_SCHOOLROOM]         = prop79;
        m_presets[SE_PRESET_PREFAB_PRACTISEROOM]       = prop80;
        m_presets[SE_PRESET_PREFAB_OUTHOUSE]           = prop81;
        m_presets[SE_PRESET_PREFAB_CARAVAN]            = prop82;
        m_presets[SE_PRESET_DOME_TOMB]                 = prop83;
        m_presets[SE_PRESET_PIPE_SMALL]                = prop84;
        m_presets[SE_PRESET_DOME_SAINTPAULS]           = prop85;
        m_presets[SE_PRESET_PIPE_LONGTHIN]             = prop86;
        m_presets[SE_PRESET_PIPE_LARGE]                = prop87;
        m_presets[SE_PRESET_PIPE_RESONANT]             = prop88;
        m_presets[SE_PRESET_OUTDOORS_BACKYARD]         = prop89;
        m_presets[SE_PRESET_OUTDOORS_ROLLINGPLAINS]    = prop90;
        m_presets[SE_PRESET_OUTDOORS_DEEPCANYON]       = prop91;
        m_presets[SE_PRESET_OUTDOORS_CREEK]            = prop92;
        m_presets[SE_PRESET_OUTDOORS_VALLEY]           = prop93;
        m_presets[SE_PRESET_MOOD_HEAVEN]               = prop94;
        m_presets[SE_PRESET_MOOD_HELL]                 = prop95;
        m_presets[SE_PRESET_MOOD_MEMORY]               = prop96;
        m_presets[SE_PRESET_DRIVING_COMMENTATOR]       = prop97;
        m_presets[SE_PRESET_DRIVING_PITGARAGE]         = prop98;
        m_presets[SE_PRESET_DRIVING_INCAR_RACER]       = prop99;
        m_presets[SE_PRESET_DRIVING_INCAR_SPORTS]      = prop100;
        m_presets[SE_PRESET_DRIVING_INCAR_LUXURY]      = prop101;
        m_presets[SE_PRESET_DRIVING_FULLGRANDSTAND]    = prop102;
        m_presets[SE_PRESET_DRIVING_EMPTYGRANDSTAND]   = prop103;
        m_presets[SE_PRESET_DRIVING_TUNNEL]            = prop104;
        m_presets[SE_PRESET_CITY_STREETS]              = prop105;
        m_presets[SE_PRESET_CITY_SUBWAY]               = prop106;
        m_presets[SE_PRESET_CITY_MUSEUM]               = prop107;
        m_presets[SE_PRESET_CITY_LIBRARY]              = prop108;
        m_presets[SE_PRESET_CITY_UNDERPASS]            = prop109;
        m_presets[SE_PRESET_CITY_ABANDONED]            = prop110;
        m_presets[SE_PRESET_DUSTYROOM]                 = prop111;
        m_presets[SE_PRESET_CHAPEL]                    = prop112;
        m_presets[SE_PRESET_SMALLWATERROOM]            = prop113;
    }

} // namespace FIFE
