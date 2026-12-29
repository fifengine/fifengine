// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_AUDIO_SOUNDCLIP_I
#define SWIG_FIFE_AUDIO_SOUNDCLIP_I
%module fife
%{
#include "audio/soundclip.h"
%}

%include "util/resource/resource.i"

%shared_ptr(FIFE::SoundClip);

namespace FIFE {

	class SoundClip : public IResource {
	public:

		~SoundClip();
		bool isStream();
	};

	typedef std::shared_ptr<SoundClip> SoundClipPtr;
}
#endif /* SWIG_FIFE_AUDIO_SOUNDCLIP_I */
