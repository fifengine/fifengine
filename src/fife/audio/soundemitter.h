// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_SOUNDEMITTER_H_
#define FIFE_SOUNDEMITTER_H_

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstdint>
#include <string>
#include <vector>
// 3rd party library includes

// FIFE includes
#include "model/metamodel/modelcoords.h"
#include "soundclip.h"

namespace FIFE
{

    /** State of the audio file
     */
    enum SoundStateType : uint8_t
    {
        SD_UNKNOWN_STATE,
        SD_INITIAL_STATE,
        SD_PLAYING_STATE,
        SD_PAUSED_STATE,
        SD_STOPPED_STATE
    };

    /** Listener interface for SoundEmitter.
     */
    class FIFE_API SoundEmitterListener
    {
        public:
            virtual ~SoundEmitterListener() = default;

            /** Called when a sound finished playing. Or stop() was called.
             * @param emitterId The id of emitter.
             * @param soundClipId The id of sound clip aka ResourceHandle.
             */
            virtual void onSoundFinished(uint32_t emitterId, uint32_t soundClipId) = 0;
    };

    class SoundEffect;
    class SoundFilter;
    class SoundManager;

    /** The class for playing audio files
     */
    class FIFE_API SoundEmitter
    {
        public:
            SoundEmitter(SoundManager* manager, uint32_t uid);
            ~SoundEmitter();

            /** Sets openAl-source.
             */
            void setSource(ALuint source);

            /** Return openAl-source.
             */
            ALuint getSource() const;

            /** Return if the Emitter is active / have an openAl-source.
             */
            bool isActive() const;

            /** Called once a frame from the SoundManager.
             */
            void update();

            /** Returns the emitter-id
             */
            uint32_t getId() const;

            /** Sets Positioning-Type
             * Default is false
             *
             * @param relative If set to true, the emitters position will be interpreted relative to the listener object
             *
             */
            void setRelativePositioning(bool relative);

            /** Return Positioning-Type
             */
            bool isRelativePositioning() const;

            /** Sets the distance under which the volume for the SoundEmitter would normally drop by half (before
             *  being influenced by rolloff factor or max distance. Default 1.0
             */
            void setReferenceDistance(float distance);

            /** Return the reference distance.
             */
            float getReferenceDistance() const;

            /** Sets the max distance used with the Inverse Clamped Distance Model to set the distance where
             *  there will no longer be any attenuation of the source.
             */
            void setMaxDistance(float distance);

            /** Return the max distance.
             */
            float getMaxDistance() const;

            /** Sets the AL_ROLEOFF_FACTOR. Rolloff factor judges the strength of attenuation over distance.
             *
             * @param rolloff Rolloff factor. You'll need to do a lot of testing to find a value which suits your needs.
             * Default 1.0
             */
            void setRolloff(float rolloff);

            /** Return the AL_ROLEOFF_FACTOR. Rolloff factor judges the strength of attenuation over distance.
             */
            float getRolloff() const;

            /** Sets the sound clip to be used by this emitter.
             * @param soundClip SoundClipPtr of the sound to be used.
             */
            void setSoundClip(SoundClipPtr const & soundClip);

            /** Get the current sound clip used by this emitter.
             *  @return A SoundClipPtr of the sound clip.
             */
            SoundClipPtr getSoundClip();

            /** Sets the sound clip to be used by this emitter.
             * @param name The name of the sound to be used.
             */
            void setSoundClip(std::string const & name);

            /** Reset the emitter, free all internal buffers
             *
             * @param defaultall If set to true, emitter position, velocity, gain and type will be set to the default
             * values
             */
            void reset(bool defaultall = false);

            /** Releases the emitter
             */
            void release();

            /** Sets the playing mode
             */
            void setLooping(bool loop);

            /** Return playing mode
             */
            bool isLooping() const;

            /** Sets the voice priority. When all OpenAL sources are in use, an
             *  emitter may only take the source of a lower-priority emitter.
             *
             * @param priority Higher values are more important. Default 0.
             */
            void setPriority(int priority);

            /** Returns the voice priority.
             */
            int getPriority() const;

            /** Plays the associated audio file.
             */
            void play();

            /** Plays the associated audio file with fade in and / or out.
             */
            void play(float inTime, float outTime);

            /** Stops playing the audio file and rewinds to the beginning.
             */
            void stop();

            /** Stops playing the audio file after time with fade out.
             */
            void stop(float time);

