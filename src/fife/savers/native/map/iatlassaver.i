// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_SAVERS_NATIVE_MAP_IATLASSAVER_I
#define SWIG_FIFE_SAVERS_NATIVE_MAP_IATLASSAVER_I
%module fife
%{
#include "savers/native/map/iatlassaver.h"
%}

namespace FIFE {
	%feature("director") IAtlasSaver;
	%feature("director") AtlasSaver;
}

%include "savers/native/map/iatlassaver.h"
#endif /* SWIG_FIFE_SAVERS_NATIVE_MAP_IATLASSAVER_I */
