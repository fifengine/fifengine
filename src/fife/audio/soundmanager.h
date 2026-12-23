// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_SOUNDMANAGER_H
#define FIFE_SOUNDMANAGER_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <map>
#include <memory>
#include <queue>
#include <string>
#include <vector>
// 3rd party library includes

// FIFE includes
#include "audiobus.h"
#include "duckmixer.h"
#include "fife_openal.h"
#include "model/metamodel/modelcoords.h"
#include "soundconfig.h"
#include "soundqueue.h"
#include "util/base/singleton.h"

namespace FIFE
{

    /** Distance model from OpenAL
     */
    enum SoundDistanceModelType : uint8_t
    {
        SD_DISTANCE_NONE,
        SD_DISTANCE_INVERSE,
        SD_DISTANCE_INVERSE_CLAMPED,
        SD_DISTANCE_LINEAR,
        SD_DISTANCE_LINEAR_CLAMPED,
        SD_DISTANCE_EXPONENT,
        SD_DISTANCE_EXPONENT_CLAMPED
    };

    /** SoundManager state
     */
    enum SoundManagerState : uint8_t
    {
        SM_STATE_INACTIV,
        SM_STATE_PLAY,
        SM_STATE_PAUSE,
        SM_STATE_STOP
    };

    class SoundEffectManager;
    class SoundEffect;
    class SoundFilter;
    class SoundEmitter;

    class FIFE_API SoundManager : public DynamicSingleton<SoundManager>
    {
        public:
            SoundManager();

            ~SoundManager();

            SoundManager(SoundManager const &)            = delete;
            SoundManager& operator=(SoundManager const &) = delete;

            /** Initializes the audio system
             */
            void init();

            /** Returns true if audio module is active
             */
            bool isActive() const;

            /** Returns an openAL context
             */
            ALCcontext* getContext() const;

            /** Sets the Master Volume
             *
             * @param vol The volume value. 0=silence ... 1.0=normal loudness.
             */
            void setVolume(float vol);

            /** Return the Master Volume
             */
            float getVolume() const;

            /** Mute
             */
            void mute();

            /** Unmutes to volume before mute() was called.
             */
            void unmute();

            /** Plays all SoundEmitters.
             */
            void play();

            /** Pauses all SoundEmitters.
             */
            void pause();

            /** Stops all SoundEmitters.
             */
            void stop();

            /** Rewinds all SoundEmitters.
             */
            void rewind();

            /** Sets the distance model.
             */
            void setDistanceModel(SoundDistanceModelType model);

            /** Return the distance mode.
             */
            SoundDistanceModelType getDistanceModel() const;

            /** Sets the position of the listener (alter ego).
             */
            void setListenerPosition(AudioSpaceCoordinate const & position) const;

            /** Return the position of the listener (alter ego).
             */
            AudioSpaceCoordinate getListenerPosition() const;

            /** Sets the orientation of the listener (alter ego).
             */
            void setListenerOrientation(AudioSpaceCoordinate const & orientation) const;

            /** Return the orientation of the listener (alter ego).
             */
            AudioSpaceCoordinate getListenerOrientation() const;

            /** Sets the velocity of the listener (alter ego).
             */
            void setListenerVelocity(AudioSpaceCoordinate const & velocity) const;

            /** Return the velocity of the listener (alter ego).
             */
            AudioSpaceCoordinate getListenerVelocity() const;

            /** Sets factor for doppler effect.
             */
            void setDopplerFactor(float factor) const;

            /** Return factor for doppler effect.
             */
            float getDopplerFactor() const;

            /** Sets the maximal listener distance.
             *  If it is larger the emitter turns off, or on if it is smaller.
             */
            void setListenerMaxDistance(float distance);

            /** Return the maximal listener distance.
             */
            float getListenerMaxDistance() const;

            /** Called once a frame and updates the sound objects.
             */
            void update();

