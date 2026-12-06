// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

%module fife
%{
#include "util/base/fifeclass.h"
%}

// ignore overload operator
%ignore FIFE::Exception::operator=;
%include "util/base/exception.h"
%include "util/resource/resource.i"

namespace FIFE {

	typedef std::size_t fifeid_t;

	class FifeClass{
	public:
		virtual ~FifeClass();
		fifeid_t getId();
		bool isValid();
	};

	%extend FifeClass {
		bool __eq__(const PyObject *other) { return false; }
		bool __ne__(const PyObject *other) { return true; }
		bool __eq__(FifeClass *other)
		{
			if (!other) return false;
			return $self->getId() == other->getId();
		}
		bool __ne__(FifeClass *other)
		{
			if (!other) return true;
			return $self->getId() != other->getId();
		}
		fifeid_t __hash__() { return $self->getId(); }
	}


	// --- proxy invalidation helpers ------------------------------------------
	%pythoncode %{
class _SwigInvalidatedThis(object):
    """Sentinel replacing `this` after engine-side destruction."""
    def own(self, *args): return False
    def disown(self): return None
    def acquire(self): return None
    def append(self, *args): return None
    def next(self): return None
    def __repr__(self): return "<invalidated SwigThis>"

_SWIG_INVALIDATED_THIS = _SwigInvalidatedThis()

def fife_invalidate_proxy(obj):
    """Invalidate a SWIG proxy: __swig_invalidated, thisown=false, `this`->sentinel."""
    if obj is None:
        return
    try: obj.__swig_invalidated = True
    except Exception: pass
    try: obj.thisown = False
    except Exception: pass
    try: obj.this = _SWIG_INVALIDATED_THIS
    except Exception: pass

def fife_is_valid(obj):
    """Python-side validity: not None, not invalidated, `this` convertible-ish."""
    if obj is None: return False
    if getattr(obj, "__swig_invalidated", False): return False
    this = getattr(obj, "this", None)
    if this is None: return False
    if isinstance(this, _SwigInvalidatedThis): return False
    return True
%}
}
