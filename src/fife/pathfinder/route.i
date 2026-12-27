// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_PATHFINDER_ROUTE_I
#define SWIG_FIFE_PATHFINDER_ROUTE_I
%module fife
%{
#include "pathfinder/route.h"
%}

%template(LocationList) std::list<FIFE::Location>;
#endif /* SWIG_FIFE_PATHFINDER_ROUTE_I */