            /** Returns a pointer to an emitter-instance given by emitterId
             *
             * @param emitterId The id of the Emitter
             *
             */
            SoundEmitter* getEmitter(uint32_t emitterId) const;

            /** Returns a pointer to an allocated emitter-instance
             */
            SoundEmitter* createEmitter();

            /** Returns a pointer to an allocated emitter-instance
             *
             * @param name The name of the SoundClip.
             */
            SoundEmitter* createEmitter(std::string const & name);

            /** Release an emitter-instance given by emitter-id
             *
             * @param emitterId The id of the Emitter.
             */
            void releaseEmitter(uint32_t emitterId);

            /** Release given emitter
             *
             * @param emitter The emitter-instance to destroy.
             */
            void deleteEmitter(SoundEmitter* emitter);

            /** Release the source handle
             *
             * @param emitter The emitter-instance.
             */
            void releaseSource(SoundEmitter* emitter);

            /** Creates or returns the mix bus with this name.
             *
             * @throws InvalidArgument if name is empty.
             */
            AudioBus* createBus(std::string const & name);

            /** Returns the mix bus with this name, or nullptr.
             */
            AudioBus* getBus(std::string const & name) const;

            /** Removes a mix bus. Emitters of its group return to gain 1. */
            void removeBus(std::string const & name);

            /** Starts all given emitters in one mixer cycle.
             *
             * Inactive emitters get a free source first when one is available.
             */
            void playSynchronized(std::vector<SoundEmitter*> const & emitters);

            /** Starts all emitters of a group in one mixer cycle. */
            void playGroupSynchronized(std::string const & group);

            /** Queues a sound for playback in a group.
             *
             * The highest-priority queued sound of a group starts when the group is idle.
             * Returns 0 when audio is inactive.
             *
             * @param clip Sound to play.
             * @param group Queue channel name.
             * @param priority Higher values play first; equal priorities keep FIFO order.
             * @param interrupt Stop the current sound and clear pending sounds of the group first.
             * @return Queue id, or 0 if the sound is not queued.
             */
            uint32_t queueSound(
                SoundClipPtr const & clip, std::string const & group, int priority = 0, bool interrupt = false);

            /** Cancels a queued sound.
             *
             * If the id is currently playing, it is stopped and the next pending sound starts.
             *
             * @return True if the id was found.
             */
            bool cancelQueuedSound(uint32_t id);

            /** Removes pending sounds of a group. The current sound keeps playing.
             *
             * @return Number of removed pending sounds.
             */
            size_t clearQueuedSounds(std::string const & group);

            /** Returns the number of pending sounds in a group.
             */
            size_t getQueuedSoundCount(std::string const & group) const;

            /** Returns the currently playing queue id of a group, or 0.
             */
            uint32_t getCurrentQueuedSound(std::string const & group) const;

            /** Attenuates targetGroup while sourceGroup is playing.
             *
             * @param targetGroup Group to attenuate.
             * @param sourceGroup Group whose playback triggers the ducking.
             * @param amountDb Attenuation in dB (must not be positive).
             * @param attackSeconds Time to reach the attenuation.
             * @param releaseSeconds Time to return to 0 dB.
             */
            void duck(
                std::string const & targetGroup,
                std::string const & sourceGroup,
                float amountDb,
                float attackSeconds  = 0.1F,
                float releaseSeconds = 1.0F);

            /** Removes a ducking rule. */
            void removeDuck(std::string const & targetGroup, std::string const & sourceGroup);

            /** Removes all ducking rules. */
            void clearDucks();

            /** Returns the current ducking gain in dB for a target group. */
            float getDuckGainDb(std::string const & targetGroup) const;

            /** Creates SoundEffect of the specific type.
             * @param type See SoundEffectType
             */
            SoundEffect* createSoundEffect(SoundEffectType type);

            /** Creates EaxReverb SoundEffect and loads the specific preset type.
             * @param type See SoundEffectPreset
             */
            SoundEffect* createSoundEffectPreset(SoundEffectPreset type);

