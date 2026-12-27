// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_AUDIO_CROSSFADEPLAYER_I
#define SWIG_FIFE_AUDIO_CROSSFADEPLAYER_I
%module fife
%{
#include "audio/crossfadeplayer.h"
%}

namespace FIFE {
	class SoundManager;
	class SoundClip;
	class SoundEmitter;

	float equalPowerOut(float t);
	float equalPowerIn(float t);

	class CrossfadePlayer {
	public:
		CrossfadePlayer(SoundManager* manager, const std::string& bus = "music");
		~CrossfadePlayer();

		void play(const SoundClipPtr& clip, float fadeSeconds, bool loop = false);
		void prepareDeck(uint32_t deck);
		void addClipToDeck(uint32_t deck, const SoundClipPtr& clip);
		void playDeck(uint32_t deck, float fadeSeconds, bool loop = false);
		void stop(float fadeSeconds = 0.0F);
		void update();

		void setFadeSeconds(float seconds);
		float getFadeSeconds() const;

		int32_t getActiveDeck() const;
		uint32_t getDeckEmitterCount(uint32_t deck) const;
		SoundEmitter* getDeckEmitter(uint32_t deck, uint32_t index) const;
		float getDeckGain(uint32_t deck) const;
		void setDeckGain(uint32_t deck, float gain);
		bool isPlaying() const;
	};
}
#endif /* SWIG_FIFE_AUDIO_CROSSFADEPLAYER_I */
