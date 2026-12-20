// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "soundemitter.h"

// Standard C++ library includes
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

// Platform specific includes

// 3rd party library includes

// FIFE includes
#include "soundclipmanager.h"
#include "soundmanager.h"
#include "util/base/exception.h"
#include "util/log/logger.h"
#include "util/time/sdltimecompat.h"
#include "util/time/timemanager.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_AUDIO);
            return log;
        }
    } // namespace

    namespace
    {
        [[nodiscard]] ALsizei toOpenALSize(uint32_t const value)
        {
            assert(value <= static_cast<uint32_t>(std::numeric_limits<ALsizei>::max()));
            return static_cast<ALsizei>(value);
        }

        [[nodiscard]] uint32_t toTimestampMillis(uint64_t const value)
        {
            assert(value <= static_cast<uint64_t>(std::numeric_limits<uint32_t>::max()));
            return static_cast<uint32_t>(value);
        }

        [[nodiscard]] uint32_t toResourceHandle(std::size_t const value)
        {
            assert(value <= static_cast<std::size_t>(std::numeric_limits<uint32_t>::max()));
            return static_cast<uint32_t>(value);
        }

        [[nodiscard]] uint64_t toTimestampMillis64(float const value)
        {
            if (!std::isfinite(value) || value <= 0.0F) {
                return 0;
            }

            double const millis = static_cast<double>(value) * 1000.0;
            if (millis >= static_cast<double>(std::numeric_limits<uint64_t>::max())) {
                return std::numeric_limits<uint64_t>::max();
            }

            return static_cast<uint64_t>(millis);
        }

        [[nodiscard]] uint64_t addSaturating(uint64_t const lhs, uint64_t const rhs)
        {
            uint64_t const maxValue = std::numeric_limits<uint64_t>::max();
            if (rhs > maxValue - lhs) {
                return maxValue;
            }
            return lhs + rhs;
        }

        [[nodiscard]] uint64_t subtractClamped(uint64_t const lhs, uint64_t const rhs)
        {
            return (rhs > lhs) ? 0 : (lhs - rhs);
        }

        [[nodiscard]] float sampleFrameBytes(SoundEmitter* emitter)
        {
            return (static_cast<float>(emitter->getBitResolution()) / 8.0F) * (emitter->isStereo() ? 2.0F : 1.0F);
        }
    } // namespace

    SoundEmitter::SoundEmitter(SoundManager* manager, uint32_t uid) :
        m_manager(manager),
        m_source(0),
        m_directFilter(nullptr),

        m_soundClipId(0),
        m_streamId(0),
        m_streamStarted(false),
        m_emitterId(uid),

        m_samplesOffset(0),
        m_active(false),
        m_fadeGain(1.0F),
        m_pauseTimestamp(0),
        m_playCheckDifference(0),
        m_priority(0)
    {
        resetInternData();

        if (!m_manager->isActive()) {
            return;
        }
    }

    SoundEmitter::~SoundEmitter()
    {
        if (!m_manager->isActive()) {
            return;
        }

        reset();
    }

    void SoundEmitter::setSource(ALuint source)
    {
        if ((source == 0U) && (m_source != 0U)) {
            alSourceStop(m_source);

            // Release all buffers
            alSourcei(m_source, AL_BUFFER, AL_NONE);
            alGetError();

            deactivateEffects();
        }
        m_source = source;
        if (m_source > 0) {
            m_active = true;
            activateEffects();
            syncData();
        } else {
            m_active = false;
        }
    }

    ALuint SoundEmitter::getSource() const
    {
        return m_source;
    }

    bool SoundEmitter::isActive() const
    {
        return m_active;
    }

    void SoundEmitter::update()
    {
        if (!m_soundClip || m_internData.soundState == SD_STOPPED_STATE) {
            return;
        }
        if (m_fadeIn.active || m_fadeOut.active) {
            checkFade();
        }
        // non streaming
        if (!m_soundClip->isStream()) {
            if (getState() == SD_STOPPED_STATE) {
                stop();
            }
            return;
        }

        ALint procs   = 0;
        ALint bufs    = 0;
        ALuint buffer = 0;
        alGetSourcei(m_source, AL_BUFFERS_PROCESSED, &procs);

        while ((procs--) != 0) {
            // needed for correct cursor position
            float samplesOffset = 0.0F;
            float newOffset     = 0.0F;
            alGetSourcef(m_source, AL_SAMPLE_OFFSET, &samplesOffset);

            alSourceUnqueueBuffers(m_source, 1, &buffer);

            alGetSourcef(m_source, AL_SAMPLE_OFFSET, &newOffset);
            m_samplesOffset += (samplesOffset - newOffset);

            if (m_soundClip->getStream(m_streamId, buffer)) {
                // EOF!
                if (m_internData.loop) {
                    // play again from the beginning
                    m_soundClip->setStreamPos(m_streamId, SD_BYTE_POS, 0);
                    m_soundClip->getStream(m_streamId, buffer);
                } else {
                    // check if the playback has been finished
                    alGetSourcei(m_source, AL_BUFFERS_QUEUED, &bufs);
                    if (bufs == 0) {
                        stop();
                    }
                    continue;
                }
            }
            alSourceQueueBuffers(m_source, 1, &buffer);
        }

        CHECK_OPENAL_LOG(_log(), LogManager::LEVEL_ERROR, "error while streaming")
    }

    uint32_t SoundEmitter::getId() const
    {
        return m_emitterId;
    }

    void SoundEmitter::setRelativePositioning(bool relative)
    {
        if (isActive()) {
            alSourcei(m_source, AL_SOURCE_RELATIVE, relative ? AL_TRUE : AL_FALSE);
        }
        m_internData.relative = relative;
    }

    bool SoundEmitter::isRelativePositioning() const
    {
        return m_internData.relative;
    }

    void SoundEmitter::setDirection(AudioSpaceCoordinate const & direction)
    {
        if (isActive()) {
            std::array<ALfloat, 3> const vec{
                static_cast<ALfloat>(direction.x),
                static_cast<ALfloat>(direction.y),
                static_cast<ALfloat>(direction.z)};
            alSourcefv(m_source, AL_DIRECTION, vec.data());
        }
        m_internData.direction = direction;
    }

    AudioSpaceCoordinate const & SoundEmitter::getDirection() const
    {
        return m_internData.direction;
    }

    void SoundEmitter::setPitch(float pitch)
    {
        if (pitch > 0.0F) {
            if (isActive()) {
                alSourcef(m_source, AL_PITCH, pitch);
            }
            m_internData.pitch = pitch;
        }
    }

    float SoundEmitter::getPitch() const
    {
        return m_internData.pitch;
    }

    void SoundEmitter::setRolloff(float rolloff)
    {
        if (isActive()) {
            alSourcef(m_source, AL_ROLLOFF_FACTOR, rolloff);
        }
        m_internData.rolloff = rolloff;
    }

    float SoundEmitter::getRolloff() const
    {
        return m_internData.rolloff;
    }

    void SoundEmitter::reset(bool defaultall)
    {
        // remove effects and filter
        if (m_directFilter != nullptr) {
            // Unregister, not only deactivate: the filter keeps emitter pointers.
            m_manager->removeEmitterFromDirectSoundFilter(m_directFilter, this);
            m_directFilter = nullptr;
        }
        std::vector<SoundEffect*> const effects = m_effects;
        for (auto const & effect : effects) {
            if (effect != nullptr) {
                m_manager->removeEmitterFromSoundEffect(effect, this);
            }
        }
        // release buffer and source handle
        if (isActive()) {
            alSourceStop(m_source);
            alSourcei(m_source, AL_BUFFER, AL_NONE);
            alGetError();
            m_manager->releaseSource(this);
        }
        // reset clip
        if (m_soundClip) {
            if (m_streamStarted) {
                m_soundClip->quitStreaming(m_streamId);
                m_streamStarted = false;
            }
            m_streamId    = 0;
            m_soundClipId = 0;
            // release the soundClip
            // SoundClipManager::instance()->free(m_soundClipId);
            m_soundClip.reset();
        }

        // default source properties
        if (defaultall) {
            resetInternData();
            if (isActive()) {
                syncData();
            }
        }

        if (!m_group.empty()) {
            m_manager->removeFromGroup(this);
            m_group = "";
        }
        m_samplesOffset             = 0;
        m_fadeIn                    = FadeEnvelope{};
        m_fadeOut                   = FadeEnvelope{};
        m_fadeGain                  = 1.0F;
        m_pauseTimestamp            = 0;
        m_internData.gainMultiplier = 1.0F;
    }

    void SoundEmitter::release()
    {
        m_manager->releaseEmitter(m_emitterId);
    }

    void SoundEmitter::setSoundClip(SoundClipPtr const & soundClip)
    {
        // equal clip
        if (m_soundClipId == soundClip->getHandle()) {
            return;
        }

        detachSoundClip();
        m_soundClipId = toResourceHandle(soundClip->getHandle());
        m_soundClip   = soundClip;

        attachSoundClip();
    }

    SoundClipPtr SoundEmitter::getSoundClip()
    {
        return m_soundClip;
    }

    void SoundEmitter::setSoundClip(std::string const & name)
    {
        SoundClipPtr const clip = SoundClipManager::instance()->get(name);
        setSoundClip(clip);
    }

    void SoundEmitter::attachSoundClip()
    {
        if (!m_soundClip || !isActive()) {
            return;
        }

        ALint queued = 0;
        alGetSourcei(m_source, AL_BUFFERS_QUEUED, &queued);

        if (!m_soundClip->isStream()) {
            // non-streaming
            if (queued == 0) {
                alSourceQueueBuffers(m_source, toOpenALSize(m_soundClip->countBuffers()), m_soundClip->getBuffers());
            }
            alSourcei(m_source, AL_LOOPING, m_internData.loop ? AL_TRUE : AL_FALSE);
        } else {
            // streaming: a stream needs an OpenAL source; starting one earlier
            // would leak it when the attach runs again from syncData().
            if (!m_streamStarted) {
                m_streamId      = m_soundClip->beginStreaming();
                m_streamStarted = true;
                m_soundClip->acquireStream(m_streamId);
            }
            if (queued == 0) {
                // queue initial buffers
                alSourceQueueBuffers(m_source, BUFFER_NUM, m_soundClip->getBuffers(m_streamId));
            }
            alSourcei(m_source, AL_LOOPING, AL_FALSE);
        }

        CHECK_OPENAL_LOG(_log(), LogManager::LEVEL_ERROR, "error attaching sound clip")
    }

    void SoundEmitter::detachSoundClip()
    {
        if (!m_soundClip) {
            return;
        }
        SoundStateType const state = getState();
        if (state == SD_PLAYING_STATE || state == SD_PAUSED_STATE) {
            stop();
        }
        if (isActive()) {
            // detach all buffers
            alSourcei(m_source, AL_BUFFER, AL_NONE);
            CHECK_OPENAL_LOG(_log(), LogManager::LEVEL_ERROR, "error detaching sound clip");
        }
        if (m_streamStarted) {
            m_soundClip->quitStreaming(m_streamId);
            m_streamStarted = false;
            m_streamId      = 0;
        }
        m_soundClipId = 0;
        m_soundClip.reset();
    }

    void SoundEmitter::setLooping(bool loop)
    {
        if (m_soundClip && isActive()) {
            if (!m_soundClip->isStream()) {
                alSourcei(m_source, AL_LOOPING, loop ? AL_TRUE : AL_FALSE);
            } else {
                alSourcei(m_source, AL_LOOPING, AL_FALSE);
            }
        }
        m_internData.loop = loop;
    }

    bool SoundEmitter::isLooping() const
    {
        return m_internData.loop;
    }

    void SoundEmitter::setPriority(int priority)
    {
        m_priority = priority;
    }

    int SoundEmitter::getPriority() const
    {
        return m_priority;
    }

    void SoundEmitter::play()
    {
        uint64_t const now = TimeManager::instance()->now64();
        if (m_internData.soundState == SD_PAUSED_STATE) {
            // Resume: fade envelopes continue where they stopped.
            uint64_t const pausedFor = (now > m_pauseTimestamp) ? now - m_pauseTimestamp : 0;
            if (m_fadeIn.active) {
                m_fadeIn.startTimestamp = addSaturating(m_fadeIn.startTimestamp, pausedFor);
                m_fadeIn.endTimestamp   = addSaturating(m_fadeIn.endTimestamp, pausedFor);
            }
            if (m_fadeOut.active) {
                m_fadeOut.startTimestamp = addSaturating(m_fadeOut.startTimestamp, pausedFor);
                m_fadeOut.endTimestamp   = addSaturating(m_fadeOut.endTimestamp, pausedFor);
            }
            m_pauseTimestamp = 0;
        } else {
            // A (re)start cancels a running fade or a scheduled fade-out stop.
            m_fadeIn   = FadeEnvelope{};
            m_fadeOut  = FadeEnvelope{};
            m_fadeGain = 1.0F;
        }

        if (m_soundClip && isActive()) {
            alSourcef(m_source, AL_GAIN, getEffectiveGain());
            alSourcePlay(m_source);
        }
        m_internData.playTimestamp = now;
        m_playCheckDifference      = 0;
        // resume
        if (m_internData.soundState == SD_PAUSED_STATE) {
            m_internData.playTimestamp =
                subtractClamped(m_internData.playTimestamp, toTimestampMillis64(getCursor(SD_TIME_POS)));
        }
        m_internData.soundState = SD_PLAYING_STATE;
    }

    void SoundEmitter::play(float inTime, float outTime)
    {
        play();

        uint64_t const timestamp = m_internData.playTimestamp;
        if (inTime > 0.0F) {
            m_fadeIn = FadeEnvelope{
                .active         = true,
                .stopOnEnd      = false,
                .startTimestamp = timestamp,
                .endTimestamp   = addSaturating(timestamp, toTimestampMillis64(inTime)),
                .startGain      = 0.0F,
                .endGain        = 1.0F};
        }
        if (outTime > 0.0F) {
            uint64_t const end =
                addSaturating(timestamp, SDLTimeCompat::fromLegacy32Ticks(toTimestampMillis(getDuration())));
            // The fade may already have started when outTime exceeds the clip duration.
            uint64_t const start = subtractClamped(end, toTimestampMillis64(outTime));
            m_fadeOut            = FadeEnvelope{
                .active         = true,
                .stopOnEnd      = true,
                .startTimestamp = start,
                .endTimestamp   = end,
                .startGain      = 1.0F,
                .endGain        = 0.0F};
        }
        updateFadeGain(timestamp);
    }

    void SoundEmitter::stop()
    {
        bool const wasStopped = (m_internData.soundState == SD_STOPPED_STATE);

        m_fadeIn   = FadeEnvelope{};
        m_fadeOut  = FadeEnvelope{};
        m_fadeGain = 1.0F;
        if (m_soundClip && isActive()) {
            alSourceStop(m_source);
            rewind();
        }
        m_internData.soundState    = SD_STOPPED_STATE;
        m_internData.playTimestamp = 0;
        // update() may call stop() again for a source that OpenAL reports as
        // stopped; listeners must only hear about the first stop.
        if (!wasStopped) {
            callOnSoundFinished();
        }
    }

    void SoundEmitter::stop(float time)
    {
        if (!(time > 0.0F) || (getState() != SD_PLAYING_STATE)) {
            stop();
            return;
        }
        uint64_t const timestamp = TimeManager::instance()->now64();
        float const current      = std::min(envelopeGain(m_fadeIn, timestamp), envelopeGain(m_fadeOut, timestamp));
        m_fadeOut                = FadeEnvelope{
            .active         = true,
            .stopOnEnd      = true,
            .startTimestamp = timestamp,
            .endTimestamp   = addSaturating(timestamp, toTimestampMillis64(time)),
            .startGain      = current,
            .endGain        = 0.0F};
        updateFadeGain(timestamp);
    }

    void SoundEmitter::pause()
    {
        if (m_soundClip && isActive()) {
            alSourcePause(m_source);
        }
        // Remember when the fade clock has to stop.
        if (m_internData.soundState != SD_PAUSED_STATE) {
            m_pauseTimestamp = TimeManager::instance()->now64();
        }
        m_internData.soundState = SD_PAUSED_STATE;
    }

    void SoundEmitter::rewind()
    {
        m_internData.playTimestamp = 0;
        m_samplesOffset            = 0;
        if (!isActive() || !m_soundClip) {
            return;
        }
        if (m_soundClip->isStream()) {
            setCursor(SD_BYTE_POS, 0);
        } else {
            alSourceRewind(m_source);
        }
    }

    void SoundEmitter::setGain(float gain)
    {
        m_internData.volume = gain;
        if (isActive()) {
            alSourcef(m_source, AL_GAIN, getEffectiveGain());
        }
    }

    float SoundEmitter::getGain() const
    {
        return m_internData.volume;
    }

    void SoundEmitter::setGainMultiplier(float multiplier)
    {
        m_internData.gainMultiplier = std::max(0.0F, multiplier);
        if (isActive()) {
            alSourcef(m_source, AL_GAIN, getEffectiveGain());
        }
    }

    float SoundEmitter::getGainMultiplier() const
    {
        return m_internData.gainMultiplier;
    }

    float SoundEmitter::getEffectiveGain() const
    {
        return m_internData.volume * m_internData.gainMultiplier * m_fadeGain;
    }

    void SoundEmitter::setMaxGain(float gain)
    {
        if (isActive()) {
            alSourcef(m_source, AL_MAX_GAIN, gain);
        }
        m_internData.maxVolume = gain;
    }

    float SoundEmitter::getMaxGain() const
    {
        return m_internData.maxVolume;
    }

    void SoundEmitter::setMinGain(float gain)
    {
        if (isActive()) {
            alSourcef(m_source, AL_MIN_GAIN, gain);
        }
        m_internData.minVolume = gain;
    }

    float SoundEmitter::getMinGain() const
    {
        return m_internData.minVolume;
    }

    bool SoundEmitter::isStereo()
    {
        if (m_soundClip) {
            return m_soundClip->getDecoder()->isStereo();
        }
        return false;
    }

    int16_t SoundEmitter::getBitResolution()
    {
        if (m_soundClip) {
            return m_soundClip->getDecoder()->getBitResolution();
        }
        return 0;
    }

    uint64_t SoundEmitter::getSampleRate()
    {
        if (m_soundClip) {
            return m_soundClip->getDecoder()->getSampleRate();
        }
        return 0;
    }

    uint64_t SoundEmitter::getDecodedLength()
    {
        if (m_soundClip) {
            return m_soundClip->getDecoder()->getDecodedLength();
        }
        return 0;
    }

    uint64_t SoundEmitter::getDuration()
    {
        if (m_soundClip) {
            // convert to milliseconds
            double const samplerate = static_cast<double>(getSampleRate()) / 1000.0;
            auto bitres             = static_cast<double>(getBitResolution());
            // convert to bits
            double const size   = static_cast<double>(getDecodedLength()) * 8.0;
            double const stereo = (isStereo() ? 2.0 : 1.0);
            double const time   = (size / (samplerate * bitres)) / stereo;

            return static_cast<uint64_t>(time);
        }
        return 0;
    }

    uint64_t SoundEmitter::getPlayTimestamp64() const
    {
        return m_internData.playTimestamp;
    }

    bool SoundEmitter::isFinished()
    {
        if (isLooping()) {
            return false;
        }
        if (isActive()) {
            return getState() == SD_STOPPED_STATE;
        }
        if (getState() == SD_STOPPED_STATE) {
            return true;
        }
        // roughly check, in the case the clip do not plays (is not active)
        return (m_internData.playTimestamp + m_playCheckDifference +
                SDLTimeCompat::fromLegacy32Ticks(toTimestampMillis(getDuration()))) <= TimeManager::instance()->now64();
    }

    void SoundEmitter::setCursor(SoundPositionType type, float value)
    {
        if (!m_soundClip || !isActive()) {
            return;
        }

        ALint state = 0;

        if (!m_soundClip->isStream()) {
            switch (type) {
            case SD_BYTE_POS:
                alSourcef(m_source, AL_BYTE_OFFSET, value);
                break;
            case SD_SAMPLE_POS:
                alSourcef(m_source, AL_SAMPLE_OFFSET, value);
                break;
            case SD_TIME_POS:
                alSourcef(m_source, AL_SEC_OFFSET, value);
                break;
            }

            CHECK_OPENAL_LOG(_log(), LogManager::LEVEL_ERROR, "error setting cursor position")
        } else {
            if (!m_streamStarted) {
                return;
            }
            switch (type) {
            case SD_BYTE_POS:
                m_samplesOffset = value / sampleFrameBytes(this);
                break;
            case SD_SAMPLE_POS:
                m_samplesOffset = value;
                break;
            case SD_TIME_POS:
                m_samplesOffset = value * static_cast<float>(getSampleRate());
                break;
            }
            alGetSourcei(m_source, AL_SOURCE_STATE, &state);
            if (state == AL_PLAYING || state == AL_PAUSED) {
                alSourceStop(m_source);
            }

            m_soundClip->setStreamPos(m_streamId, type, value);

            // detach all buffers
            alSourcei(m_source, AL_BUFFER, 0);

            // queue the buffers with new data
            m_soundClip->acquireStream(m_streamId);
            alSourceQueueBuffers(m_source, BUFFER_NUM, m_soundClip->getBuffers(m_streamId));

            if (state == AL_PLAYING) {
                alSourcePlay(m_source);
            }

            CHECK_OPENAL_LOG(_log(), LogManager::LEVEL_ERROR, "error setting stream cursor position")
        }
    }

    float SoundEmitter::getCursor(SoundPositionType type)
    {
        if (!m_soundClip || !isActive()) {
            return 0.0F;
        }

        ALfloat pos = 0.0F;

        switch (type) {
        case SD_BYTE_POS:
            alGetSourcef(m_source, AL_BYTE_OFFSET, &pos);
            break;
        case SD_SAMPLE_POS:
            alGetSourcef(m_source, AL_SAMPLE_OFFSET, &pos);
            break;
        case SD_TIME_POS:
            alGetSourcef(m_source, AL_SEC_OFFSET, &pos);
            break;
        }

        if (m_soundClip->isStream()) {
            switch (type) {
            case SD_BYTE_POS:
                pos += static_cast<ALfloat>(m_samplesOffset * sampleFrameBytes(this));
                break;
            case SD_SAMPLE_POS:
                pos += m_samplesOffset;
                break;
            case SD_TIME_POS:
                pos += static_cast<ALfloat>(m_samplesOffset / static_cast<float>(getSampleRate()));
                break;
            }
        }

        CHECK_OPENAL_LOG(_log(), LogManager::LEVEL_ERROR, "error getting cursor")

        return pos;
    }

    void SoundEmitter::setPosition(AudioSpaceCoordinate const & position)
    {
        if (isActive()) {
            alSource3f(
                m_source,
                AL_POSITION,
                static_cast<ALfloat>(position.x),
                static_cast<ALfloat>(position.y),
                static_cast<ALfloat>(position.z));
        }
        m_internData.position = position;
    }

    AudioSpaceCoordinate const & SoundEmitter::getPosition() const
    {
        return m_internData.position;
    }

    bool SoundEmitter::isPosition() const
    {
        double const zero = 0;
        return !(
            Mathd::Equal(zero, m_internData.position.x) && Mathd::Equal(zero, m_internData.position.y) &&
            Mathd::Equal(zero, m_internData.position.z));
    }

    void SoundEmitter::setReferenceDistance(float distance)
    {
        if (isActive()) {
            alSourcef(m_source, AL_REFERENCE_DISTANCE, distance);
        }
        m_internData.refDistance = distance;
    }

    float SoundEmitter::getReferenceDistance() const
    {
        return m_internData.refDistance;
    }

    void SoundEmitter::setMaxDistance(float distance)
    {
        if (isActive()) {
            alSourcef(m_source, AL_MAX_DISTANCE, distance);
        }
        m_internData.maxDistance = distance;
    }

    float SoundEmitter::getMaxDistance() const
    {
        return m_internData.maxDistance;
    }

    void SoundEmitter::setVelocity(AudioSpaceCoordinate const & velocity)
    {
        if (isActive()) {
            alSource3f(
                m_source,
                AL_VELOCITY,
                static_cast<ALfloat>(velocity.x),
                static_cast<ALfloat>(velocity.y),
                static_cast<ALfloat>(velocity.z));
        }
        m_internData.velocity = velocity;
    }

    AudioSpaceCoordinate const & SoundEmitter::getVelocity() const
    {
        return m_internData.velocity;
    }

    void SoundEmitter::setConeInnerAngle(float inner)
    {
        if (isActive()) {
            alSourcef(m_source, AL_CONE_INNER_ANGLE, inner);
        }
        m_internData.coneInnerAngle = inner;
    }

    float SoundEmitter::getConeInnerAngle() const
    {
        return m_internData.coneInnerAngle;
    }

    void SoundEmitter::setConeOuterAngle(float outer)
    {
        if (isActive()) {
            alSourcef(m_source, AL_CONE_OUTER_ANGLE, outer);
        }
        m_internData.coneOuterAngle = outer;
    }

    float SoundEmitter::getConeOuterAngle() const
    {
        return m_internData.coneOuterAngle;
    }

    void SoundEmitter::setConeOuterGain(float gain)
    {
        if (isActive()) {
            alSourcef(m_source, AL_CONE_OUTER_GAIN, gain);
        }
        m_internData.coneOuterGain = gain;
    }

    float SoundEmitter::getConeOuterGain() const
    {
        return m_internData.coneOuterGain;
    }

    SoundStateType SoundEmitter::getState() const
    {
        if (!isActive()) {
            return m_internData.soundState;
        }
        // stop() rewinds the source, which makes OpenAL report AL_INITIAL. The
        // emitter's own state stays authoritative until it is played again.
        if (m_internData.soundState == SD_STOPPED_STATE) {
            return SD_STOPPED_STATE;
        }
        ALint state = 0;
        alGetSourcei(m_source, AL_SOURCE_STATE, &state);
        switch (state) {
        case AL_INITIAL:
            return SD_INITIAL_STATE;
            break;
        case AL_PLAYING:
            return SD_PLAYING_STATE;
            break;
        case AL_PAUSED:
            return SD_PAUSED_STATE;
            break;
        case AL_STOPPED:
            return SD_STOPPED_STATE;
            break;
        default:
            return SD_UNKNOWN_STATE;
            break;
        }
    }

    void SoundEmitter::setGroup(std::string const & group)
    {
        if (group != m_group) {
            if (!m_group.empty()) {
                m_manager->removeFromGroup(this);
            }
            m_group = group;
            if (!m_group.empty()) {
                m_manager->addToGroup(this);
            }
        }
    }

    std::string const & SoundEmitter::getGroup()
    {
        return m_group;
    }

    void SoundEmitter::syncData()
    {
        setGain(m_internData.volume);
        setMaxGain(m_internData.maxVolume);
        setMinGain(m_internData.minVolume);
        setReferenceDistance(m_internData.refDistance);
        setMaxDistance(m_internData.maxDistance);
        setRolloff(m_internData.rolloff);
        setPitch(m_internData.pitch);
        setConeInnerAngle(m_internData.coneInnerAngle);
        setConeOuterAngle(m_internData.coneOuterAngle);
        setConeOuterGain(m_internData.coneOuterGain);
        setPosition(m_internData.position);
        setDirection(m_internData.direction);
        setVelocity(m_internData.velocity);
        setLooping(m_internData.loop);
        setRelativePositioning(m_internData.relative);
        if (m_internData.soundState == SD_PLAYING_STATE) {
            uint64_t timediff = TimeManager::instance()->now64() - m_internData.playTimestamp - m_playCheckDifference;
            if (m_internData.loop) {
                timediff = timediff % SDLTimeCompat::fromLegacy32Ticks(toTimestampMillis(getDuration()));
            }
            float const time = static_cast<float>(timediff) / 1000.0F;
            attachSoundClip();
            setCursor(SD_TIME_POS, time);
            if (m_soundClip && isActive()) {
                m_internData.playTimestamp = TimeManager::instance()->now64() - timediff;
                alSourcePlay(m_source);
            }
        } else {
            // A source can be assigned before the first play(): queue the
            // clip now so a later play() is not silent.
            attachSoundClip();
        }
    }

    void SoundEmitter::resetInternData()
    {
        m_internData.volume         = 1.0;
        m_internData.gainMultiplier = 1.0;
        m_internData.maxVolume      = 1.0;
        m_internData.minVolume      = 0.0;
        m_internData.refDistance    = 1.0;
        m_internData.maxDistance    = 1000000.0;
        m_internData.rolloff        = 1.0;
        m_internData.pitch          = 1.0;
        m_internData.coneInnerAngle = 360.0;
        m_internData.coneOuterAngle = 360.0;
        m_internData.coneOuterGain  = 0.0;
        m_internData.position       = AudioSpaceCoordinate(0.0, 0.0, 0.0);
        m_internData.direction      = AudioSpaceCoordinate(0.0, 0.0, 0.0);
        m_internData.velocity       = AudioSpaceCoordinate(0.0, 0.0, 0.0);
        m_internData.playTimestamp  = 0;
        m_internData.soundState     = SD_UNKNOWN_STATE;
        m_internData.loop           = false;
        m_internData.relative       = false;
    }

    float SoundEmitter::envelopeGain(FadeEnvelope const & envelope, uint64_t timestamp)
    {
        if (!envelope.active) {
            return 1.0F;
        }
        if (envelope.endTimestamp <= envelope.startTimestamp) {
            return envelope.endGain;
        }
        if (timestamp <= envelope.startTimestamp) {
            return envelope.startGain;
        }
        if (timestamp >= envelope.endTimestamp) {
            return envelope.endGain;
        }
        float const t = static_cast<float>(timestamp - envelope.startTimestamp) /
                        static_cast<float>(envelope.endTimestamp - envelope.startTimestamp);
        return envelope.startGain + ((envelope.endGain - envelope.startGain) * t);
    }

    void SoundEmitter::updateFadeGain(uint64_t timestamp)
    {
        // Fade-in and fade-out may overlap: the louder ramp wins the limiter,
        // so the quieter envelope is the one that is heard.
        m_fadeGain = std::min(envelopeGain(m_fadeIn, timestamp), envelopeGain(m_fadeOut, timestamp));
        if (isActive()) {
            alSourcef(m_source, AL_GAIN, getEffectiveGain());
        }
    }

    void SoundEmitter::checkFade()
    {
        uint64_t const timestamp = TimeManager::instance()->now64();
        if (m_fadeIn.active && (timestamp >= m_fadeIn.endTimestamp)) {
            m_fadeIn.active = false;
        }
        bool stopAfterFade = false;
        if (m_fadeOut.active && (timestamp >= m_fadeOut.endTimestamp)) {
            m_fadeOut.active = false;
            stopAfterFade    = m_fadeOut.stopOnEnd;
        }
        updateFadeGain(timestamp);
        if (stopAfterFade) {
            stop();
        }
    }

    void SoundEmitter::addEffect(SoundEffect* effect)
    {
        bool added = false;

        auto it = std::ranges::find_if(m_effects, [](SoundEffect const * e) {
            return e == nullptr;
        });
        if (it != m_effects.end()) {
            *it   = effect;
            added = true;
        }
        if (!added) {
            m_effects.push_back(effect);
        }
    }

    void SoundEmitter::removeEffect(SoundEffect* effect)
    {
        auto it = std::ranges::find_if(m_effects, [effect](SoundEffect const * e) {
            return e == effect;
        });
        if (it != m_effects.end()) {
            *it = nullptr;
        }
    }

    uint8_t SoundEmitter::getEffectCount()
    {
        return static_cast<uint8_t>(std::count_if(m_effects.begin(), m_effects.end(), [](auto const & effect) {
            return effect != nullptr;
        }));
    }

    uint8_t SoundEmitter::getEffectNumber(SoundEffect const * effect)
    {
        uint8_t number = 0;
        for (SoundEffect const * m_effect : m_effects) {
            if (effect == m_effect) {
                break;
            }
            ++number;
        }
        return number;
    }

    void SoundEmitter::setDirectFilter(SoundFilter* filter)
    {
        m_directFilter = filter;
    }

    SoundFilter* SoundEmitter::getDirectFilter()
    {
        return m_directFilter;
    }

    void SoundEmitter::activateEffects()
    {
        for (auto& m_effect : m_effects) {
            if (m_effect != nullptr) {
                m_manager->activateEffect(m_effect, this);
            }
        }
        if (m_directFilter != nullptr) {
            m_manager->activateFilter(m_directFilter, this);
        }
    }

    void SoundEmitter::deactivateEffects()
    {
        for (auto const * m_effect : m_effects) {
            if (m_effect != nullptr) {
                m_manager->deactivateEffect(m_effect, this);
            }
        }
        if (m_directFilter != nullptr) {
            m_manager->deactivateFilter(m_directFilter, this);
        }
    }

    void SoundEmitter::setCheckDifference()
    {
        if (m_playCheckDifference == 0 && getState() == SD_PLAYING_STATE) {
            m_playCheckDifference = TimeManager::instance()->now64() - m_internData.playTimestamp;
        }
    }

    void SoundEmitter::addListener(SoundEmitterListener* listener)
    {
        m_listeners.push_back(listener);
    }

    void SoundEmitter::removeListener(SoundEmitterListener const * listener)
    {
        auto i = m_listeners.begin();
        while (i != m_listeners.end()) {
            if ((*i) == listener) {
                *i = nullptr;
                return;
            }
            ++i;
        }

        // FL_WARN(_log(), "Cannot remove unknown listener");
    }

    void SoundEmitter::callOnSoundFinished()
    {
        auto i = m_listeners.begin();
        for (; i != m_listeners.end(); ++i) {
            if (*i != nullptr) {
                (*i)->onSoundFinished(m_emitterId, m_soundClipId);
            }
        }
        auto [first, last] = std::ranges::remove(m_listeners, nullptr);
        m_listeners.erase(first, last);
    }
} // namespace FIFE
