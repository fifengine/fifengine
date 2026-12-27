// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_MODEL_METAMODEL_TIMEPROVIDER_I
#define SWIG_FIFE_MODEL_METAMODEL_TIMEPROVIDER_I
%module fife
%{
#include "model/metamodel/timeprovider.h"
%}

namespace FIFE {

	class TimeProvider {
	public:
		TimeProvider(TimeProvider* master);
		~TimeProvider();

		void setMultiplier(float multiplier);
		float getMultiplier() const;
		float getTotalMultiplier() const;
		uint64_t getGameTime64() const;
	};
}
#endif /* SWIG_FIFE_MODEL_METAMODEL_TIMEPROVIDER_I */
