// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_MODEL_METAMODEL_IVISUAL_I
#define SWIG_FIFE_MODEL_METAMODEL_IVISUAL_I
%module fife
%{
#include "model/metamodel/ivisual.h"
%}

namespace FIFE {
	class IVisual {
	public:
		virtual ~IVisual();
	private:
		IVisual();
	};
}
#endif /* SWIG_FIFE_MODEL_METAMODEL_IVISUAL_I */