            /** Deletes given SoundEffect.
             * Deactivates for SoundEmitters are automatically done.
             */
            void deleteSoundEffect(SoundEffect* effect);

            /** Enables given SoundEffect.
             */
            void enableSoundEffect(SoundEffect* effect);

            /** Disables given SoundEffect.
             */
            void disableSoundEffect(SoundEffect* effect);

            /** Adds given SoundEmitter to the specific SoundEffect.
             * Note: A SoundEmitter can only have a limited number of effects, usually 4.
             */
            void addEmitterToSoundEffect(SoundEffect* effect, SoundEmitter* emitter);

            /** Removes given SoundEmitter from the specific SoundEffect.
             */
            void removeEmitterFromSoundEffect(SoundEffect* effect, SoundEmitter* emitter);

            /** Adds given SoundFilter to the SoundEffect.
             * Note: A SoundEffect can only have one SoundFilter.
             */
            void addSoundFilterToSoundEffect(SoundEffect* effect, SoundFilter* filter);

            /** Removes given SoundFilter from the SoundEffect.
             */
            void removeSoundFilterFromSoundEffect(SoundEffect* effect, SoundFilter* filter);

            /** Internal function to do the OpenAL calls to activate the SoundEffect for the SoundEmitter.
             */
            void activateEffect(SoundEffect* effect, SoundEmitter* emitter);

            /** Internal function to do the OpenAL calls to deactivate the SoundEffect for the SoundEmitter.
             */
            void deactivateEffect(SoundEffect const * effect, SoundEmitter* emitter);

            /** Creates SoundFilter of the specific type.
             * @param type See SoundFilterType
             */
            SoundFilter* createSoundFilter(SoundFilterType type);

            /** Deletes given SoundFilter.
             * Deactivates for SoundEmitters and Effects are automatically done.
             */
            void deleteSoundFilter(SoundFilter* filter);

            /** Enables given direct SoundFilter. Only SoundFilters for SoundEmitters are meant.
             */
            void enableDirectSoundFilter(SoundFilter* filter);

            /** Disables given SoundFilter. Only SoundFilters for SoundEmitters are meant.
             */
            void disableDirectSoundFilter(SoundFilter* filter);

            /** Adds given SoundEmitter to the specific direct SoundFilter
             * Note: A SoundEmitter can only have one direct filter.
             */
            void addEmitterToDirectSoundFilter(SoundFilter* filter, SoundEmitter* emitter);

            /** Removes given SoundEmitter from the specific direct SoundFilter.
             */
            void removeEmitterFromDirectSoundFilter(SoundFilter* filter, SoundEmitter* emitter);

            /** Internal function to do the OpenAL calls to activate the SoundFilter for the SoundEmitter.
             */
            void activateFilter(SoundFilter const * filter, SoundEmitter const * emitter);

            /** Internal function to do the OpenAL calls to deactivate the SoundFilter for the SoundEmitter.
             */
            void deactivateFilter(SoundFilter const * filter, SoundEmitter const * emitter);

            /** Adds the emitter to group.
             *  Called from the emitter after a setGroup() call.
             *
             * @param emitter The emitter-instance.
             */
            void addToGroup(SoundEmitter* emitter);

            /** Removes the emitter from group.
             *  Called from the emitter if new group is different as the old.
             *
             * @param emitter The emitter-instance.
             */
            void removeFromGroup(SoundEmitter* emitter);

            /** Remove group and resets the group for the affected emitters.
             *
             * @param group The group name.
             */
            void removeGroup(std::string const & group);

            /** Remove all groups and resets the group of affected emitters.
             */
            void removeAllGroups();

            /** Plays all emitters of the group.
             *
             * @param group The group name.
             */
            void play(std::string const & group);

            /** Pauses all emitters of the group.
             *
             * @param group The group name.
             */
            void pause(std::string const & group);

