// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_SAVERS_NATIVE_MAP_IOBJECTSAVER_I
#define SWIG_FIFE_SAVERS_NATIVE_MAP_IOBJECTSAVER_I
%module fife
%{
#include "savers/native/map/iobjectsaver.h"
#include "savers/native/map/ianimationsaver.h"
%}

namespace FIFE {
	%feature("director") IObjectSaver;
	%feature("director") ObjectSaver;
}

%include "savers/native/map/iobjectsaver.h"
#endif /* SWIG_FIFE_SAVERS_NATIVE_MAP_IOBJECTSAVER_I */
