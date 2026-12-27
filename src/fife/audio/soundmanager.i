// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_AUDIO_SOUNDMANAGER_I
#define SWIG_FIFE_AUDIO_SOUNDMANAGER_I
%module soundmanager
%{
#include "audio/soundmanager.h"
#include "audio/fife_openal.h"
%}

%include "model/metamodel/modelcoords.i"
%include "util/resource/resource.i"

namespace FIFE {

	enum SoundDistanceModelType {
		SD_DISTANCE_NONE,
		SD_DISTANCE_INVERSE,
		SD_DISTANCE_INVERSE_CLAMPED,
		SD_DISTANCE_LINEAR,
		SD_DISTANCE_LINEAR_CLAMPED,
		SD_DISTANCE_EXPONENT,
		SD_DISTANCE_EXPONENT_CLAMPED
	};

	enum SoundEffectPreset {
		SE_PRESET_GENERIC,
		SE_PRESET_PADDEDCELL,
		SE_PRESET_ROOM,
		SE_PRESET_BATHROOM,
		SE_PRESET_LIVINGROOM,
		SE_PRESET_STONEROOM,
		SE_PRESET_AUDITORIUM,
		SE_PRESET_CONCERTHALL,
		SE_PRESET_CAVE,
		SE_PRESET_ARENA,
		SE_PRESET_HANGAR,
		SE_PRESET_CARPETEDHALLWAY,
		SE_PRESET_HALLWAY,
		SE_PRESET_STONECORRIDOR,
		SE_PRESET_ALLEY,
		SE_PRESET_FOREST,
		SE_PRESET_CITY,
		SE_PRESET_MOUNTAINS,
		SE_PRESET_QUARRY,
		SE_PRESET_PLAIN,
		SE_PRESET_PARKINGLOT,
		SE_PRESET_SEWERPIPE,
		SE_PRESET_UNDERWATER,
		SE_PRESET_DRUGGED,
		SE_PRESET_DIZZY,
		SE_PRESET_PSYCHOTIC,
		SE_PRESET_CASTLE_SMALLROOM,
		SE_PRESET_CASTLE_SHORTPASSAGE,
		SE_PRESET_CASTLE_MEDIUMROOM,
		SE_PRESET_CASTLE_LARGEROOM,
		SE_PRESET_CASTLE_LONGPASSAGE,
		SE_PRESET_CASTLE_HALL,
		SE_PRESET_CASTLE_CUPBOARD,
		SE_PRESET_CASTLE_COURTYARD,
		SE_PRESET_CASTLE_ALCOVE,
		SE_PRESET_FACTORY_SMALLROOM,
		SE_PRESET_FACTORY_SHORTPASSAGE,
		SE_PRESET_FACTORY_MEDIUMROOM,
		SE_PRESET_FACTORY_LARGEROOM,
		SE_PRESET_FACTORY_LONGPASSAGE,
		SE_PRESET_FACTORY_HALL,
		SE_PRESET_FACTORY_CUPBOARD,
		SE_PRESET_FACTORY_COURTYARD,
		SE_PRESET_FACTORY_ALCOVE,
		SE_PRESET_ICEPALACE_SMALLROOM,
		SE_PRESET_ICEPALACE_SHORTPASSAGE,
		SE_PRESET_ICEPALACE_MEDIUMROOM,
		SE_PRESET_ICEPALACE_LARGEROOM,
		SE_PRESET_ICEPALACE_LONGPASSAGE,
		SE_PRESET_ICEPALACE_HALL,
		SE_PRESET_ICEPALACE_CUPBOARD,
		SE_PRESET_ICEPALACE_COURTYARD,
		SE_PRESET_ICEPALACE_ALCOVE,
		SE_PRESET_SPACESTATION_SMALLROOM,
		SE_PRESET_SPACESTATION_SHORTPASSAGE,
		SE_PRESET_SPACESTATION_MEDIUMROOM,
		SE_PRESET_SPACESTATION_LARGEROOM,
		SE_PRESET_SPACESTATION_LONGPASSAGE,
		SE_PRESET_SPACESTATION_HALL,
		SE_PRESET_SPACESTATION_CUPBOARD,
		SE_PRESET_SPACESTATION_ALCOVE,
		SE_PRESET_WOODEN_SMALLROOM,
		SE_PRESET_WOODEN_SHORTPASSAGE,
		SE_PRESET_WOODEN_MEDIUMROOM,
		SE_PRESET_WOODEN_LARGEROOM,
		SE_PRESET_WOODEN_LONGPASSAGE,
		SE_PRESET_WOODEN_HALL,
		SE_PRESET_WOODEN_CUPBOARD,
		SE_PRESET_WOODEN_COURTYARD,
		SE_PRESET_WOODEN_ALCOVE,
		SE_PRESET_SPORT_EMPTYSTADIUM,
		SE_PRESET_SPORT_SQUASHCOURT,
		SE_PRESET_SPORT_SMALLSWIMMINGPOOL,
		SE_PRESET_SPORT_LARGESWIMMINGPOOL,
		SE_PRESET_SPORT_GYMNASIUM,
		SE_PRESET_SPORT_FULLSTADIUM,
		SE_PRESET_SPORT_STADIUMTANNOY,
		SE_PRESET_PREFAB_WORKSHOP,
		SE_PRESET_PREFAB_SCHOOLROOM,
		SE_PRESET_PREFAB_PRACTISEROOM,
		SE_PRESET_PREFAB_OUTHOUSE,
		SE_PRESET_PREFAB_CARAVAN,
		SE_PRESET_DOME_TOMB,
		SE_PRESET_PIPE_SMALL,
		SE_PRESET_DOME_SAINTPAULS,
		SE_PRESET_PIPE_LONGTHIN,
		SE_PRESET_PIPE_LARGE,
		SE_PRESET_PIPE_RESONANT,
		SE_PRESET_OUTDOORS_BACKYARD,
		SE_PRESET_OUTDOORS_ROLLINGPLAINS,
		SE_PRESET_OUTDOORS_DEEPCANYON,
		SE_PRESET_OUTDOORS_CREEK,
		SE_PRESET_OUTDOORS_VALLEY,
		SE_PRESET_MOOD_HEAVEN,
		SE_PRESET_MOOD_HELL,
		SE_PRESET_MOOD_MEMORY,
		SE_PRESET_DRIVING_COMMENTATOR,
		SE_PRESET_DRIVING_PITGARAGE,
		SE_PRESET_DRIVING_INCAR_RACER,
		SE_PRESET_DRIVING_INCAR_SPORTS,
		SE_PRESET_DRIVING_INCAR_LUXURY,
		SE_PRESET_DRIVING_FULLGRANDSTAND,
		SE_PRESET_DRIVING_EMPTYGRANDSTAND,
		SE_PRESET_DRIVING_TUNNEL,
		SE_PRESET_CITY_STREETS,
		SE_PRESET_CITY_SUBWAY,
		SE_PRESET_CITY_MUSEUM,
		SE_PRESET_CITY_LIBRARY,
		SE_PRESET_CITY_UNDERPASS,
		SE_PRESET_CITY_ABANDONED,
		SE_PRESET_DUSTYROOM,
		SE_PRESET_CHAPEL,
		SE_PRESET_SMALLWATERROOM
	};