            /** Stops all emitters of the group.
             *
             * @param group The group name.
             */
            void stop(std::string const & group);

            /** Rewinds all emitters of the group.
             *
             * @param group The group name.
             */
            void rewind(std::string const & group);

            /** Sets gain for all emitters of the group.
             *
             * Legacy setter: it overwrites each emitter's base gain and composes
             * with a bus/duck multiplier. Prefer the AudioBus of the group.
             *
             * @param group The group name.
             * @param gain The gain value.
             */
            void setGain(std::string const & group, float gain);

            /** Sets max gain for all emitters of the group.
             *
             * @param group The group name.
             * @param gain The max gain value.
             */
            void setMaxGain(std::string const & group, float gain);

            /** Sets min gain for all emitters of the group.
             *
             * @param group The group name.
             * @param gain The min gain value.
             */
            void setMinGain(std::string const & group, float gain);

        private:
            using EmitterGroups         = std::map<std::string, std::vector<SoundEmitter*>>;
            using EmitterGroupsIterator = EmitterGroups::iterator;
            /** Sets the source handle
             *
             * @param emitter The Emitter pointer.
             */
            void setEmitterSource(SoundEmitter* emitter);

            /** Gives the emitter a source, stealing one from a lower-priority
             *  emitter when none is free.
             *
             * @return True if the emitter now has a source.
             */
            bool acquireSource(SoundEmitter* emitter);

            //! emitter-vector, holds all emitters
            std::vector<std::unique_ptr<SoundEmitter>> m_emitterVec;
            //! ids of emitters waiting for destruction after the current update
            std::vector<uint32_t> m_pendingReleaseIds;
            //! OpenAL context
            ALCcontext* m_context;
            //! OpenAL device
            ALCdevice* m_device;
            //! whether the listener is muted
            bool m_muted;
            //! volume to support setVolume-calls before initialization
            float m_volume;
            //! distance that removes a active Emitter
            float m_maxDistance;
            //! Selected distance model
            SoundDistanceModelType m_distanceModel;
            //! State of the SoundManager
            SoundManagerState m_state;

            //! Holds handles for sources
            ALuint m_sources[MAX_SOURCES];
            //! Maximal created sources, can be different to MAX_SOURCES
            uint16_t m_createdSources;
            //! Holds free handles for sources
            std::queue<ALuint> m_freeSources;
            //! Map that holds active Emitters together with the used source handle
            std::map<SoundEmitter*, ALuint> m_activeEmitters;

            std::unique_ptr<SoundEffectManager> m_effectManager;

            //! A map that holds the groups together with the appended emitters.
            EmitterGroups m_groups;

            //! Playback state of one queue channel.
            struct QueueChannel
            {
                    SoundQueue queue;
                    SoundEmitter* emitter{nullptr};
                    uint32_t currentId{0};
            };

            //! Starts the highest-priority pending sound of a channel.
            void startNextQueued(QueueChannel& channel);

            //! Advances channels whose current sound has finished.
            void updateQueueChannels();

            //! Destroys emitters whose release was requested.
            void processPendingReleases();

            //! Queue channels by group name.
            std::map<std::string, QueueChannel> m_queueChannels;

            //! Next queue id, unique across all channels.
            uint32_t m_nextQueueId{1};

            //! True when the group has an emitter that is currently playing.
            bool isGroupPlaying(std::string const & group) const;

            //! Ducking rules and their current gains.
            DuckMixer m_duckMixer;

            //! Mix buses by group name.
            std::map<std::string, std::unique_ptr<AudioBus>> m_buses;

            //! Timestamp of the previous update, for ducking attack/release.
            uint64_t m_lastUpdateTimestamp{0};

            //! Whether m_lastUpdateTimestamp holds a real timestamp (0 is valid).
            bool m_hasUpdateTimestamp{false};
    };
} // namespace FIFE
#endif
