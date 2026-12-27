// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_SAVERS_NATIVE_MAP_IMAPSAVER_I
#define SWIG_FIFE_SAVERS_NATIVE_MAP_IMAPSAVER_I
%module fife
%{
#include "savers/native/map/imapsaver.h"
%}

namespace FIFE {
	%feature("director") IMapSaver;
}

%include "savers/native/map/imapsaver.h"
#endif /* SWIG_FIFE_SAVERS_NATIVE_MAP_IMAPSAVER_I */