	class SoundClip;
	class SoundEffect;
	class SoundFilter;
	class AudioBus;

	class SoundManager {
	public:
		void init();
		bool isActive() const;
			
		SoundEmitter* createEmitter();
		SoundEmitter* createEmitter(const std::string& name);
		void deleteEmitter(SoundEmitter* emitter);
		SoundEmitter* getEmitter(uint32_t emitterId);
		void releaseEmitter(uint32_t emitterId);

		AudioBus* createBus(const std::string& name);
		AudioBus* getBus(const std::string& name) const;
		void removeBus(const std::string& name);
		void playGroupSynchronized(const std::string& group);

		void duck(const std::string& targetGroup, const std::string& sourceGroup,
		          float amountDb, float attackSeconds = 0.1, float releaseSeconds = 1.0);
		void removeDuck(const std::string& targetGroup, const std::string& sourceGroup);
		void clearDucks();
		float getDuckGainDb(const std::string& targetGroup) const;

		uint32_t queueSound(const SoundClipPtr& clip, const std::string& group,
		                    int priority = 0, bool interrupt = false);
		bool cancelQueuedSound(uint32_t id);
		size_t clearQueuedSounds(const std::string& group);
		size_t getQueuedSoundCount(const std::string& group) const;
		uint32_t getCurrentQueuedSound(const std::string& group) const;
			
		ALCcontext* getContext();
			
		void setVolume(float vol);
		float getVolume() const;
		void mute();
		void unmute();

		void play();
		void pause();
		void stop();
		void rewind();
			
		void setDistanceModel(SoundDistanceModelType model);
		SoundDistanceModelType getDistanceModel() const;
		void setListenerPosition(const AudioSpaceCoordinate& position);
		AudioSpaceCoordinate getListenerPosition() const;
		void setListenerOrientation(const AudioSpaceCoordinate& orientation);
		AudioSpaceCoordinate getListenerOrientation() const;
		void setListenerVelocity(const AudioSpaceCoordinate& velocity);
		AudioSpaceCoordinate getListenerVelocity() const;
		void setDopplerFactor(float factor);
		float getDopplerFactor() const;
		void setListenerMaxDistance(float distance);
		float getListenerMaxDistance() const;

		SoundEffect* createSoundEffect(SoundEffectType  type);
		SoundEffect* createSoundEffectPreset(SoundEffectPreset type);
		void deleteSoundEffect(SoundEffect* effect);
		void enableSoundEffect(SoundEffect* effect);
		void disableSoundEffect(SoundEffect* effect);
		void addEmitterToSoundEffect(SoundEffect* effect, SoundEmitter* emitter);
		void removeEmitterFromSoundEffect(SoundEffect* effect, SoundEmitter* emitter);
		void addSoundFilterToSoundEffect(SoundEffect* effect, SoundFilter* filter);
		void removeSoundFilterFromSoundEffect(SoundEffect* effect, SoundFilter* filter);

		SoundFilter* createSoundFilter(SoundFilterType type);
		void deleteSoundFilter(SoundFilter* filter);
		void enableDirectSoundFilter(SoundFilter* filter);
		void disableDirectSoundFilter(SoundFilter* filter);
		void addEmitterToDirectSoundFilter(SoundFilter* filter, SoundEmitter* emitter);
		void removeEmitterFromDirectSoundFilter(SoundFilter* filter, SoundEmitter* emitter);

		void removeGroup(const std::string& group);
		void removeAllGroups();
		void play(const std::string& group);
		void pause(const std::string& group);
		void stop(const std::string& group);
		void rewind(const std::string& group);
		void setGain(const std::string& group, float gain);
		void setMaxGain(const std::string& group, float gain);
		void setMinGain(const std::string& group, float gain);
	};
}
#endif /* SWIG_FIFE_AUDIO_SOUNDMANAGER_I */
