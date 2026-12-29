// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_AUDIO_AUDIOBUS_I
#define SWIG_FIFE_AUDIO_AUDIOBUS_I
%module fife
%{
#include "audio/audiobus.h"
%}

namespace FIFE {
	%nodefaultctor AudioBus;

	class AudioBus {
	public:
		std::string const& getName() const;

		void setGain(float gain);
		float getGain() const;
		void setGainDb(float gainDb);
		float getGainDb() const;

		void setMuted(bool muted);
		bool isMuted() const;

		void fadeTo(float gain, float seconds);
		bool isFading() const;

		float getCurrentGain() const;
		void update(uint64_t deltaMs);
	};
}
#endif /* SWIG_FIFE_AUDIO_AUDIOBUS_I */
