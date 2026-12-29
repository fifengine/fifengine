// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_MODEL_METAMODEL_ACTION_I
#define SWIG_FIFE_MODEL_METAMODEL_ACTION_I
%module fife
%{
#include "model/metamodel/action.h"
#include "audio/actionaudio.h"
%}

%include "util/base/utilbase.i"
%include "model/metamodel/ivisual.i"

// Adopting calls are explicit + DISOWN.
// Action::adoptVisual transfers ownership of IVisual*; Action::adoptAudio transfers ActionAudio*;
// ~Action destroys both. clear proxy thisown.
%apply SWIGTYPE *DISOWN { FIFE::IVisual *visual };
%apply SWIGTYPE *DISOWN { FIFE::ActionAudio *audio };

namespace FIFE {

	class Action : public FifeClass {
	public:
		Action(const std::string& identifier);
		virtual ~Action();
		const std::string& getName();
		void adoptVisual(IVisual* visual);
		// Transfers ownership of `audio`; ~Action destroys it. DISOWN.
		void adoptAudio(FIFE::ActionAudio* audio);
		template<typename T> T* getVisual() const;
		void setDuration(uint32_t duration);
		uint32_t getDuration();
	};
}
#endif /* SWIG_FIFE_MODEL_METAMODEL_ACTION_I */