            /** Pauses playing the audio file.
             */
            void pause();

            /** Rewinds the associated audio file.
             */
            void rewind();

            /** Sets the gain of the emitter
             *
             * @param gain The gain value. 0=silence ... 1.0=normal loudness.
             */
            void setGain(float gain);

            /** Returns the gain of the emitter
             *
             * @return The gain value. 0=silence ... 1.0=normal loudness.
             */
            float getGain() const;

            /** Sets a multiplier applied on top of the base gain, e.g. for bus ducking.
             *
             * @param multiplier The multiplier. Negative values are clamped to 0.
             */
            void setGainMultiplier(float multiplier);

            /** Returns the multiplier applied on top of the base gain.
             */
            float getGainMultiplier() const;

            /** Returns base gain x gain multiplier.
             */
            float getEffectiveGain() const;

            /** Sets the max. gain of the emitter
             *
             * @param gain The gain value. 0=silence ... 1.0=normal loudness.
             */
            void setMaxGain(float gain);

            /** Returns the max. gain of the emitter
             *
             * @return The gain value. 0=silence ... 1.0=normal loudness.
             */
            float getMaxGain() const;

            /** Sets the min. gain of the emitter
             *
             * @param gain The gain value. 0=silence ... 1.0=normal loudness.
             */
            void setMinGain(float gain);

            /** Returns the min. gain of the emitter
             *
             * @return The gain value. 0=silence ... 1.0=normal loudness.
             */
            float getMinGain() const;

            /** Tests if the audio data is stereo data or mono.
             *
             * @return Returns true if the audio data is stereo, false if mono.
             */
            bool isStereo();

            /** Returns the bit resolution
             */
            int16_t getBitResolution();

            /** Returns the sample rate
             */
            uint64_t getSampleRate();

            /** Returns the length of the decoded length in bytes
             */
            uint64_t getDecodedLength();

            /** Returns the duration of the sound clip in milliseconds
             */
            uint64_t getDuration();

            /** Returns timestamp of the last play start in milliseconds as 64-bit value.
             */
            uint64_t getPlayTimestamp64() const;

            /** Returns true if clip is finished.
             */
            bool isFinished();

            /** Sets the cursor position in the audio file
             */
            void setCursor(SoundPositionType type, float value);

            /** Returns the cursor position in the audio file
             */
            float getCursor(SoundPositionType type);

            /** Sets the position of the SoundEmitter in the virtual audio space.
             */
            void setPosition(AudioSpaceCoordinate const & position);

            /** Return the position of the SoundEmitter in the virtual audio space.
             */
            AudioSpaceCoordinate const & getPosition() const;

            /** Return if it is a positional SoundEmitter.
             */
            bool isPosition() const;

            /** Sets the direction of the SoundEmitter in the virtual audio space.
             */
            void setDirection(AudioSpaceCoordinate const & direction);

            /** Return the direction of the SoundEmitter in the virtual audio space.
             */
            AudioSpaceCoordinate const & getDirection() const;

            /** Sets pitch multiplier. Can only be positiv.
             */
            void setPitch(float pitch);

            /** Return pitch multiplier. Can only be positiv.
             */
            float getPitch() const;

            /** Sets the velocity of the SoundEmitter in the virtual audio space.
             */
            void setVelocity(AudioSpaceCoordinate const & velocity);

            /** Return the velocity of the SoundEmitter in the virtual audio space.
             */
            AudioSpaceCoordinate const & getVelocity() const;

            /** Sets inner angle of the sound cone, in degrees. Default 360
             */
            void setConeInnerAngle(float inner);

            /** Return inner angle of the sound cone, in degrees.
             */
            float getConeInnerAngle() const;

            /** Sets outer angle of the sound cone, in degrees. Default 360
             */
            void setConeOuterAngle(float outer);

            /** Return outer angle of the sound cone, in degrees.
             */
            float getConeOuterAngle() const;

            /** Sets the gain when outside the oriented cone.
             */
            void setConeOuterGain(float gain);

            /** Return the gain when outside the oriented cone.
             */
            float getConeOuterGain() const;

            /** Returns the state of the audio file
             */
            SoundStateType getState() const;

            /** Sets the group name. Adds the emitter automatically to the group.
             */
            void setGroup(std::string const & group);

            /** Return the group name.
             */
            std::string const & getGroup();

            /** Adds effect. Used from SoundEffectManager.
             */
            void addEffect(SoundEffect* effect);

