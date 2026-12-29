// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_UTIL_BASE_UTILBASE_I
#define SWIG_FIFE_UTIL_BASE_UTILBASE_I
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

# --- consistent equality/hash on invalidated proxies ----------------------
# SWIG cannot convert an invalidated proxy's `this` to `FifeClass *`, so the
# generated C++ __eq__/__ne__/__hash__ would return Py_NotImplemented (and
# Python would fall back to identity -> x == x) or raise. Override at Python
# level: an invalidated proxy is not equal to anything (incl. itself), __ne__
# is its negation, and an invalidated proxy is unhashable (TypeError).
def _fife___eq__(self, other):
    if not isinstance(other, FifeClass):
        return False
    if not fife_is_valid(self) or not fife_is_valid(other):
        return False
    try:
        return self.getId() == other.getId()
    except TypeError:
        return False

def _fife___ne__(self, other):
    return not _fife___eq__(self, other)

def _fife___hash__(self):
    if not fife_is_valid(self):
        raise TypeError("unhashable type: invalidated SWIG proxy '%s'" % type(self).__name__)
    return self.getId()

FifeClass.__eq__ = _fife___eq__
FifeClass.__ne__ = _fife___ne__
FifeClass.__hash__ = _fife___hash__
%}
}
#endif /* SWIG_FIFE_UTIL_BASE_UTILBASE_I */
