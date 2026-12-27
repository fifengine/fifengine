// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_LOADERS_NATIVE_MAP_IMAPLOADER_I
#define SWIG_FIFE_LOADERS_NATIVE_MAP_IMAPLOADER_I
%module fife
%{
#include "loaders/native/map/imaploader.h"
%}

namespace FIFE {
	%feature("director") IMapLoader;
}

%include "loaders/native/map/imaploader.h"
#endif /* SWIG_FIFE_LOADERS_NATIVE_MAP_IMAPLOADER_I */