            /** Removes effect. Used from SoundEffectManager.
             */
            void removeEffect(SoundEffect* effect);

            /** Return the number of effects. Used from SoundEffectManager.
             */
            uint8_t getEffectCount();

            /** Return the number of the given effect. Used from SoundEffectManager.
             */
            uint8_t getEffectNumber(SoundEffect const * effect);

            /** Sets the direct filter. Used from SoundEffectManager.
             */
            void setDirectFilter(SoundFilter* filter);

            /** Return the direct filter. Used from SoundEffectManager.
             */
            SoundFilter* getDirectFilter();

            /** Activates effects if the Emitter got the openAL-source.
             */
            void activateEffects();

            /** Deactivates effects if the Emitter loses the openAL-source.
             */
            void deactivateEffects();

            /** Sets the time difference between play and the first check if it's playable.
             */
            void setCheckDifference();

            /** Adds new SoundEmitter listener
             * @param listener to add
             */
            void addListener(SoundEmitterListener* listener);

            /** Removes associated SoundEmitter listener
             * @param listener to remove
             */
            void removeListener(SoundEmitterListener const * listener);

        private:
            /** Internal function to attach a SoundClip to the source
             */
            void attachSoundClip();

            /** Internal function to detach a SoundClip from the source
             */
            void detachSoundClip();

            /** Updates OpenAL with collected data.
             */
            void syncData();

            /** Updates fade in and out.
             */
            void checkFade();

            /** Resets collected data to defaults.
             */
            void resetInternData();

            /** Calls the Listeners if a sound finished
             */
            void callOnSoundFinished();

            //! Access to the SoundManager
            SoundManager* m_manager;
            //! The openAL-source
            ALuint m_source;
            //! Applied direct sound filter
            SoundFilter* m_directFilter;
            //! The attached sound clip
            SoundClipPtr m_soundClip;
            //! Id of the attached sound clip
            uint32_t m_soundClipId;
            //! The id of the stream
            uint32_t m_streamId;
            //! True while m_streamId owns streaming buffers
            bool m_streamStarted;
            //! The emitter-id
            uint32_t m_emitterId;

            //! buffers OpenAL data
            struct FIFE_API internData
            {
                    float volume{1.0F};
                    float gainMultiplier{1.0F};
                    float maxVolume{1.0F};
                    float minVolume{0.0F};
                    float refDistance{1.0F};
                    float maxDistance{1000000.0F};
                    float rolloff{1.0F};
                    float pitch{1.0F};
                    float coneInnerAngle{360.0F};
                    float coneOuterAngle{360.0F};
                    float coneOuterGain{0.0F};
                    AudioSpaceCoordinate position{};
                    AudioSpaceCoordinate direction{};
                    AudioSpaceCoordinate velocity{};
                    uint64_t playTimestamp{0};
                    SoundStateType soundState{SD_UNKNOWN_STATE};
                    bool loop{false};
                    bool relative{false};
            } m_internData;

            //! the group name
            std::string m_group;
            //! saves sample offset for played stream parts
            float m_samplesOffset;
            //! is active
            bool m_active;

            //! A linear fade ramp applied on top of the base gain.
            struct FadeEnvelope
            {
                    bool active{false};
                    //! Stop the emitter when the ramp ends.
                    bool stopOnEnd{false};
                    uint64_t startTimestamp{0};
                    uint64_t endTimestamp{0};
                    float startGain{1.0F};
                    float endGain{1.0F};
            };

            //! Returns the envelope's multiplier at the given timestamp.
            static float envelopeGain(FadeEnvelope const & envelope, uint64_t timestamp);

            //! Recomputes m_fadeGain from both envelopes and applies it to the source.
            void updateFadeGain(uint64_t timestamp);

            //! fade-in ramp (silence to base gain)
            FadeEnvelope m_fadeIn;
            //! fade-out ramp (current gain to silence, then stop)
            FadeEnvelope m_fadeOut;
            //! combined fade multiplier
            float m_fadeGain;
            //! time when the emitter was paused, for shifting fade envelopes
            uint64_t m_pauseTimestamp;

            //! time difference between play and first check
            uint64_t m_playCheckDifference;
            //! voice priority for source stealing
            int m_priority;
            //! holds pointer to applied SoundEffects
            std::vector<SoundEffect*> m_effects;
            //! listeners for sound related events
            std::vector<SoundEmitterListener*> m_listeners;
    };
} // namespace FIFE

#endif
